/**********************************************************************************************
    Copyright (C) 2026 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

**********************************************************************************************/

#include "plot/CPlotController.h"

#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QMenu>
#include <QPainter>
#include <QToolButton>
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/CGisWorkspace.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CPropertyTrk.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CDraw.h"
#include "helpers/CLimit.h"
#include "helpers/CSettings.h"
#include "misc.h"
#include "mouse/range/CScrOptRangeTrk.h"
#include "plot/CPlotRenderer.h"
#include "plot/CPlotWidget.h"
#include "units/IUnit.h"
#include "widgets/CFadingIcon.h"

namespace {
/** Track point infos longer than this are cut and end in "..." */
constexpr qsizetype kMaxInfoLabel = 20;

/** @brief x axis label, unit and scale of a distance axis for the track's length */
CPlotData::axis_t distanceAxis(const CGisItemTrk& trk) {
  CPlotData::axis_t axis;
  axis.label = CPlotController::tr("Distance");
  IUnit::self().meter2unit(trk.getTotalDistance(), axis.scale, axis.unit);
  return axis;
}

/** @brief The zone the user set up for times (IUnit); in automatic mode the zone at the track's first point */
QTimeZone timeZoneOf(const CGisItemTrk& trk) {
  IUnit::tz_mode_e mode;
  QByteArray zone;
  bool shortFormat;
  IUnit::getTimeZoneSetup(mode, zone, shortFormat);

  switch (mode) {
    case IUnit::eTZUtc:
      return QTimeZone::UTC;
    case IUnit::eTZLocal:
      return QTimeZone::LocalTime;
    case IUnit::eTZAuto:
      for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
        return QTimeZone(IUnit::pos2timezone(trkpt.radPoint()));
      }
      break;
    case IUnit::eTZSelected:
      return QTimeZone(zone);
  }
  return QTimeZone::LocalTime;
}

/** @return x of @p pt on an axis of @p kind: its distance or its time, NOFLOAT without a time */
qreal xOf(const CTrackData::trkpt_t& pt, CPlotAxis::Kind kind) {
  if (kind == CPlotAxis::Kind::eTime) {
    return pt.time.isValid() ? pt.time.toSecsSinceEpoch() : NOFLOAT;
  }
  return pt.distance;
}

/** @return x of the point with total index @p idx, else of the next one towards @p idxEnd that has an x */
qreal xTowards(const CTrackData& trkData, qint32 idx, qint32 idxEnd, CPlotAxis::Kind kind) {
  const qint32 step = (idx <= idxEnd) ? 1 : -1;
  for (; idx != idxEnd + step; idx += step) {
    const CTrackData::trkpt_t* pt = trkData.getTrkPtByTotalIndex(idx);
    const qreal x = (pt == nullptr) ? NOFLOAT : xOf(*pt, kind);
    if (x != NOFLOAT) {
      return x;
    }
  }
  return NOFLOAT;
}

/** @brief An x range per activity, placed by the x of its first and last track point */
QList<CPlotData::xrange_t> activityRanges(const CGisItemTrk& trk, CPlotAxis::Kind kind) {
  QList<CPlotData::xrange_t> ranges;
  const CTrackData& trkData = trk.getTrackData();
  for (const CActivityTrk::range_t& range : trk.getActivities().getActivityRanges()) {
    CPlotData::xrange_t xrange;
    xrange.x1 = xTowards(trkData, range.idxTotalBeg, range.idxTotalEnd, kind);
    xrange.x2 = xTowards(trkData, range.idxTotalEnd, range.idxTotalBeg, kind);
    if ((xrange.x1 == NOFLOAT) || (xrange.x2 == NOFLOAT)) {
      continue;
    }
    if (range.activity != CTrackData::trkpt_t::eAct20None) {
      const CActivityTrk::desc_t& desc = CActivityTrk::getDescriptor(range.activity);
      xrange.color = desc.color;
      xrange.label = desc.name;
      xrange.icon = QIcon(desc.iconSvg);
    }
    ranges << xrange;
  }
  return ranges;
}

/** @return the keys of the values a track offers, in the order of the graph setup dialog */
QStringList choiceKeys(const CGisItemTrk& trk) {
  // the elevation of a flat track is no source, but can be shown
  QStringList keys = {CKnownExtension::internalEle, CPlotSetup::kDem};
  keys << trk.getExistingDataSources();
  keys.removeDuplicates();
  return keys;
}

/** @return the key of the limits for the value @p key: the DEM has those of the elevation */
QString limitKey(const QString& key) { return key == CPlotSetup::kDem ? CKnownExtension::internalEle : key; }

/** How a value is read from a track point and shown */
struct value_info_t {
  QString name;
  QString unit;
  qreal factor = 1.0;
  fTrkPtGetVal getY = nullptr; /**< nullptr: the track lacks the value */
};

value_info_t valueInfo(const CGisItemTrk& trk, const QString& key) {
  if ((key == CKnownExtension::internalEle) || (key == CPlotSetup::kDem)) {
    // not from CPropertyTrk: it lacks the elevation of a flat track
    const CKnownExtension& ext = CKnownExtension::get(CKnownExtension::internalEle);
    return {ext.nameShortText, ext.unit, ext.factor, ext.valueFunc};
  }
  const CPropertyTrk* handler = trk.getPropertyHandler();
  if (handler == nullptr) {
    return {};
  }
  const CPropertyTrk::property_t& prop = handler->propBySource(key);
  const CKnownExtension& ext = CKnownExtension::get(key);
  value_info_t info{prop.nameShortText, ext.unit, ext.factor, prop.getY};
  if (key == CKnownExtension::internalProgress) {
    // a distance: its unit depends on the track's length
    const CPlotData::axis_t& axis = distanceAxis(trk);
    info.unit = axis.unit;
    info.factor = axis.scale;
  }
  return info;
}

/** The line of a value with the track index (idxTotal) of each point */
struct line_t {
  QPolygonF points;
  QList<qint32> ids;
};

/** @return the line of a value, without hidden points and points that lack the value or x */
line_t linePoints(const CGisItemTrk& trk, CPlotAxis::Kind kind, const fTrkPtGetVal& getY) {
  line_t line;
  for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
    const qreal x = xOf(trkpt, kind);
    const qreal y = trkpt.isHidden() ? NOFLOAT : getY(trkpt);
    if ((x != NOFLOAT) && (y != NOFLOAT)) {
      line.points << QPointF(x, y);
      line.ids << trkpt.idxTotal;
    }
  }
  return line;
}

/** @return decimals of a single value: none for an elevation and for values that are all whole numbers */
qint32 digitsOf(const QString& key, const QPolygonF& points, qreal factor) {
  if (limitKey(key) == CKnownExtension::internalEle) {
    return 0;
  }
  const bool isWhole = std::all_of(points.cbegin(), points.cend(), [factor](const QPointF& pt) {
    const qreal shown = pt.y() * factor;
    return qAbs(shown - std::round(shown)) < 1e-6;
  });
  return isWhole ? 0 : 1;
}

/** @return the DEM's elevation at the points with an elevation, empty without a DEM */
line_t demPoints(const CGisItemTrk& trk, CPlotAxis::Kind kind) {
  QPolygonF points;
  QList<qint32> ids;
  QPolygonF coords;
  for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
    const qreal x = xOf(trkpt, kind);
    if (trkpt.isHidden() || (trkpt.ele == NOINT) || (x == NOFLOAT)) {
      continue;
    }
    points << QPointF(x, NOFLOAT);
    ids << trkpt.idxTotal;
    coords << QPointF(trkpt.lon * DEG_TO_RAD, trkpt.lat * DEG_TO_RAD);
  }
  CMainWindow::self().getElevationAt(coords, points);

  const bool hasDem = std::any_of(points.cbegin(), points.cend(), [](const QPointF& pt) { return pt.y() != NOFLOAT; });
  return hasDem ? line_t{points, ids} : line_t();
}

/** @return waypoints and track point infos, their stems on the elevation line on @p side */
QList<CPlotData::marker_t> elevationMarkers(const CGisItemTrk& trk, CPlotAxis::Kind kind, CPlotData::YSide side) {
  QList<CPlotData::marker_t> markers;
  if (IGisProject* project = dynamic_cast<IGisProject*>(trk.parent()); project != nullptr) {
    for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
      if (trkpt.isHidden() || (trkpt.ele == NOINT) || trkpt.keyWpt.item.isEmpty()) {
        continue;
      }
      const CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(project->getItemByKey(trkpt.keyWpt));
      if (wpt != nullptr) {
        markers << CPlotData::marker_t{xOf(trkpt, kind), qreal(trkpt.ele), QIcon(wpt->getDisplayIcon()), wpt->getName(),
                                       side};
      }
    }
  }

  if (!CMainWindow::self().isShowTrackInfoPoints()) {
    return markers;
  }
  // numbered over all points, as on the map
  qint32 cnt = 1;
  for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
    if (trkpt.desc.isEmpty()) {
      continue;
    }
    const qint32 number = cnt++;
    if (trkpt.isHidden()) {
      continue;
    }
    const QString& label =
        trkpt.desc.size() < kMaxInfoLabel ? trkpt.desc : trkpt.desc.left(kMaxInfoLabel - 3) + QStringLiteral("...");
    markers << CPlotData::marker_t{xOf(trkpt, kind), (trkpt.ele == NOINT) ? NOFLOAT : trkpt.ele,
                                   QIcon(CDraw::number(number, Qt::black)), label, side};
  }
  return markers;
}

/** Source of the arrow cursor over the plot, for the canvas' cursor stack */
constexpr const char* kCursorSource = "CPlotController";

void updateVisibleCanvas() {
  CCanvas* canvas = CMainWindow::self().getVisibleCanvas();
  if (canvas != nullptr) {
    canvas->update();
  }
}
}  // namespace

CPlotController::CPlotController(CGisItemTrk& trk, CPlotWidget* widget, const QString& ownerTag, QObject* parent)
    : QObject(parent), INotifyTrk(CGisItemTrk::eVisualPlot), trk(trk), widget(widget), ownerTag(ownerTag) {
  trk.registerVisual(this);
  // the widget's members are gone before a child controller is deleted, though the QPointer still points at it
  connect(widget, &QObject::destroyed, this, [this]() { this->widget = nullptr; });
  connect(widget, &CPlotWidget::sigHover, this, &CPlotController::slotHover);
  connect(widget, &CPlotWidget::sigClicked, this, &CPlotController::slotClicked);
  connect(widget, &CPlotWidget::sigMouseInside, this, &CPlotController::slotMouseInside);
  connect(widget, &CPlotWidget::sigMenuAboutToShow, this, &CPlotController::slotMenuAboutToShow);
  // the bubble points at a place a pan or zoom moves
  connect(widget, &CPlotWidget::sigViewChanged, this, &CPlotController::closeBubble);
  widget->setCursor(QCursor(QPixmap(":/cursors/cursorArrow.png"), 0, 0));
}

CPlotController::~CPlotController() {
  // the overlay paints through this controller
  if (!widget.isNull()) {
    widget->setOverlay({});
  }
  // first, so the track's reset of the range calls back no more
  trk.unregisterVisual(this);
  if (rangeState != RangeState::eIdle) {
    trk.setMode(CGisItemTrk::eModeNormal, ownerTag);
  }
  // the widget may go while the mouse is inside, without a leave
  if (isCursorSet) {
    CCanvas::restoreOverrideCursor(kCursorSource);
  }
}

void CPlotController::setSetup(const CPlotSetup& newSetup, bool newWithLimit) {
  setup = newSetup;
  withLimit = newWithLimit;
  // it points at a place on the old axis
  closeBubble();

  for (const QMetaObject::Connection& connection : std::as_const(connectionsLimit)) {
    disconnect(connection);
  }
  connectionsLimit.clear();
  if (withLimit) {
    for (const CPlotSetup::value_t& value : std::as_const(setup.values)) {
      connectionsLimit << connect(&trk.getGraphLimit(limitKey(value.key)), &CLimit::sigChanged, this,
                                  &CPlotController::updateData, Qt::UniqueConnection);
    }
    // the profile on the map follows a saved scenario while the details are closed
    connectionsLimit << connect(&CTrkScenarioStore::self(), &CTrkScenarioStore::sigChanged, this,
                                &CPlotController::updateData, Qt::UniqueConnection);
  }
  updateData();
}

void CPlotController::updateData() {
  CPlotStyle style = widget->getStyle();
  if (style.font != CMainWindow::self().getMapFont()) {
    style.font = CMainWindow::self().getMapFont();
    widget->setStyle(style);
  }
  const CPlotData& data = plotData(trk, setup);
  widget->setData(data);
  for (const CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
    widget->setYRange(side, withLimit ? limitRange(trk, data, side) : CPlotData::extent_t());
  }
  // the range and the focus stay over a change of the track
  applySelection();
  updateBubble();
  const CTrackData::trkpt_t* pt = trk.getTrackData().getTrkPtByTotalIndex(idxFocus);
  widget->setFocus((pt == nullptr) ? NOFLOAT : xOf(*pt, setup.xKind), idxFocus);
}

void CPlotController::setMouseFocus(const CTrackData::trkpt_t* pt) {
  if ((pt == nullptr) || pt->isHidden()) {
    idxFocus = NOIDX;
    widget->setFocus(NOFLOAT);
    widget->setHighlight(false);
    return;
  }
  idxFocus = pt->idxTotal;
  widget->setFocus(xOf(*pt, setup.xKind), idxFocus);
  widget->setHighlight(true);
}

void CPlotController::setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) {
  if (!trk.getTrackData().getVisibleRange(pt1, pt2)) {
    idxSel1 = NOIDX;
    idxSel2 = NOIDX;
  } else {
    idxSel1 = pt1->idxTotal;
    idxSel2 = pt2->idxTotal;
  }
  applySelection();
}

CPlotSetup CPlotController::profileSetup() { return {{{CKnownExtension::internalEle}, {CPlotSetup::kDem}}}; }

QString CPlotController::valueName(const QString& key) {
  if (key == CPlotSetup::kDem) {
    return tr("Elevation (DEM)");
  }
  const CKnownExtension& ext = CKnownExtension::get(key);
  // the long name of the speed is one over distance
  if (!ext.known || (key == CKnownExtension::internalSpeedDist)) {
    return ext.getName(key);
  }
  return ext.nameLongText;
}

QList<CPlotSetup::choice_t> CPlotController::choices(const CGisItemTrk& trk) {
  const QStringList& keys = choiceKeys(trk);

  QList<CPlotSetup::choice_t> list;
  for (const QString& key : keys) {
    const CKnownExtension& ext = CKnownExtension::get(key);
    // the same values as internalSpeedDist
    if (ext.isCategorical() || (key == CKnownExtension::internalSpeedTime)) {
      continue;
    }
    const value_info_t& info = valueInfo(trk, key);
    CPlotSetup::choice_t choice{key, valueName(key), info.unit, info.factor};
    choice.isAvailable = info.getY != nullptr;
    // offered always, whether there is any or not
    if (key == CPlotSetup::kDem) {
      choice.isAvailable = !demPoints(trk, CPlotAxis::Kind::eLinear).points.isEmpty();
    } else if (key == CKnownExtension::internalEle) {
      choice.isAvailable = !linePoints(trk, CPlotAxis::Kind::eLinear, info.getY).points.isEmpty();
    }
    choice.isTimeOnly = key == CKnownExtension::internalProgress;
    list << choice;
  }
  return list;
}

CPlotData CPlotController::plotData(CGisItemTrk& trk, const CPlotSetup& setup) {
  CPlotData data(setup.xKind);
  data.title = trk.getName();
  if (setup.values.isEmpty()) {
    data.hint = tr("No values selected. Right click and choose \"Graph...\" to select them.");
  }
  if (setup.xKind == CPlotAxis::Kind::eTime) {
    data.xAxis.label = tr("Time");
    data.timeZone = timeZoneOf(trk);
  } else {
    data.xAxis = distanceAxis(trk);
  }

  // a name of its own beside the other elevations
  const bool hasOtherEle = trk.isInterpolationEnabled() || setup.hasValue(CPlotSetup::kDem);
  std::optional<CPlotData::YSide> sideEle;
  // the legend and the focus values list the values as the graph setup dialog does
  const QStringList& keysInDialog = choiceKeys(trk);
  for (const CPlotSetup::value_t& value : setup.values) {
    const value_info_t& info = valueInfo(trk, value.key);
    CPlotData::axis_t& axis = (value.side == CPlotData::YSide::eLeft) ? data.yAxisLeft : data.yAxisRight;
    const bool isFirst = axis.label.isEmpty();
    if ((info.getY == nullptr) || (!isFirst && ((axis.unit != info.unit) || (axis.scale != info.factor)))) {
      continue;
    }
    const bool isDem = value.key == CPlotSetup::kDem;
    const line_t& line = isDem ? demPoints(trk, setup.xKind) : linePoints(trk, setup.xKind, info.getY);
    if (line.points.isEmpty()) {
      continue;
    }

    if (isFirst) {
      axis = {info.name, info.unit, info.factor};
    } else if (!axis.label.split(", ").contains(info.name)) {
      axis.label += ", " + info.name;
    }
    QString label = isDem ? tr("DEM") : info.name;
    if (value.key == CKnownExtension::internalEle) {
      sideEle = value.side;
      label = hasOtherEle ? tr("GPS") : label;
    }
    data.addSeries({label, value.side, line.points, limitKey(value.key), line.ids,
                    digitsOf(value.key, line.points, info.factor), value.colorIdx,
                    qint32(keysInDialog.indexOf(value.key))});
  }

  if (sideEle.has_value()) {
    if (trk.isInterpolationEnabled()) {
      const line_t& line = linePoints(trk, setup.xKind, [&trk](const CTrackData::trkpt_t& pt) {
        return (pt.ele == NOINT) ? NOFLOAT : trk.getElevationInterpolated(pt.distance);
      });
      data.addSeries({tr("Interp."), *sideEle, line.points, CKnownExtension::internalEle, line.ids, 0, -1,
                      qint32(keysInDialog.indexOf(CKnownExtension::internalEle))});
    }
    data.markers = elevationMarkers(trk, setup.xKind, *sideEle);
  }
  data.isFirstFilled = setup.isFilled;
  using Activities = CPlotSetup::Activities;
  if (setup.activities != Activities::eNone) {
    data.xranges = activityRanges(trk, setup.xKind);
    // without a fill to colour, the fill is a line too
    data.isXRangeLine = (setup.activities == Activities::eLine) || !setup.isFilled;
  }
  return data;
}

CPlotData::extent_t CPlotController::limitRange(CGisItemTrk& trk, const CPlotData& data, CPlotData::YSide side) {
  CPlotData::extent_t range;
  for (const CPlotData::series_t& series : data.series()) {
    const CPlotData::extent_t& extent = series.yExtent();
    if ((series.side != side) || !extent.isValid()) {
      continue;
    }
    const CLimit& limit = trk.getGraphLimit(series.limitKey);
    // a limit's unit can differ from that of the axis
    const qreal factor = CKnownExtension::get(series.limitKey).factor;
    const qreal min = (limit.getMin() == NOFLOAT) ? extent.min : limit.getMin() / factor;
    const qreal max = (limit.getMax() == NOFLOAT) ? extent.max : limit.getMax() / factor;
    range = range.isValid() ? CPlotData::extent_t{qMin(range.min, min), qMax(range.max, max)}
                            : CPlotData::extent_t{min, max};
  }
  // a limit the wrong way round is no limit
  return (range.min < range.max) ? range : CPlotData::extent_t();
}

void CPlotController::slotHover(qreal x) {
  // leaving the graph keeps the track's focus
  if (x == NOFLOAT) {
    return;
  }
  setTrackFocus(x, CGisItemTrk::eFocusMouseMove);
  updateVisibleCanvas();
}

void CPlotController::slotClicked(qreal x, const QPoint& pos) {
  if (x == NOFLOAT) {
    return;
  }
  bool taken = false;
  switch (clickMode) {
    case ClickMode::eNone:
      return;
    case ClickMode::eFocus:
      taken = setTrackFocus(x, CGisItemTrk::eFocusMouseClick);
      break;
    case ClickMode::eRange:
      taken = clickRange(x, pos);
      break;
  }

  if (!taken) {
    new CFadingIcon(pos, "://icons/48x48/NotPossible.png", widget);
    return;
  }
  updateVisibleCanvas();
}

void CPlotController::slotMouseInside(bool inside) {
  if (inside) {
    // read on each entry: the setting can change while the plot is open
    widget->setFlipWheel(CMainWindow::self().flipMouseWheel());
  }
  // the widget's own cursor, unless another override (the map's) hides it
  if (inside && !isCursorSet && (QApplication::overrideCursor() != nullptr)) {
    isCursorSet = true;
    CCanvas::setOverrideCursor(widget->cursor(), kCursorSource);
  } else if (!inside && isCursorSet) {
    isCursorSet = false;
    CCanvas::restoreOverrideCursor(kCursorSource);
  }
}

bool CPlotController::setTrackFocus(qreal x, CGisItemTrk::focusmode_e mode) {
  if (!widget->getData().xExtent().isValid()) {
    return false;
  }

  // while a range is made elsewhere, the mouse moves the focus only in these states
  if ((mode == CGisItemTrk::eFocusMouseMove) && (trk.getMode() == CGisItemTrk::eModeRange) &&
      !is_in(trk.getRangState(), {CGisItemTrk::eRangeStateIdle, CGisItemTrk::eRangeStateClicked1st,
                                  CGisItemTrk::eRangeStateMove1st, CGisItemTrk::eRangeStateMove2nd})) {
    return false;
  }

  if (setup.xKind == CPlotAxis::Kind::eTime) {
    return trk.setMouseFocusByTime(x, mode, ownerTag);
  }
  return trk.setMouseFocusByDistance(x, mode, ownerTag);
}

bool CPlotController::canChange() const { return lockedByReadOnly ? !trk.isReadOnly() : !trk.isOnDevice(); }

void CPlotController::applySelection() {
  const CTrackData& trkData = trk.getTrackData();
  if ((idxSel1 == NOIDX) || (idxSel2 == NOIDX)) {
    widget->setSelection(NOFLOAT, NOFLOAT);
    return;
  }
  widget->setSelection(xTowards(trkData, idxSel1, idxSel2, setup.xKind),
                       xTowards(trkData, idxSel2, idxSel1, setup.xKind));
}

bool CPlotController::clickRange(qreal x, const QPoint& pos) {
  switch (rangeState) {
    case RangeState::eIdle:
      // one range per track, owned by whoever started it
      if (!trk.setMode(CGisItemTrk::eModeRange, ownerTag)) {
        return false;
      }
      setTrackFocus(x, CGisItemTrk::eFocusMouseClick);
      rangeState = RangeState::e1st;
      return true;

    case RangeState::e1st:
      setTrackFocus(x, CGisItemTrk::eFocusMouseClick);
      openBubble(pos);
      rangeState = RangeState::e2nd;
      return true;

    case RangeState::e2nd:
      slotStopRange();
      return true;
  }
  return false;
}

void CPlotController::openBubble(const QPoint& pos) {
  closeBubble();
  bubble = new CScrOptRangeTrk(pos, &trk, nullptr, widget);
  updateBubble();

  // each option ends the range
  const auto option = [this](QToolButton* button, const std::function<void()>& action) {
    connect(button, &QToolButton::clicked, this, [this, action]() {
      action();
      slotStopRange();
    });
  };
  option(bubble->toolHidePoints, [this]() { trk.hideSelectedPoints(); });
  option(bubble->toolShowPoints, [this]() { trk.showSelectedPoints(); });
  option(bubble->toolCopy, [this]() { trk.copySelectedPoints(); });
  option(bubble->toolActivity, [this]() { CActivityTrk::getMenu(trk.getKey(), widget, true); });

  // inside the widget; its pointer leaves the bubble above or below the click
  const QRect rect = bubble->geometry();
  bubble->move(qMax(0, qMin(rect.left(), widget->width() - rect.width())),
               qMax(0, qMin(rect.top(), widget->height() - rect.height())));

  widget->setOverlay([this](QPainter& p) {
    if (!bubble.isNull()) {
      bubble->draw(p);
    }
  });
}

void CPlotController::updateBubble() {
  if (bubble.isNull()) {
    return;
  }
  const bool enabled = canChange();
  bubble->toolHidePoints->setEnabled(enabled);
  bubble->toolShowPoints->setEnabled(enabled);
  bubble->toolActivity->setEnabled(enabled && trk.isRangeSelected());
}

void CPlotController::closeBubble() {
  if (!bubble.isNull()) {
    bubble->deleteLater();
  }
  if (!widget.isNull()) {
    widget->setOverlay({});
  }
}

void CPlotController::slotStopRange() {
  closeBubble();
  // ignored by the track unless this controller owns its range mode
  trk.setMode(CGisItemTrk::eModeNormal, ownerTag);
  rangeState = RangeState::eIdle;
  updateVisibleCanvas();
}

void CPlotController::addTrackActions(bool withLabels) {
  QMenu* menu = widget->getMenu();
  const auto add = [this, menu](const QString& name, const QString& icon, const QString& text,
                                void (CPlotController::*slot)()) {
    QAction* action = new QAction(QIcon(icon), text, this);
    action->setObjectName(name);
    connect(action, &QAction::triggered, this, slot);
    menu->addAction(action);
    return action;
  };

  actionStopRange =
      add("actionStopRange", "://icons/SelectReset.svgt", tr("Reset Range"), &CPlotController::slotStopRange);
  actionSave = add("actionPrint", "://icons/Save.svgt", tr("Save..."), &CPlotController::slotSave);
  menu->addSeparator();
  actionAddWpt = add("actionAddWpt", "://icons/AddWpt.svgt", tr("Add Waypoint"), &CPlotController::slotAddWpt);
  actionAddTrkPtInfo = add("actionAddTrkPtInfo", "://icons/AddPointInfo.svgt", tr("Add Trackpoint Info"),
                           &CPlotController::slotAddTrkPtInfo);
  actionCutTrk = add("actionCutTrk", "://icons/TrkCut.svgt", tr("Cut Track..."), &CPlotController::slotCutTrk);

  if (!withLabels) {
    return;
  }
  menu->addSeparator();
  actionShowLabels = new QAction(tr("Show Labels"), this);
  actionShowLabels->setObjectName("actionShowWptLabels");
  actionShowLabels->setCheckable(true);
  connect(actionShowLabels, &QAction::toggled, this, &CPlotController::slotShowLabels);
  menu->addAction(actionShowLabels);
}

void CPlotController::slotMenuAboutToShow(qreal x) {
  menuX = x;
  if (actionStopRange == nullptr) {
    return;
  }

  const bool hasRange = (rangeState != RangeState::eIdle) && (idxSel1 != NOIDX) && (idxSel2 != NOIDX);
  // the track takes no clicked point while a range is selected, here or elsewhere
  const bool canChangePoint = (x != NOFLOAT) && canChange() && (trk.getMode() == CGisItemTrk::eModeNormal);
  actionStopRange->setEnabled(hasRange);
  actionSave->setEnabled(rangeState != RangeState::e2nd);
  actionAddWpt->setEnabled(x != NOFLOAT);
  actionAddTrkPtInfo->setEnabled(canChangePoint);
  actionCutTrk->setEnabled(canChangePoint);
  if (actionShowLabels != nullptr) {
    // the markers come with the elevation
    actionShowLabels->setEnabled(setup.hasValue(CKnownExtension::internalEle));
  }
}

void CPlotController::slotSave() {
  SETTINGS;
  const QString path = cfg.value("Paths/lastGraphPath", QDir::homePath()).toString();
  QString filename = QFileDialog::getSaveFileName(widget, tr("Select output file"), path, "PNG Image (*.png)");
  if (filename.isEmpty()) {
    return;
  }

  const QFileInfo fi(filename);
  if (fi.suffix().toLower() != "png") {
    filename += ".png";
  }
  widget->grab().save(filename);
  cfg.setValue("Paths/lastGraphPath", fi.absolutePath());
}

void CPlotController::slotAddWpt() {
  const CTrackData::trkpt_t* trkpt = trk.getMouseMoveFocusPoint();
  if ((menuX == NOFLOAT) || (trkpt == nullptr)) {
    return;
  }
  CGisWorkspace::self().addWptByPos({trkpt->lon, trkpt->lat});
  CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CPlotController::slotAddTrkPtInfo() {
  const CTrackData::trkpt_t* trkpt = trk.getMouseMoveFocusPoint();
  if ((menuX == NOFLOAT) || (trkpt == nullptr)) {
    return;
  }
  trk.setMouseFocusByTotalIndex(trkpt->idxTotal, CGisItemTrk::eFocusMouseClick, ownerTag);
  CGisWorkspace::self().addTrkInfoByKey(trk.getKey());
  CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CPlotController::slotCutTrk() {
  if (menuX == NOFLOAT) {
    return;
  }
  setTrackFocus(menuX, CGisItemTrk::eFocusMouseClick);
  // by event: the cut may delete the track, and this controller with it
  CGisWorkspace::self().postEventForWks(new CEvtA2WCutTrk(trk.getKey()));
}

void CPlotController::slotShowLabels(bool on) {
  CPlotStyle style = widget->getStyle();
  style.showMarkerLabels = on;
  widget->setStyle(style);
  emit sigShowLabels(on);
}

void CPlotController::setShowLabels(bool on) {
  if (actionShowLabels != nullptr) {
    actionShowLabels->setChecked(on);
  }
}

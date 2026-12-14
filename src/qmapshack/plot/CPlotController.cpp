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
#include <QFileDialog>
#include <QMenu>
#include <QPainter>
#include <QToolButton>
#include <algorithm>
#include <functional>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/CGisWorkspace.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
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

/** @brief An x range per activity, placed by the x of its first and last track point */
QList<CPlotData::xrange_t> activityRanges(const CGisItemTrk& trk, const fTrkPtGetVal& getX) {
  QList<CPlotData::xrange_t> ranges;
  const CTrackData& trkData = trk.getTrackData();
  for (const CActivityTrk::range_t& range : trk.getActivities().getActivityRanges()) {
    const CTrackData::trkpt_t* trkptBeg = trkData.getTrkPtByTotalIndex(range.idxTotalBeg);
    const CTrackData::trkpt_t* trkptEnd = trkData.getTrkPtByTotalIndex(range.idxTotalEnd);
    if ((trkptBeg == nullptr) || (trkptEnd == nullptr)) {
      continue;
    }

    CPlotData::xrange_t xrange;
    xrange.x1 = getX(*trkptBeg);
    xrange.x2 = getX(*trkptEnd);
    if (range.activity != CTrackData::trkpt_t::eAct20None) {
      const CActivityTrk::desc_t& desc = CActivityTrk::getDescriptor(range.activity);
      xrange.color = desc.color;
      xrange.label = desc.name;
    }
    ranges << xrange;
  }
  return ranges;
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
}

void CPlotController::setProperty(const QString& newKey, bool newWithLimit) {
  key = newKey;
  withLimit = newWithLimit;
  disconnect(connectionLimit);
  if (withLimit && !key.isEmpty()) {
    connectionLimit = connect(&trk.getGraphLimit(key), &CLimit::sigChanged, this, &CPlotController::updateData);
  }
  updateData();
}

void CPlotController::setProfile() {
  if (!isProfile) {
    connect(&trk.getGraphLimit(CKnownExtension::internalEle), &CLimit::sigChanged, this, &CPlotController::updateData);
  }
  isProfile = true;
  updateData();
}

void CPlotController::updateData() {
  CPlotStyle style = widget->getStyle();
  if (style.font != CMainWindow::self().getMapFont()) {
    style.font = CMainWindow::self().getMapFont();
    widget->setStyle(style);
  }
  if (isProfile) {
    CPlotData data = profileData(trk);
    data.title = trk.getName();
    widget->setData(data);
    widget->setYRange(CPlotData::YSide::eLeft,
                      limitRange(data, trk.getGraphLimit(CKnownExtension::internalEle), IUnit::self().elevationFactor));
  } else {
    const CPropertyTrk::property_t* prop = property();
    const CPlotData data = (prop == nullptr) ? CPlotData() : propertyData(trk, *prop);
    widget->setData(data);
    widget->setYRange(CPlotData::YSide::eLeft, (withLimit && (prop != nullptr))
                                                   ? limitRange(data, trk.getGraphLimit(key), prop->factor)
                                                   : CPlotData::extent_t());
  }
  // the range and the focus stay over a change of the track
  applySelection();
  const CTrackData::trkpt_t* pt = trk.getTrackData().getTrkPtByTotalIndex(idxFocus);
  widget->setFocusX((!hasX() || (pt == nullptr)) ? NOFLOAT : xOf(*pt));
}

void CPlotController::setMouseFocus(const CTrackData::trkpt_t* pt) {
  if (!hasX() || (pt == nullptr) || pt->isHidden()) {
    idxFocus = NOIDX;
    widget->setFocusX(NOFLOAT);
    widget->setHighlight(false);
    return;
  }
  idxFocus = pt->idxTotal;
  widget->setFocusX(xOf(*pt));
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

CPlotData CPlotController::profileData(CGisItemTrk& trk) {
  CPlotData data(CPlotAxis::Kind::eLinear);
  data.xAxis = distanceAxis(trk);
  data.yAxisLeft.label = tr("Ele.");
  data.yAxisLeft.unit = IUnit::self().elevationUnit;
  data.yAxisLeft.scale = IUnit::self().elevationFactor;

  CPlotData::series_t seriesEle;
  seriesEle.label = tr("GPS");
  CPlotData::series_t seriesDem;
  seriesDem.label = tr("DEM");
  QPolygonF coords;

  IGisProject* project = dynamic_cast<IGisProject*>(trk.parent());
  for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
    if (trkpt.isHidden() || (trkpt.ele == NOINT)) {
      continue;
    }

    seriesEle.points << QPointF(trkpt.distance, trkpt.ele);
    seriesDem.points << QPointF(trkpt.distance, NOFLOAT);
    coords << QPointF(trkpt.lon * DEG_TO_RAD, trkpt.lat * DEG_TO_RAD);

    if ((project == nullptr) || trkpt.keyWpt.item.isEmpty()) {
      continue;
    }

    const CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(project->getItemByKey(trkpt.keyWpt));
    if (wpt != nullptr) {
      CPlotData::marker_t marker;
      marker.x = trkpt.distance;
      marker.y = trkpt.ele;
      marker.icon = QIcon(wpt->getDisplayIcon());
      marker.label = wpt->getName();
      data.markers << marker;
    }
  }

  if (CMainWindow::self().isShowTrackInfoPoints()) {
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

      CPlotData::marker_t marker;
      marker.x = trkpt.distance;
      marker.y = (trkpt.ele == NOINT) ? NOFLOAT : trkpt.ele;
      marker.icon = QIcon(CDraw::number(number, Qt::black));
      marker.label =
          trkpt.desc.size() < kMaxInfoLabel ? trkpt.desc : trkpt.desc.left(kMaxInfoLabel - 3) + QStringLiteral("...");
      data.markers << marker;
    }
  }

  CMainWindow::self().getElevationAt(coords, seriesDem.points);

  CPlotData::series_t seriesInterp;
  if (trk.isInterpolationEnabled()) {
    seriesInterp.label = tr("Interp.");
    for (const QPointF& pt : std::as_const(seriesEle.points)) {
      seriesInterp.points << QPointF(pt.x(), trk.getElevationInterpolated(pt.x()));
    }
  }

  data.addSeries(seriesEle);
  // without a DEM every value is NOFLOAT
  if (std::any_of(seriesDem.points.cbegin(), seriesDem.points.cend(),
                  [](const QPointF& pt) { return pt.y() != NOFLOAT; })) {
    data.addSeries(seriesDem);
  }
  if (!seriesInterp.points.isEmpty()) {
    data.addSeries(seriesInterp);
  }

  data.xranges = activityRanges(trk, [](const CTrackData::trkpt_t& trkpt) { return trkpt.distance; });
  return data;
}

CPlotData CPlotController::propertyData(const CGisItemTrk& trk, const CPropertyTrk::property_t& prop) {
  const bool isTime = prop.axisType == CPropertyTrk::property_t::eAxisTime;
  CPlotData data(isTime ? CPlotAxis::Kind::eTime : CPlotAxis::Kind::eLinear);
  if (isTime) {
    data.xAxis.label = tr("Time");
    data.timeZone = timeZoneOf(trk);
  } else {
    data.xAxis = distanceAxis(trk);
  }
  // the property's label carries its unit
  data.yAxisLeft.label = prop.yLabel;
  data.yAxisLeft.scale = prop.factor;

  if ((prop.getX == nullptr) || (prop.getY == nullptr)) {
    return data;
  }

  CPlotData::series_t series;
  series.label = prop.nameShortText;
  for (const CTrackData::trkpt_t& trkpt : trk.getTrackData()) {
    const qreal y = trkpt.isHidden() ? NOFLOAT : prop.getY(trkpt);
    if (y == NOFLOAT) {
      continue;
    }
    series.points << QPointF(prop.getX(trkpt), y);
  }
  data.addSeries(series);

  data.xranges = activityRanges(trk, prop.getX);
  return data;
}

CPlotData::extent_t CPlotController::limitRange(const CPlotData& data, const CLimit& limit, qreal factor) {
  const CPlotData::extent_t extent = data.yExtent(CPlotData::YSide::eLeft);
  const qreal limitMin = limit.getMin();
  const qreal limitMax = limit.getMax();
  const qreal min = (limitMin == NOFLOAT) ? extent.min : limitMin / factor;
  const qreal max = (limitMax == NOFLOAT) ? extent.max : limitMax / factor;
  if ((min == NOFLOAT) || (max == NOFLOAT) || (min >= max)) {
    return {};
  }
  return {min, max};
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
    CCanvas::setOverrideCursor(QCursor(QPixmap(":/cursors/cursorArrow.png"), 0, 0), kCursorSource);
  } else {
    CCanvas::restoreOverrideCursor(kCursorSource);
  }
}

const CPropertyTrk::property_t* CPlotController::property() const {
  const CPropertyTrk* handler = trk.getPropertyHandler();
  if (key.isEmpty() || (handler == nullptr)) {
    return nullptr;
  }
  const CPropertyTrk::property_t& prop = handler->propBySource(key);
  return ((prop.getX == nullptr) || (prop.getY == nullptr)) ? nullptr : &prop;
}

bool CPlotController::setTrackFocus(qreal x, CGisItemTrk::focusmode_e mode) {
  if (!hasX() || !widget->getData().xExtent().isValid()) {
    return false;
  }

  // while a range is made elsewhere, the mouse moves the focus only in these states
  if ((mode == CGisItemTrk::eFocusMouseMove) && (trk.getMode() == CGisItemTrk::eModeRange) &&
      !is_in(trk.getRangState(), {CGisItemTrk::eRangeStateIdle, CGisItemTrk::eRangeStateClicked1st,
                                  CGisItemTrk::eRangeStateMove1st, CGisItemTrk::eRangeStateMove2nd})) {
    return false;
  }

  if (!isProfile && (property()->axisType == CPropertyTrk::property_t::eAxisTime)) {
    return trk.setMouseFocusByTime(x, mode, ownerTag);
  }
  return trk.setMouseFocusByDistance(x, mode, ownerTag);
}

void CPlotController::applySelection() {
  const CTrackData& trkData = trk.getTrackData();
  const CTrackData::trkpt_t* pt1 = trkData.getTrkPtByTotalIndex(idxSel1);
  const CTrackData::trkpt_t* pt2 = trkData.getTrkPtByTotalIndex(idxSel2);
  if (!hasX() || (pt1 == nullptr) || (pt2 == nullptr)) {
    widget->setSelection(NOFLOAT, NOFLOAT);
    return;
  }
  widget->setSelection(xOf(*pt1), xOf(*pt2));
}

qreal CPlotController::xOf(const CTrackData::trkpt_t& pt) const {
  return isProfile ? pt.distance : property()->getX(pt);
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
  SETTINGS;
  const bool on = cfg.value("Plot/showWptLabels", false).toBool();
  menu->addSeparator();
  QAction* action = new QAction(tr("Show Labels"), this);
  action->setObjectName("actionShowWptLabels");
  action->setCheckable(true);
  action->setChecked(on);
  connect(action, &QAction::toggled, this, &CPlotController::slotShowLabels);
  menu->addAction(action);

  CPlotStyle style = widget->getStyle();
  style.showMarkerLabels = on;
  widget->setStyle(style);
}

void CPlotController::slotMenuAboutToShow(qreal x) {
  menuX = x;
  if (actionStopRange == nullptr) {
    return;
  }

  const bool hasRange = (rangeState != RangeState::eIdle) && (idxSel1 != NOIDX) && (idxSel2 != NOIDX);
  const bool isOnDevice = trk.isOnDevice();
  actionStopRange->setEnabled(hasRange);
  actionSave->setEnabled(rangeState != RangeState::e2nd);
  actionAddWpt->setEnabled(x != NOFLOAT);
  actionAddTrkPtInfo->setEnabled((x != NOFLOAT) && !isOnDevice);
  actionCutTrk->setEnabled((x != NOFLOAT) && !hasRange && !isOnDevice);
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

  SETTINGS;
  cfg.setValue("Plot/showWptLabels", on);
}

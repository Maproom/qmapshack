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

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CDraw.h"
#include "helpers/CLimit.h"
#include "misc.h"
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
  connect(widget, &CPlotWidget::sigHover, this, &CPlotController::slotHover);
  connect(widget, &CPlotWidget::sigClicked, this, &CPlotController::slotClicked);
  connect(widget, &CPlotWidget::sigMouseInside, this, &CPlotController::slotMouseInside);
}

CPlotController::~CPlotController() { trk.unregisterVisual(this); }

void CPlotController::setProperty(const QString& newKey) {
  key = newKey;
  updateData();
}

void CPlotController::updateData() {
  const CPropertyTrk::property_t* prop = property();
  widget->setData(prop == nullptr ? CPlotData() : propertyData(trk, *prop));
  // the range and the focus stay over a change of the track
  applySelection();
  const CTrackData::trkpt_t* pt = trk.getTrackData().getTrkPtByTotalIndex(idxFocus);
  widget->setFocusX(((prop == nullptr) || (pt == nullptr)) ? NOFLOAT : prop->getX(*pt));
}

void CPlotController::setMouseFocus(const CTrackData::trkpt_t* pt) {
  const CPropertyTrk::property_t* prop = property();
  if ((prop == nullptr) || (pt == nullptr) || pt->isHidden()) {
    idxFocus = NOIDX;
    widget->setFocusX(NOFLOAT);
    return;
  }
  idxFocus = pt->idxTotal;
  widget->setFocusX(prop->getX(*pt));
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
    seriesEle.idxTotal << trkpt.idxTotal;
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
  if (!seriesDem.points.isEmpty()) {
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
    series.idxTotal << trkpt.idxTotal;
  }
  data.addSeries(series);

  data.xranges = activityRanges(trk, prop.getX);
  return data;
}

void CPlotController::applyLimit(CPlotRenderer& renderer, const CPlotData& data, const CLimit& limit, qreal factor) {
  const CPlotData::extent_t extent = data.yExtent(CPlotData::YSide::eLeft);
  const qreal limitMin = limit.getMin();
  const qreal limitMax = limit.getMax();
  const qreal min = (limitMin == NOFLOAT) ? extent.min : limitMin / factor;
  const qreal max = (limitMax == NOFLOAT) ? extent.max : limitMax / factor;
  if ((min == NOFLOAT) || (max == NOFLOAT) || (min >= max)) {
    return;
  }
  renderer.setYView(CPlotData::YSide::eLeft, min, max);
}

void CPlotController::slotHover(qreal x) {
  // leaving the graph keeps the track's focus, as in the old plot
  if (x == NOFLOAT) {
    return;
  }
  setTrackFocus(x, CGisItemTrk::eFocusMouseMove);
  updateVisibleCanvas();
}

void CPlotController::slotClicked(qreal x, const QPoint& pos) {
  if (!setTrackFocus(x, CGisItemTrk::eFocusMouseClick)) {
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
  const CPropertyTrk::property_t* prop = property();
  if ((prop == nullptr) || !widget->getData().xExtent().isValid()) {
    return false;
  }

  // while a range is made elsewhere, the mouse moves the focus only in these states
  if ((mode == CGisItemTrk::eFocusMouseMove) && (trk.getMode() == CGisItemTrk::eModeRange) &&
      !is_in(trk.getRangState(), {CGisItemTrk::eRangeStateIdle, CGisItemTrk::eRangeStateClicked1st,
                                  CGisItemTrk::eRangeStateMove1st, CGisItemTrk::eRangeStateMove2nd})) {
    return false;
  }

  if (prop->axisType == CPropertyTrk::property_t::eAxisTime) {
    return trk.setMouseFocusByTime(x, mode, ownerTag);
  }
  return trk.setMouseFocusByDistance(x, mode, ownerTag);
}

void CPlotController::applySelection() {
  const CPropertyTrk::property_t* prop = property();
  const CTrackData& trkData = trk.getTrackData();
  const CTrackData::trkpt_t* pt1 = trkData.getTrkPtByTotalIndex(idxSel1);
  const CTrackData::trkpt_t* pt2 = trkData.getTrkPtByTotalIndex(idxSel2);
  if ((prop == nullptr) || (pt1 == nullptr) || (pt2 == nullptr)) {
    widget->setSelection(NOFLOAT, NOFLOAT);
    return;
  }
  widget->setSelection(prop->getX(*pt1), prop->getX(*pt2));
}

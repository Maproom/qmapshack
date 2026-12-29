/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "plot/CPlotTrack.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/IDrawContext.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CDraw.h"

namespace {
constexpr qint32 kDrawDelayMs = 100;
// [px]
constexpr qint32 kToolOffset = 4;
// [px]
constexpr QSize kSizeHint(250, 250);
// [px]
constexpr qreal kWidthLine = 2;
constexpr qreal kWidthHalo = 5;
constexpr qreal kWidthRange = 3;
constexpr qreal kWidthRangeHalo = 6;
constexpr qreal kRadiusEnd = 4;
constexpr qreal kRadiusFocus = 5;
}  // namespace

CPlotTrack::CPlotTrack(QWidget* parent) : QWidget(parent), snapshot(QSize(), this) {
  timerDraw.setSingleShot(true);
  timerDraw.setInterval(kDrawDelayMs);
  connect(&timerDraw, &QTimer::timeout, this, &CPlotTrack::drawMap);
  connect(&snapshot, &CMapSnapshot::sigProgress, this, &CPlotTrack::slotDrawn);
  connect(&snapshot, &CMapSnapshot::sigDrawn, this, &CPlotTrack::slotDrawn);
  connect(&snapshot, &CMapSnapshot::sigUnavailable, this, [this]() {
    hasMap = false;
    update();
  });

  toolWhole = new QToolButton(this);
  // on the map, not themed
  toolWhole->setIcon(QIcon("://icons/Zoom.svg"));
  toolWhole->setAutoRaise(true);
  toolWhole->setToolTip(tr("Show the whole track. The mouse wheel zooms in around the point in focus."));
  toolWhole->setEnabled(false);
  toolWhole->hide();
  connect(toolWhole, &QToolButton::clicked, this, [this]() { setZoom(0); });
}

CPlotTrack::~CPlotTrack() {}

QSize CPlotTrack::sizeHint() const { return kSizeHint; }

void CPlotTrack::setTrack(CGisItemTrk* track) {
  // a change of the same track keeps the zoom
  const bool isOther = track != trk;
  trk = track;
  setupProjection(trk->getBoundingRect());
  // the outline until the map is drawn
  updateData();

  lineRad = coords;
  if (!lineRad.isEmpty()) {
    qreal lon = lineRad.first().x();
    for (QPointF& pt : lineRad) {
      lon = IDrawContext::nearLongitude(pt.x(), lon);
      pt.rx() = lon;
    }
  } else {
    hasMap = false;
  }
  if (isOther) {
    zoomSteps = 0;
    wheelDelta = 0;
    toolWhole->setEnabled(false);
  }
  toolWhole->show();
  timerDraw.start();
  update();
}

void CPlotTrack::setTrack(const QPolygonF& track) {
  coords = track;
  setupProjection(coords.boundingRect());
  updateData();
}

void CPlotTrack::setMouseFocus(const CTrackData::trkpt_t* pt) {
  idxFocus = pt != nullptr ? pt->idxVisible : NOIDX;
  if (zoomSteps > 0) {
    drawMap();
  }

  update();
}

void CPlotTrack::setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) {
  if (pt1 == nullptr || pt2 == nullptr) {
    idxRange1 = NOIDX;
    idxRange2 = NOIDX;
  } else {
    idxRange1 = qMin(pt1->idxVisible, pt2->idxVisible);
    idxRange2 = qMax(pt1->idxVisible, pt2->idxVisible);
  }
  update();
}

void CPlotTrack::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if (e->type() == QEvent::DevicePixelRatioChange) {
    setSize(size(), devicePixelRatioF());
    timerDraw.start();
    update();
  }
}

void CPlotTrack::hideEvent(QHideEvent* e) {
  QWidget::hideEvent(e);
  // not when the window is minimized; shown again, the maps may have changed
  if (!e->spontaneous()) {
    timerDraw.stop();
    snapshot.stop();
  }
}

void CPlotTrack::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  setSize(e->size(), devicePixelRatioF());
  toolWhole->move(width() - toolWhole->width() - kToolOffset, kToolOffset);
  timerDraw.start();
}

void CPlotTrack::showEvent(QShowEvent* e) {
  QWidget::showEvent(e);
  timerDraw.start();
}

void CPlotTrack::paintEvent(QPaintEvent* e) {
  QPainter p(this);
  USE_ANTI_ALIASING(p, true);

  if (trk == nullptr) {
    drawOutline(p);
  } else {
    paintTrack(p);
  }
}

void CPlotTrack::wheelEvent(QWheelEvent* e) {
  if (trk == nullptr || lineRad.isEmpty()) {
    QWidget::wheelEvent(e);
    return;
  }
  e->accept();
  // a touchpad sends a step in parts
  wheelDelta += CMainWindow::self().flipMouseWheel() ? -e->angleDelta().y() : e->angleDelta().y();
  constexpr qint32 kStep = QWheelEvent::DefaultDeltasPerStep;
  qint32 steps = zoomSteps;
  for (; wheelDelta >= kStep; wheelDelta -= kStep) {
    steps++;
  }
  for (; wheelDelta <= -kStep; wheelDelta += kStep) {
    steps = qMax(steps - 1, 0);
  }
  if (steps != zoomSteps) {
    setZoom(steps);
  }
}

QRectF CPlotTrack::areaWanted() const {
  const QRectF& whole = CMapSnapshot::areaAround(lineRad);
  if (zoomSteps == 0 || lineRad.isEmpty()) {
    return whole;
  }
  // the whole track's size around the focus, without one around the start: the zoom steps go past its scale
  const QPointF center = (idxFocus >= 0 && idxFocus < lineRad.size()) ? lineRad[idxFocus] : lineRad.first();
  return whole.translated(center - whole.center());
}

void CPlotTrack::setZoom(qint32 steps) {
  zoomSteps = steps;
  toolWhole->setEnabled(zoomSteps > 0);
  // a wheel turn comes in bursts
  timerDraw.start();
}

bool CPlotTrack::isDrawComplete() const { return !timerDraw.isActive() && !snapshot.isBusy(); }

void CPlotTrack::drawMap() {
  if (trk == nullptr || lineRad.isEmpty() || !isVisible()) {
    return;
  }
  // one draw at a time, but without waiting for its tiles: slotDrawn() draws again
  if (snapshot.isBusy() && !snapshot.isLoading()) {
    isOutdated = true;
    return;
  }
  isOutdated = false;
  snapshot.setSize(size());
  snapshot.draw(areaWanted(), lineRad, zoomSteps);
}

void CPlotTrack::slotDrawn(const QImage& image, const QPolygonF& shapePx) {
  imageMap = image;
  linePx = shapePx;
  hasMap = true;
  // at the finest scale of the map view the wheel zooms no further; a wheel turn not drawn yet stays
  if (!isOutdated && !timerDraw.isActive() && snapshot.getZoomedIn() < zoomSteps) {
    zoomSteps = snapshot.getZoomedIn();
    wheelDelta = 0;
    toolWhole->setEnabled(zoomSteps > 0);
  }
  update();
  if (isOutdated) {
    drawMap();
  }
}

void CPlotTrack::paintTrack(QPainter& p) {
  const QPolygonF px = hasMap ? linePx : QTransform().scale(scale.x(), scale.y()).translate(-xoff, -yoff).map(line);
  const QRectF box = QRectF(rect()).adjusted(1, 1, -1, -1);

  p.save();
  QPainterPath clip;
  clip.addRoundedRect(box, RECT_RADIUS, RECT_RADIUS);
  p.setClipPath(clip);
  p.fillRect(box, Qt::white);
  if (hasMap && !imageMap.isNull()) {
    p.drawImage(0, 0, imageMap);
  }

  p.setBrush(Qt::NoBrush);
  p.setPen(QPen(Qt::white, kWidthHalo, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.drawPolyline(px);
  p.setPen(QPen(Qt::darkBlue, kWidthLine, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.drawPolyline(px);

  if (idxRange1 >= 0 && idxRange2 < px.size()) {
    const QPolygonF range = px.mid(idxRange1, idxRange2 - idxRange1 + 1);
    p.setPen(QPen(Qt::darkGreen, kWidthRangeHalo, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(range);
    p.setPen(QPen(Qt::green, kWidthRange, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(range);
  }

  if (!px.isEmpty()) {
    // start open, end filled
    p.setPen(QPen(Qt::darkBlue, kWidthLine));
    p.setBrush(Qt::white);
    p.drawEllipse(px.first(), kRadiusEnd, kRadiusEnd);
    p.setPen(QPen(Qt::white, kWidthLine));
    p.setBrush(Qt::darkBlue);
    p.drawEllipse(px.last(), kRadiusEnd, kRadiusEnd);
  }

  if (idxFocus >= 0 && idxFocus < px.size()) {
    p.setPen(QPen(Qt::white, kWidthLine));
    p.setBrush(Qt::red);
    p.drawEllipse(px[idxFocus], kRadiusFocus, kRadiusFocus);
  }
  p.restore();

  p.setPen(CDraw::penBorderBlack);
  p.setBrush(Qt::NoBrush);
  PAINT_ROUNDED_RECT(p, box);
}

void CPlotTrack::setSize(const QSize& size, qreal ratio) {
  buffer = QImage(size * ratio, QImage::Format_ARGB32);
  buffer.setDevicePixelRatio(ratio);
  updateData();
}

void CPlotTrack::setupProjection(const QRectF& boundingBox) {
  // y is the latitude: a normalized box has its south at the top, whichever way it was built
  const QRectF box = boundingBox.normalized();
  if (box.bottom() > (60 * DEG_TO_RAD)) {
    proj.init("EPSG:32661", "EPSG:4326");
  } else if (box.top() < (-60 * DEG_TO_RAD)) {
    proj.init("EPSG:32761", "EPSG:4326");
  } else {
    proj.init("EPSG:3857", "EPSG:4326");
  }

  qreal lon0 = 0;
  qreal x0 = 0;
  worldWidth = IDrawContext::worldWidthOf(proj, proj.getProjSrc(), PJ_INV, lon0, x0);
}

void CPlotTrack::updateData() {
  if (!proj.isValid()) {
    return;
  }

  if (trk) {
    coords.clear();
    const CTrackData& t = trk->getTrackData();
    for (const CTrackData::trkpt_t& trkpt : t) {
      if (trkpt.isHidden()) {
        continue;
      }

      coords << trkpt.radPoint();
    }
  }

  line.clear();
  for (const QPointF& trkpt : std::as_const(coords)) {
    QPointF pt(trkpt.x(), trkpt.y());
    proj.transform(pt, PJ_INV);
    // each point next to its predecessor: a track across the projection's seam stays whole
    if (worldWidth > 0 && !line.isEmpty()) {
      pt.rx() = line.last().x() + std::remainder(pt.x() - line.last().x(), worldWidth);
    }
    line << pt;
  }

  needsRedraw = true;
  if (line.isEmpty()) {
    return;
  }

  QRectF r1 = line.boundingRect();
  // a track at one place gets an extent, or its scale is infinite
  constexpr qreal kMinExtent = 100;  // [m]
  if (qMax(r1.width(), r1.height()) < kMinExtent) {
    const QPointF center = r1.center();
    r1 = QRectF(center - QPointF(kMinExtent, kMinExtent) / 2, QSizeF(kMinExtent, kMinExtent));
  }
  // the whole track fits, in the middle
  constexpr qreal kMargin = 5;  // [px]
  const QSizeF size = buffer.deviceIndependentSize();
  const QSizeF area = (size - QSizeF(2 * kMargin, 2 * kMargin)).expandedTo(QSizeF(1, 1));
  const qreal pxPerMeter = qMin(area.width() / r1.width(), area.height() / r1.height());
  scale = QPointF(pxPerMeter, -pxPerMeter);
  xoff = r1.center().x() - size.width() / 2 / pxPerMeter;
  yoff = r1.center().y() + size.height() / 2 / pxPerMeter;
}

void CPlotTrack::drawOutline(QPainter& p) {
  if (needsRedraw) {
    renderOutline();
    needsRedraw = false;
  }

  p.drawImage(0, 0, buffer);
}

void CPlotTrack::renderOutline() {
  buffer.fill(Qt::transparent);
  QPainter p(&buffer);
  USE_ANTI_ALIASING(p, true);

  p.setPen(CDraw::penBorderBlack);
  p.setBrush(QColor(255, 255, 255, 255));
  PAINT_ROUNDED_RECT(p, QRectF(QPointF(0, 0), buffer.deviceIndependentSize()).adjusted(1, 1, -1, -1));

  if (line.isEmpty()) {
    return;
  }

  p.setPen(QPen(Qt::darkBlue, 2 / scale.x()));
  p.scale(scale.x(), scale.y());
  p.translate(-xoff, -yoff);
  p.drawPolyline(line);
}

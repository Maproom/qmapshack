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

#include "canvas/IDrawContext.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CDraw.h"

namespace {
constexpr qint32 kDrawDelayMs = 100;
// half the extent around the point in focus [rad], about 500 m
constexpr qreal kAroundHalf = 500.0 / 6371000.0;
// [px]
constexpr qint32 kToolOffset = 4;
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
  connect(&snapshot, &CMapSnapshot::sigDrawn, this, &CPlotTrack::slotDrawn);
  connect(&snapshot, &CMapSnapshot::sigUnavailable, this, [this]() {
    hasMap = false;
    update();
  });

  toolAround = new QToolButton(this);
  toolAround->setIcon(QIcon("://icons/Zoom.svgt"));
  toolAround->setCheckable(true);
  toolAround->setAutoRaise(true);
  toolAround->setToolTip(tr("Show the surroundings of the point in focus"));
  toolAround->hide();
  connect(toolAround, &QToolButton::toggled, this, &CPlotTrack::drawMap);
}

CPlotTrack::~CPlotTrack() {}

void CPlotTrack::setTrack(CGisItemTrk* track) {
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
  toolAround->show();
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
  if (toolAround->isChecked()) {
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
    setSize(height(), height(), devicePixelRatioF());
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
  QSize s = e->size();
  setMinimumWidth(s.height());
  setSize(s.height(), s.height(), devicePixelRatioF());
  toolAround->move(s.height() - toolAround->width() - kToolOffset, kToolOffset);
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

QRectF CPlotTrack::areaWanted() const {
  if (toolAround->isChecked() && idxFocus >= 0 && idxFocus < lineRad.size()) {
    const QPointF& center = lineRad[idxFocus];
    const qreal dx = kAroundHalf / qMax(qCos(center.y()), 0.01);
    return QRectF(center - QPointF(dx, kAroundHalf), center + QPointF(dx, kAroundHalf));
  }
  return CMapSnapshot::areaAround(lineRad);
}

void CPlotTrack::drawMap() {
  if (trk == nullptr || lineRad.isEmpty() || !isVisible()) {
    return;
  }
  // one draw at a time: slotDrawn() draws again
  if (snapshot.isBusy()) {
    isOutdated = true;
    return;
  }
  isOutdated = false;
  snapshot.setSize(QSize(height(), height()));
  snapshot.draw(areaWanted(), lineRad);
}

void CPlotTrack::slotDrawn(const QImage& image, const QPolygonF& shapePx) {
  imageMap = image;
  linePx = shapePx;
  hasMap = true;
  update();
  if (isOutdated) {
    drawMap();
  }
}

void CPlotTrack::paintTrack(QPainter& p) {
  const QPolygonF px = hasMap ? linePx : QTransform().scale(scale.x(), scale.y()).translate(-xoff, -yoff).map(line);
  const QRectF box = QRectF(QPointF(0, 0), QSizeF(height(), height())).adjusted(1, 1, -1, -1);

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

void CPlotTrack::setSize(int w, int h, qreal ratio) {
  buffer = QImage(QSize(w, h) * ratio, QImage::Format_ARGB32);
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
  qreal w1 = r1.width();
  qreal h1 = r1.height();

  const QRectF r2(QPointF(0, 0), buffer.deviceIndependentSize());
  qreal w2 = r2.width();
  qreal h2 = r2.height();

  if (qAbs(w1) > qAbs(h1)) {
    scale.rx() = (w2 - 10) / w1;
    scale.ry() = -scale.x();
    xoff = 0;
    yoff = -((h2 - 10) / scale.y() + h1) / 2;
  } else {
    scale.ry() = (-h2 + 10) / h1;
    scale.rx() = -scale.y();
    xoff = -((w2 - 10) / scale.x() - w1) / 2;
    yoff = 0;
  }

  xoff += r1.left() - 5 / scale.x();
  yoff += r1.bottom() - 5 / scale.y();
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

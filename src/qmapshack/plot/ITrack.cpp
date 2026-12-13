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

#include "plot/ITrack.h"

#include <QtWidgets>

#include "canvas/IDrawContext.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CDraw.h"

void ITrack::setSize(int w, int h, qreal ratio) {
  buffer = QImage(QSize(w, h) * ratio, QImage::Format_ARGB32);
  buffer.setDevicePixelRatio(ratio);
  updateData();
}

void ITrack::setupProjection(const QRectF& boundingBox) {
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

void ITrack::setTrack(CGisItemTrk* track) {
  trk = track;

  setupProjection(trk->getBoundingRect());

  updateData();
}

void ITrack::setTrack(const QPolygonF& track) {
  coords = track;

  setupProjection(coords.boundingRect());

  updateData();
}

void ITrack::updateData() {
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

void ITrack::draw(QPainter& p) {
  if (needsRedraw) {
    draw();
    needsRedraw = false;
  }

  p.drawImage(0, 0, buffer);
}

void ITrack::draw() {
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

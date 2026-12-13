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

#include "helpers/CDraw.h"

CPlotTrack::CPlotTrack(QWidget* parent) : QWidget(parent) {}

CPlotTrack::CPlotTrack(CGisItemTrk* trk, QWidget* parent) : QWidget(parent), pos(NOPOINTF) { setTrack(trk); }

CPlotTrack::~CPlotTrack() {}

void CPlotTrack::setMouseFocus(qreal lon, qreal lat) {
  pos.rx() = lon * DEG_TO_RAD;
  pos.ry() = lat * DEG_TO_RAD;

  proj.transform(pos, PJ_INV);
  if (worldWidth > 0 && !line.isEmpty()) {
    // on the line's side of the projection's seam
    const qreal centre = line.boundingRect().center().x();
    pos.rx() = centre + std::remainder(pos.x() - centre, worldWidth);
  }

  update();
}

void CPlotTrack::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if (e->type() == QEvent::DevicePixelRatioChange) {
    setSize(height(), height(), devicePixelRatioF());
    update();
  }
}

void CPlotTrack::resizeEvent(QResizeEvent* e) {
  QSize s = e->size();
  setMinimumWidth(s.height());
  setSize(s.height(), s.height(), devicePixelRatioF());
}

void CPlotTrack::paintEvent(QPaintEvent* e) {
  QPainter p(this);
  USE_ANTI_ALIASING(p, true);

  draw(p);
  if (pos == NOPOINTF || line.isEmpty()) {
    return;
  }

  p.setPen(Qt::red);
  p.setBrush(Qt::red);
  p.scale(scale.x(), scale.y());
  p.translate(-xoff, -yoff);
  p.drawEllipse(pos, 5 / scale.x(), 5 / scale.x());
}

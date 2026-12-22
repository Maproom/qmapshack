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

#include "gis/IGisLine.h"

#include "CMainWindow.h"
#include "dem/CDemDraw.h"
#include "gis/CGisDraw.h"

void IGisLine::point_t::resetElevation() {
  ele = NOINT;
  for (int i = 0; i < subpts.size(); i++) {
    subpts[i].ele = NOINT;
  }
}

SGisLine::SGisLine(const QPolygonF& line) {
  for (const QPointF& pt : line) {
    append(IGisLine::point_t(pt));
  }

  CMainWindow::self().getElevationAt(*this);
}

void SGisLine::fillMissingElevation(CDemDraw* dem) {
  // a point keeps an elevation it already has, e.g. from the router
  auto fill = [dem](IGisLine::subpt_t& pt) {
    if (pt.ele == NOINT) {
      const qreal ele = dem->getElevationAt(pt.coord, false);
      pt.ele = (ele == NOFLOAT) ? NOINT : qRound(ele);
    }
  };

  for (IGisLine::point_t& pt : *this) {
    fill(pt);
    for (IGisLine::subpt_t& sub : pt.subpts) {
      fill(sub);
    }
  }
}

void SGisLine::updatePixel(CGisDraw* gis) {
  // as one line: each point next to its predecessor, so a segment across 180° takes the short way
  QPolygonF line;
  for (const IGisLine::point_t& pt : std::as_const(*this)) {
    line << pt.coord;
    for (const IGisLine::subpt_t& sub : pt.subpts) {
      line << sub.coord;
    }
  }
  gis->convertRad2Px(line);

  qsizetype idx = 0;
  for (IGisLine::point_t& pt : *this) {
    pt.pixel = line[idx++];
    for (IGisLine::subpt_t& sub : pt.subpts) {
      sub.pixel = line[idx++];
    }
  }
}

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

#include "plot/CPlotData.h"

namespace {
void grow(CPlotData::extent_t& extent, qreal val) {
  if (!extent.isValid()) {
    extent.min = val;
    extent.max = val;
    return;
  }
  extent.min = qMin(extent.min, val);
  extent.max = qMax(extent.max, val);
}
}  // namespace

qsizetype CPlotData::addSeries(const series_t& newSeries) {
  const QPolygonF& points = newSeries.points;
  const bool hasIdx = newSeries.idxTotal.size() == points.size();
  Q_ASSERT(hasIdx || newSeries.idxTotal.isEmpty());

  series_t added{newSeries.label, newSeries.side, {}, {}, newSeries.color};
  for (qsizetype i = 0; i < points.size(); i++) {
    if (points[i].x() == NOFLOAT) {
      continue;
    }
    added.points << points[i];
    if (hasIdx) {
      added.idxTotal << newSeries.idxTotal[i];
    }
  }

  seriesList << added;
  return seriesList.size() - 1;
}

CPlotData::extent_t CPlotData::xExtent() const {
  extent_t extent;
  for (const series_t& item : seriesList) {
    for (const QPointF& point : item.points) {
      if (point.y() != NOFLOAT) {
        grow(extent, point.x());
      }
    }
  }
  return extent;
}

CPlotData::extent_t CPlotData::yExtent(YSide side) const {
  extent_t extent;
  for (const series_t& item : seriesList) {
    if (item.side != side) {
      continue;
    }
    for (const QPointF& point : item.points) {
      if (point.y() != NOFLOAT) {
        grow(extent, point.y());
      }
    }
  }
  return extent;
}

qreal CPlotData::valueAt(qsizetype idxSeries, qreal xVal) const {
  if (idxSeries < 0 || idxSeries >= seriesList.size() || xVal == NOFLOAT) {
    return NOFLOAT;
  }

  // linear search: x need not ascend
  const QPolygonF& points = seriesList[idxSeries].points;
  for (qsizetype i = 0; i < points.size(); i++) {
    const QPointF& pt2 = points[i];
    if (pt2.x() == xVal) {
      return pt2.y();
    }
    if (i == 0) {
      continue;
    }

    const QPointF& pt1 = points[i - 1];
    if (qMin(pt1.x(), pt2.x()) < xVal && xVal < qMax(pt1.x(), pt2.x())) {
      if (pt1.y() == NOFLOAT || pt2.y() == NOFLOAT) {
        return NOFLOAT;
      }
      return pt1.y() + (pt2.y() - pt1.y()) * (xVal - pt1.x()) / (pt2.x() - pt1.x());
    }
  }
  return NOFLOAT;
}

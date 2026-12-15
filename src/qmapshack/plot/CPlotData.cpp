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

#include <algorithm>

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

CPlotData::extent_t CPlotData::series_t::yExtent() const {
  extent_t extent;
  for (const QPointF& point : points) {
    if (point.y() != NOFLOAT) {
      grow(extent, point.y());
    }
  }
  return extent;
}

qsizetype CPlotData::addSeries(const series_t& newSeries) {
  Q_ASSERT(newSeries.ids.isEmpty() || newSeries.ids.size() == newSeries.points.size());
  seriesList << newSeries;
  series_t& item = seriesList.last();
  if (!item.ids.isEmpty()) {
    qsizetype idx = 0;
    item.ids.removeIf([&](qint32) { return newSeries.points[idx++].x() == NOFLOAT; });
  }
  item.points.removeIf([](const QPointF& point) { return point.x() == NOFLOAT; });
  return seriesList.size() - 1;
}

qreal CPlotData::focusValue(qsizetype idxSeries) const {
  if (idxSeries < 0 || idxSeries >= seriesList.size() || focusId == NOIDX) {
    return NOFLOAT;
  }
  const series_t& item = seriesList[idxSeries];
  const auto it = std::lower_bound(item.ids.cbegin(), item.ids.cend(), focusId);
  if (it == item.ids.cend() || *it != focusId) {
    return NOFLOAT;
  }
  return item.points[it - item.ids.cbegin()].y();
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
    const extent_t& added = item.yExtent();
    if (item.side == side && added.isValid()) {
      grow(extent, added.min);
      grow(extent, added.max);
    }
  }
  return extent;
}

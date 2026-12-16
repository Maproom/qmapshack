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

#include "gis/trk/CTrkScenario.h"

#include <QMargins>
#include <algorithm>
#include <numeric>

using Part = CTrkScenario::Part;

namespace {
/** @brief Change the number of rows or columns; new ones get the average size of the others */
bool setCount(QList<qint32>& stretches, qint32 count, qint32 min) {
  if ((count < min) || (count > CTrkScenario::kMaxCount)) {
    return false;
  }
  const qint32 average = std::accumulate(stretches.cbegin(), stretches.cend(), 0) / stretches.size();
  stretches.resize(count, qMax(1, average));
  return true;
}

void setStretch(QList<qint32>& stretches, qint32 idx, qint32 stretch) {
  if ((idx >= 0) && (idx < stretches.size())) {
    stretches[idx] = qMax(1, stretch);
  }
}
}  // namespace

CTrkScenario CTrkScenario::defaultScenario(const std::array<CPlotSetup, 3>& setups) {
  constexpr qint32 kRows = 8;
  constexpr qint32 kColumns = 10;
  constexpr qint32 kColumnsLeft = 7;
  constexpr qint32 kColumnsRight = kColumns - kColumnsLeft;

  CTrkScenario scenario;
  scenario.setRows(kRows);
  scenario.setColumns(kColumns);

  qint32 row = 0;
  for (const CPlotSetup& setup : setups) {
    scenario.place(Part::eGraph, {0, row, kColumnsLeft, 2});
    scenario.placed.last().setup = setup;
    row += 2;
  }
  scenario.place(Part::ePoints, {0, row, kColumnsLeft, 2});

  scenario.place(Part::eMap, {kColumnsLeft, 0, kColumnsRight, 4});
  scenario.place(Part::eInfo, {kColumnsLeft, 4, kColumnsRight, 2});
  scenario.place(Part::ePointInfo, {kColumnsLeft, 6, kColumnsRight, 2});
  return scenario;
}

qint32 CTrkScenario::minRows() const {
  qint32 count = 1;
  for (const part_t& part : placed) {
    count = qMax(count, part.cells.y() + part.cells.height());
  }
  return count;
}

qint32 CTrkScenario::minColumns() const {
  qint32 count = 1;
  for (const part_t& part : placed) {
    count = qMax(count, part.cells.x() + part.cells.width());
  }
  return count;
}

bool CTrkScenario::setRows(qint32 count) { return setCount(stretchRows, count, minRows()); }

bool CTrkScenario::setColumns(qint32 count) { return setCount(stretchColumns, count, minColumns()); }

void CTrkScenario::setRowStretch(qint32 row, qint32 stretch) { setStretch(stretchRows, row, stretch); }

void CTrkScenario::setColumnStretch(qint32 column, qint32 stretch) { setStretch(stretchColumns, column, stretch); }

const CTrkScenario::part_t* CTrkScenario::partAt(qint32 row, qint32 column) const {
  const qsizetype idx = indexAt(row, column);
  return idx < 0 ? nullptr : &placed[idx];
}

QList<Part> CTrkScenario::unusedParts() const {
  QList<Part> unused = {Part::eMap, Part::eInfo, Part::ePointInfo, Part::ePoints};
  for (const part_t& part : placed) {
    unused.removeOne(part.type);
  }
  return unused;
}

bool CTrkScenario::place(Part type, const QRect& cells) {
  if (!isFree(cells) || ((type != Part::eGraph) && !unusedParts().contains(type))) {
    return false;
  }
  part_t part;
  part.type = type;
  part.cells = cells;
  if (type == Part::eGraph) {
    for (const part_t& other : std::as_const(placed)) {
      part.graphId = qMax(part.graphId, other.graphId);
    }
    part.graphId++;
  }
  placed << part;
  return true;
}

void CTrkScenario::remove(qsizetype idx) { placed.removeAt(idx); }

bool CTrkScenario::move(qsizetype idx, const QRect& cells) {
  if (!isFree(cells, idx)) {
    return false;
  }
  placed[idx].cells = cells;
  return true;
}

void CTrkScenario::swap(qsizetype idx1, qsizetype idx2) { std::swap(placed[idx1].cells, placed[idx2].cells); }

void CTrkScenario::resize(qsizetype idx, const QRect& cells) {
  QRect& current = placed[idx].cells;
  const QRect start = current;
  const QRect wanted(QPoint(qMin(cells.left(), start.right()), qMin(cells.top(), start.bottom())),
                     QPoint(qMax(cells.right(), start.left()), qMax(cells.bottom(), start.top())));
  // the edges that shrink it first, they may clear the way for the others
  current = start.intersected(wanted);

  const auto grow = [this, idx, &current](const QMargins& step, const auto& isWanted) {
    while (isWanted() && isFree(current.marginsAdded(step), idx)) {
      current = current.marginsAdded(step);
    }
  };
  grow({1, 0, 0, 0}, [&]() { return current.left() > wanted.left(); });
  grow({0, 0, 1, 0}, [&]() { return current.right() < wanted.right(); });
  grow({0, 1, 0, 0}, [&]() { return current.top() > wanted.top(); });
  grow({0, 0, 0, 1}, [&]() { return current.bottom() < wanted.bottom(); });
}

bool CTrkScenario::setGraphSetup(qint32 graphId, const CPlotSetup& setup) {
  for (part_t& part : placed) {
    if ((part.type == Part::eGraph) && (part.graphId == graphId)) {
      part.setup = setup;
      return true;
    }
  }
  return false;
}

qsizetype CTrkScenario::indexAt(qint32 row, qint32 column) const {
  const auto it = std::find_if(placed.cbegin(), placed.cend(),
                               [row, column](const part_t& part) { return part.cells.contains(column, row); });
  return it == placed.cend() ? -1 : std::distance(placed.cbegin(), it);
}

bool CTrkScenario::isFree(const QRect& cells, qsizetype idxIgnore) const {
  if (!cells.isValid() || !QRect(0, 0, columns(), rows()).contains(cells)) {
    return false;
  }
  for (qsizetype i = 0; i < placed.size(); i++) {
    if ((i != idxIgnore) && placed[i].cells.intersects(cells)) {
      return false;
    }
  }
  return true;
}

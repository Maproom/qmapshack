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

#include <QJsonArray>
#include <QJsonObject>
#include <QMargins>
#include <QSet>
#include <algorithm>
#include <numeric>

using Part = CTrkScenario::Part;

namespace {
// the JSON form, stored in files
constexpr QLatin1StringView kKeyRows{"rows"};
constexpr QLatin1StringView kKeyColumns{"columns"};
constexpr QLatin1StringView kKeyReadout{"readout"};
constexpr QLatin1StringView kKeyParts{"parts"};
constexpr QLatin1StringView kKeyType{"type"};
constexpr QLatin1StringView kKeyCells{"cells"};
constexpr QLatin1StringView kKeyGraphId{"id"};
constexpr QLatin1StringView kKeySetup{"setup"};
constexpr QLatin1StringView kKeyLimits{"limits"};
constexpr QLatin1StringView kKeyMin{"min"};
constexpr QLatin1StringView kKeyMax{"max"};
constexpr QLatin1StringView kKeyPointColumns{"point columns"};
constexpr QLatin1StringView kKeyLabels{"labels"};
// the sum of all rows or columns has to fit into a qint32
constexpr qint32 kStretchMax = 1000000;

struct part_name_t {
  Part type;
  QLatin1StringView name;
};
constexpr part_name_t kPartNames[] = {{Part::eGraph, QLatin1StringView("graph")},
                                      {Part::eMap, QLatin1StringView("map")},
                                      {Part::eSummary, QLatin1StringView("summary")},
                                      {Part::eActivities, QLatin1StringView("activities")},
                                      {Part::eComment, QLatin1StringView("comment")},
                                      {Part::eSurface, QLatin1StringView("surface")},
                                      {Part::ePointInfo, QLatin1StringView("point info")},
                                      {Part::ePoints, QLatin1StringView("points")},
                                      {Part::eSummaryComment, QLatin1StringView("summary and comment")}};

QJsonArray toArray(const QList<qint32>& list) {
  QJsonArray array;
  for (const qint32 val : list) {
    array << val;
  }
  return array;
}

/** @return the numbers of the array, none if one of them is no integer from @p min to @p max */
std::optional<QList<qint32>> toNumbers(const QJsonValue& value, qint32 min, qint32 max) {
  QList<qint32> list;
  const QJsonArray& array = value.toArray();
  for (const QJsonValue& item : array) {
    const qint32 val = item.toInt(min - 1);
    if ((val < min) || (val > max)) {
      return {};
    }
    list << val;
  }
  return list;
}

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
  QList<Part> unused = {Part::eMap,     Part::eSummary,   Part::eActivities, Part::eComment, Part::eSummaryComment,
                        Part::eSurface, Part::ePointInfo, Part::ePoints};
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

QJsonObject CTrkScenario::toJson() const {
  QJsonArray parts;
  for (const part_t& part : placed) {
    const auto it = std::find_if(std::cbegin(kPartNames), std::cend(kPartNames),
                                 [&part](const part_name_t& entry) { return entry.type == part.type; });
    QJsonObject object{{kKeyType, it->name},
                       {kKeyCells, toArray({part.cells.x(), part.cells.y(), part.cells.width(), part.cells.height()})}};
    if (part.type == Part::eGraph) {
      object[kKeyGraphId] = part.graphId;
      object[kKeySetup] = QJsonArray::fromStringList(part.setup.toStringList());
    }
    parts << object;
  }
  QJsonObject limits;
  for (const auto& [key, limit] : graphLimits.asKeyValueRange()) {
    QJsonObject object;
    if (limit.min != NOFLOAT) {
      object[kKeyMin] = limit.min;
    }
    if (limit.max != NOFLOAT) {
      object[kKeyMax] = limit.max;
    }
    limits[key] = object;
  }
  return {{kKeyRows, toArray(stretchRows)},
          {kKeyColumns, toArray(stretchColumns)},
          {kKeyReadout, showReadout},
          {kKeyParts, parts},
          {kKeyLimits, limits},
          {kKeyPointColumns, QJsonArray::fromStringList(columnsOfPoints)},
          {kKeyLabels, showLabels}};
}

std::optional<CTrkScenario> CTrkScenario::fromJson(const QJsonObject& json) {
  const auto& rows = toNumbers(json[kKeyRows], 1, kStretchMax);
  const auto& columns = toNumbers(json[kKeyColumns], 1, kStretchMax);

  CTrkScenario scenario;
  if (!rows || !columns || !scenario.setRows(rows->size()) || !scenario.setColumns(columns->size())) {
    return {};
  }
  scenario.stretchRows = *rows;
  scenario.stretchColumns = *columns;
  scenario.showReadout = json[kKeyReadout].toBool(true);
  scenario.showLabels = json[kKeyLabels].toBool(false);
  QStringList pointColumns = json[kKeyPointColumns].toVariant().toStringList();
  pointColumns.removeDuplicates();
  if (!pointColumns.isEmpty()) {
    scenario.columnsOfPoints = pointColumns;
  }

  QSet<qint32> graphIds;
  const QJsonArray& parts = json[kKeyParts].toArray();
  for (const QJsonValue& value : parts) {
    const QJsonObject& object = value.toObject();
    const QString& name = object[kKeyType].toString();
    const auto it = std::find_if(std::cbegin(kPartNames), std::cend(kPartNames),
                                 [&name](const part_name_t& entry) { return entry.name == name; });
    if (it == std::cend(kPartNames)) {
      // of a newer version
      continue;
    }
    const auto& cells = toNumbers(object[kKeyCells], 0, kMaxCount);
    if (!cells || (cells->size() != 4) ||
        !scenario.place(it->type, {cells->at(0), cells->at(1), cells->at(2), cells->at(3)})) {
      return {};
    }
    if (it->type == Part::eGraph) {
      const qint32 id = object[kKeyGraphId].toInt();
      const std::optional<CPlotSetup>& setup = CPlotSetup::fromStringList(object[kKeySetup].toVariant().toStringList());
      if ((id < 1) || graphIds.contains(id) || !setup) {
        return {};
      }
      graphIds << id;
      scenario.placed.last().graphId = id;
      scenario.placed.last().setup = *setup;
    }
  }

  const QJsonObject& limits = json[kKeyLimits].toObject();
  for (auto it = limits.begin(); it != limits.end(); ++it) {
    const QJsonObject& object = it.value().toObject();
    scenario.setLimit(it.key(), {object[kKeyMin].toDouble(NOFLOAT), object[kKeyMax].toDouble(NOFLOAT)});
  }
  return scenario;
}

const QStringList& CTrkScenario::defaultPointColumns() {
  // the keys of CTrkPtModel::columnKey()
  static const QStringList keys = {"#num",   "#time",  "#ele",    "#delta",   "#dist",
                                   "#speed", "#slope", "#ascent", "#descent", "#position"};
  return keys;
}

void CTrkScenario::setLimit(const QString& key, const limit_t& limit) {
  if (limit == limit_t()) {
    graphLimits.remove(key);
  } else {
    graphLimits[key] = limit;
  }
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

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

#ifndef CTRKSCENARIO_H
#define CTRKSCENARIO_H

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QRect>
#include <QStringList>
#include <optional>

#include "helpers/ILimitStore.h"
#include "plot/CPlotSetup.h"
#include "units/IUnit.h"

/**
   @brief What the track details show: the parts in a grid, their sizes and the values of the graphs

   Knows no track and no widget. A QRect of cells has the column as x and the row as y.
 */
class CTrkScenario {
 public:
  enum class Part { eGraph, eMap, eSummary, eActivities, eComment, eSummaryComment, eSurface, ePointInfo, ePoints };

  struct part_t {
    Part type = Part::eGraph;
    QRect cells;
    qint32 graphId = 0; /**< graphs only: unique in the scenario, others have 0 */
    CPlotSetup setup;   /**< graphs only: no values for a new one */

    bool operator==(const part_t&) const = default;
  };

  /** The limits of a value in all graphs, in its base unit; NOFLOAT is no limit */
  using limit_t = ILimitStore::limit_t;

  static constexpr qint32 kMaxCount = 50;       /**< most rows or columns */
  static constexpr qint32 kStretchNormal = 100; /**< share of a row or column in the size, relative to the others */

  bool operator==(const CTrkScenario&) const = default;

  qint32 rows() const { return stretchRows.size(); }
  qint32 columns() const { return stretchColumns.size(); }
  /** @return the smallest number of rows the parts allow */
  qint32 minRows() const;
  /** @return the smallest number of columns the parts allow */
  qint32 minColumns() const;
  /**
     @brief Add empty rows or remove the last ones

     @return false if a part is in the way or @p count is out of range; nothing changes then
   */
  bool setRows(qint32 count);
  /** @brief As setRows() for the columns */
  bool setColumns(qint32 count);

  const QList<qint32>& rowStretch() const { return stretchRows; }
  const QList<qint32>& columnStretch() const { return stretchColumns; }
  void setRowStretch(qint32 row, qint32 stretch);
  void setColumnStretch(qint32 column, qint32 stretch);

  const QList<part_t>& parts() const { return placed; }
  /** @return the index in parts() of the part covering the cell, -1 if it is empty */
  qsizetype indexAt(qint32 row, qint32 column) const;
  /** @return the part covering the cell, nullptr if it is empty; valid until the next change */
  const part_t* partAt(qint32 row, qint32 column) const;
  /** @return the parts not in the grid; graphs are never among them */
  QList<Part> unusedParts() const;
  /** @return true if @p cells are in the grid and no part but the one at @p idxIgnore covers one of them */
  bool isFree(const QRect& cells, qsizetype idxIgnore = -1) const;

  /**
     @brief Put a part that is not in the grid yet into empty cells; a graph is always a new one, without values

     @return false if the cells are not empty or the part is in the grid already
   */
  bool place(Part type, const QRect& cells);

  // idx is the index of a part in parts(); but for remove() the parts keep theirs

  /** @brief Take the part out of the grid; a graph is gone with its values */
  void remove(qsizetype idx);
  /**
     @brief Move the part to @p cells, which may overlap its present ones

     @return false if another part is in the way
   */
  bool move(qsizetype idx, const QRect& cells);
  /** @brief Let the two parts take each other's cells */
  void swap(qsizetype idx1, qsizetype idx2);
  /**
     @brief Bring the edges of the part as close to those of @p cells as the other parts and the grid allow; it keeps at
            least one of its cells
   */
  void resize(qsizetype idx, const QRect& cells);

  /** @return false if there is no such graph */
  bool setGraphSetup(qint32 graphId, const CPlotSetup& setup);

  /** @return the limits by the key of the value; values without limits are not listed */
  const QMap<QString, limit_t>& limits() const { return graphLimits; }
  limit_t limit(const QString& key) const { return graphLimits.value(key); }
  void setLimit(const QString& key, const limit_t& limit);

  /** @return the keys of the columns the table of track points has if nobody selected others */
  static const QStringList& defaultPointColumns();
  /** @return the keys of the shown columns of the track point table, from left to right */
  const QStringList& pointColumns() const { return columnsOfPoints; }
  void setPointColumns(const QStringList& keys) { columnsOfPoints = keys; }

  /** @return true if the graphs show the names of the waypoints */
  bool areLabelsShown() const { return showLabels; }
  void setLabelsShown(bool on) { showLabels = on; }

  bool isReadoutShown() const { return showReadout; }
  void setReadoutShown(bool on) { showReadout = on; }

  /** @return the scenario as JSON, to be stored */
  QJsonObject toJson() const;
  /**
     @brief Read what toJson() wrote; parts of an unknown type are left out

     @return the scenario, none if @p json is not valid
   */
  static std::optional<CTrkScenario> fromJson(const QJsonObject& json);

 private:
  QList<qint32> stretchRows = {kStretchNormal};
  QList<qint32> stretchColumns = {kStretchNormal};
  QList<part_t> placed;
  QMap<QString, limit_t> graphLimits;
  QStringList columnsOfPoints = defaultPointColumns();
  bool showLabels = false;
  bool showReadout = true;
};

#endif  // CTRKSCENARIO_H

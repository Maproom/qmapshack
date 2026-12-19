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

#ifndef CPLOTDATA_H
#define CPLOTDATA_H

#include <QColor>
#include <QIcon>
#include <QList>
#include <QPolygonF>
#include <QString>
#include <QTimeZone>

#include "plot/CPlotAxis.h"
#include "units/IUnit.h"

/**
   @brief Everything one graph shows, in stored units

   A value class without widgets or tracks. A missing value is NOFLOAT.
 */
class CPlotData {
 public:
  enum class YSide { eLeft, eRight };
  /** The number of series colours, see CPlotRenderer::seriesColor() */
  static constexpr qint32 kColorCount = 8;

  struct axis_t {
    QString label;     /**< e.g. "Elevation" */
    QString unit;      /**< shown unit, e.g. "m" */
    qreal scale = 1.0; /**< stored to shown unit */
  };

  struct extent_t {
    qreal min = NOFLOAT;
    qreal max = NOFLOAT;
    bool isValid() const { return min != NOFLOAT; }
  };

  struct series_t {
    /** @return y range, invalid if no point has a value */
    extent_t yExtent() const;

    QString label;
    YSide side = YSide::eLeft;
    QPolygonF points;     /**< y NOFLOAT is a gap */
    QString limitKey;     /**< the value whose limits apply */
    QList<qint32> ids;    /**< ascending id of each point, e.g. its index in the track; empty: no values at the focus */
    qint32 digits = 1;    /**< decimals of a single value in the shown unit */
    qint32 colorIdx = -1; /**< see CPlotRenderer::seriesColor(); -1: the series' index */
    qint32 listPos = 0; /**< place in the legend and the focus values, ascending; equal places keep the series' order */
  };

  struct marker_t {
    qreal x = NOFLOAT;
    qreal y = NOFLOAT; /**< NOFLOAT: no stem */
    QIcon icon;
    QString label;
    YSide side = YSide::eLeft; /**< the axis of y */
  };

  struct xrange_t {
    qreal x1 = NOFLOAT;
    qreal x2 = NOFLOAT;
    QColor color; /**< invalid: a part without activity */
    QString label;
    QIcon icon;
  };

  explicit CPlotData(CPlotAxis::Kind kind = CPlotAxis::Kind::eLinear) : xKind(kind) {}

  /**
     @brief Append a series; points without x are dropped, with their ids

     @return the index of the series
   */
  qsizetype addSeries(const series_t& newSeries);

  const QList<series_t>& series() const { return seriesList; }

  /** @return x range of all points with a value, invalid if there is none */
  extent_t xExtent() const;

  /** @return y range of all series on @p side, invalid if there is none */
  extent_t yExtent(YSide side) const;

  /** @return y of a series at the point focusId, NOFLOAT if it has none */
  qreal focusValue(qsizetype idxSeries) const;

  CPlotAxis::Kind xKind;
  QTimeZone timeZone = QTimeZone::UTC; /**< labels of a time axis */

  QString title; /**< text below the graph, e.g. the track name */
  QString hint;  /**< shown in place of a graph without data; empty: that the track has none */

  axis_t xAxis;
  axis_t yAxisLeft;
  axis_t yAxisRight;

  QList<marker_t> markers;   /**< waypoints, info points */
  QList<xrange_t> xranges;   /**< activities */
  bool isXRangeLine = false; /**< the xranges as a line on the x axis, else in the fill of the first series */
  bool isFirstFilled = true; /**< the first series is filled down to its base */

  qreal selectionX1 = NOFLOAT;
  qreal selectionX2 = NOFLOAT;
  qreal focusX = NOFLOAT;
  qint32 focusId = NOIDX; /**< the point at focusX; x alone can stand for several points */

 private:
  QList<series_t> seriesList;
};

#endif  // CPLOTDATA_H

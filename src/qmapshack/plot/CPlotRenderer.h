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

#ifndef CPLOTRENDERER_H
#define CPLOTRENDERER_H

#include <QCoreApplication>
#include <QMargins>
#include <QRect>

#include "plot/CPlotData.h"
#include "plot/CPlotStyle.h"

class QFontMetrics;
class QPaintDevice;
class QPainter;
class QPalette;

/**
   @brief Lays out and paints one graph into any painter

   Used by the widget, screenshots and prints alike. Holds data and style by value; Qt's implicit sharing keeps
   the copies cheap.
 */
class CPlotRenderer {
  Q_DECLARE_TR_FUNCTIONS(CPlotRenderer)

 public:
  CPlotRenderer(const CPlotData& plotData, const CPlotStyle& plotStyle);

  /** @brief Show x from @p min to @p max, stored unit */
  void setXView(qreal min, qreal max);
  /** @brief Move the focus to @p x, NOFLOAT for none, at the point @p id of the series; no new layout */
  void setFocus(qreal x, qint32 id) {
    data.focusX = x;
    data.focusId = id;
  }
  /** @brief Show the box with the values at the focus, or only their dots; no new layout */
  void setValueBoxShown(bool yes) { isValueBoxShown = yes; }
  /** @brief Select x from @p x1 to @p x2, NOFLOAT for none; no new layout */
  void setSelection(qreal x1, qreal x2) {
    data.selectionX1 = x1;
    data.selectionX2 = x2;
  }
  /** @brief Show y of @p side from @p min to @p max, stored unit */
  void setYView(CPlotData::YSide side, qreal min, qreal max);
  /** @brief Back to the extent of the data */
  void resetView();

  CPlotData::extent_t xView() const { return viewX; }
  CPlotData::extent_t yView(CPlotData::YSide side) const;

  /** @return false if there is nothing to draw but "No data for this track" */
  bool hasData() const;

  /**
     @return space the axes, labels and marker icons need around the graph area inside @p rect
     @param device where the text is drawn, for its resolution; nullptr: the screen
   */
  QMargins requiredMargins(const QRect& rect, const QPaintDevice* device = nullptr) const;
  /** @brief Margins at least this wide, so graphs in a column align */
  void setMinMargins(const QMargins& margins) { minMargins = margins; }

  /**
     @return the graph area inside @p rect; kept for xAt() and pxOf()
     @param device as for requiredMargins(); render() passes its painter's device
   */
  QRectF layout(const QRect& rect, const QPaintDevice* device = nullptr);

  /**
     @brief Lay out and paint the whole graph into @p rect

     @param highlight  draw the frame of Frame::eRounded as hovered or selected
     @param withSelectionAndFocus  false: leave them to renderSelectionAndFocus()
   */
  void render(QPainter& p, const QRect& rect, const QPalette& palette, bool highlight = false,
              bool withSelectionAndFocus = true);
  /** @brief Selection, then the focus line, its label and values, for the last layout(), over the graph */
  void renderSelectionAndFocus(QPainter& p, const QRect& rect, const QPalette& palette, bool highlight = false) const;

  /** @return x of a horizontal pixel position, NOFLOAT outside the graph area */
  qreal xAt(qreal px) const;
  /** @return horizontal pixel position of @p x, NOFLOAT outside the x view */
  qreal pxOf(qreal x) const;

  /** @return the colour of series @p idx for a light or dark @p palette; repeats past the end of the list */
  static QColor seriesColor(qsizetype idx, const QPalette& palette);
  /** @return the fill of @p color: mixed into the background, so colours of one hue stay apart */
  static QColor fillColor(const QColor& color, const QPalette& palette);
  /** @return the colour of an activity's line: its own, lifted on a dark background */
  static QColor activityLineColor(const QColor& color, const QPalette& palette);

  /**
     @brief The parts of a series inside [x1, x2], cut at the view's ends and at gaps

     @return polylines in stored units; a part of one point is a point between two gaps
   */
  static QList<QPolygonF> visibleRuns(const QPolygonF& points, qreal x1, qreal x2);

 private:
  struct axes_t {
    CPlotAxis x;
    CPlotAxis yLeft;
    CPlotAxis yRight;
  };

  axes_t makeAxes() const;
  const CPlotAxis& axisY(CPlotData::YSide side) const;
  qreal pyOf(CPlotData::YSide side, qreal y) const;
  qint32 markerBarHeight(const QRect& rect) const;

  /** @brief All series in their order, the first with its fill */
  void drawSeries(QPainter& p, const QPalette& palette) const;
  /** @brief The area below @p item down to @p base, per x range in its colour */
  void drawActivityFill(QPainter& p, const QPalette& palette, const CPlotData::series_t& item,
                        const CPlotAxis& axisYItem, qreal base) const;
  void drawSelection(QPainter& p, const QPalette& palette) const;
  /** @return the colour of series @p idx: the one chosen for it, else by @p idx */
  QColor colorOf(qsizetype idx, const QPalette& palette) const;
  /** @brief The activities as a line on the x axis, each with its icon where it fits */
  void drawActivityLine(QPainter& p, const QPalette& palette) const;
  void drawMarkers(QPainter& p, const QPalette& palette, const QRect& rect) const;
  void drawMarkerLabels(QPainter& p, const QPalette& palette) const;
  void drawGrid(QPainter& p, const QPalette& palette) const;
  void drawScales(QPainter& p, const QPalette& palette, const QFontMetrics& fm) const;
  /** @brief The minimum and maximum of the data as numbers inside the graph, next to their axis */
  void drawExtents(QPainter& p, const QPalette& palette, const QFontMetrics& fm) const;
  void drawAxisLabels(QPainter& p, const QPalette& palette, const QRect& outer, const QFontMetrics& fm) const;
  /** @return each activity of the legend once, in order of appearance */
  QList<const CPlotData::xrange_t*> legendActivities() const;
  /** @return the indices of the series in the order of the legend and the focus values */
  QList<qsizetype> seriesInListOrder() const;
  /** @return true if the legend row shows */
  bool hasLegend() const;
  void drawLegend(QPainter& p, const QPalette& palette, const QRect& rect, const QFontMetrics& fm) const;
  void drawFocus(QPainter& p, const QPalette& palette) const;
  /** @brief A dot on each series at the focus and a box with their values beside the focus line */
  void drawFocusValues(QPainter& p, const QPalette& palette, const QRect& rect) const;
  /** @brief The label of the marker nearest the focus above the graph, while marker labels are off */
  void drawFocusLabel(QPainter& p, const QPalette& palette, const QRect& rect) const;

  CPlotData data;
  CPlotStyle style;
  bool isValueBoxShown = true; /**< false: the values at the focus have their dots, no box */

  CPlotData::extent_t viewX;
  CPlotData::extent_t viewYLeft;
  CPlotData::extent_t viewYRight;

  QMargins minMargins;
  const QPaintDevice* paintDevice = nullptr; /**< from the last layout() */
  QRectF graphArea;
  axes_t axes;
};

#endif  // CPLOTRENDERER_H

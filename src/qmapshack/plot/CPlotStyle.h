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

#ifndef CPLOTSTYLE_H
#define CPLOTSTYLE_H

#include <QFont>

/**
   @brief How a graph is drawn: font, sizes and which parts show

   No colours: the renderer takes them from the palette it is given.
 */
class CPlotStyle {
 public:
  enum class Frame {
    eNone,   /**< plain background */
    eRounded /**< rounded border, for the profile icon on the map */
  };

  /** @return the graph in a dialog or a window: scales, labels, legend */
  static CPlotStyle normal(const QFont& font);
  /** @return the profile icon on the map: only the graph and the title */
  static CPlotStyle icon(const QFont& font);
  /** @return the small graph of the range tool: no scales, labels, legend, markers or margins */
  static CPlotStyle simple(const QFont& font);

  QFont font;
  qreal lineWidth = 3;        /**< series line, logical pixels */
  bool showMargins = true;    /**< half a character around the graph */
  bool showAxisLabels = true; /**< text below the x and beside the y axis */
  bool showTitle = false;     /**< the data's title below the graph */
  bool showScales = true;     /**< tic labels */
  bool showLegend = true;     /**< with two or more series or any activity */
  bool showMarkers = true;    /**< icon and stem of each marker */
  bool showMarkerLabels = false;
  bool showFocusValues = true; /**< a box with the value of each series at the focus line */
  bool showActivities = true;  /**< the x ranges: as a line or in the fill of the first series, and in the legend */
  Frame frame = Frame::eNone;
};

#endif  // CPLOTSTYLE_H

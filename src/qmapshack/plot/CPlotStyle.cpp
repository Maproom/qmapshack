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

#include "plot/CPlotStyle.h"

CPlotStyle CPlotStyle::normal(const QFont& font) {
  CPlotStyle style;
  style.font = font;
  return style;
}

CPlotStyle CPlotStyle::icon(const QFont& font) {
  CPlotStyle style;
  style.font = font;
  style.lineWidth = 2;
  style.showAxisLabels = false;
  style.showTitle = true;
  style.showScales = false;
  style.showLegend = false;
  style.showMarkers = false;
  style.showFocusValues = false;
  style.showActivities = false;
  style.frame = Frame::eRounded;
  return style;
}

CPlotStyle CPlotStyle::simple(const QFont& font) {
  CPlotStyle style;
  style.font = font;
  style.lineWidth = 2;
  style.showMargins = false;
  style.showAxisLabels = false;
  style.showScales = false;
  style.showLegend = false;
  style.showMarkers = false;
  style.showFocusValues = false;
  return style;
}

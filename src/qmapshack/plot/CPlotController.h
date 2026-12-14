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

#ifndef CPLOTCONTROLLER_H
#define CPLOTCONTROLLER_H

#include <QCoreApplication>

#include "gis/trk/CPropertyTrk.h"
#include "plot/CPlotData.h"

class CGisItemTrk;
class CLimit;
class CPlotRenderer;

/**
   @brief Connects the plot classes to a track

   Builds the data of a graph from the track and resolves units, fonts and limits for the plot classes.
 */
class CPlotController {
  Q_DECLARE_TR_FUNCTIONS(CPlotController)

 public:
  /**
     @brief The elevation profile over distance: elevation, DEM and interpolated elevation as series, waypoints
            and track point infos as markers, activities as x ranges

     Hidden points are left out.
   */
  static CPlotData profileData(CGisItemTrk& trk);

  /** @brief One property of the track over distance or time, activities as x ranges; hidden points are left out */
  static CPlotData propertyData(const CGisItemTrk& trk, const CPropertyTrk::property_t& prop);

  /**
     @brief Show the left y axis within @p limit, the data's extent where it sets no bound

     @param factor  shown unit of the limit per stored unit of the data
   */
  static void applyLimit(CPlotRenderer& renderer, const CPlotData& data, const CLimit& limit, qreal factor);
};

#endif  // CPLOTCONTROLLER_H

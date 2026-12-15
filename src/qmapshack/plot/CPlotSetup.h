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

#ifndef CPLOTSETUP_H
#define CPLOTSETUP_H

#include <QList>
#include <QString>

#include "gis/trk/CKnownExtension.h"
#include "plot/CPlotData.h"

/**
   @brief What a graph shows of a track: its values and the x axis
 */
class CPlotSetup {
 public:
  /** The key of the elevation from DEM files; it is no data source of a track */
  static constexpr QLatin1StringView kDem{"ql:dem"};

  struct value_t {
    QString key; /**< a data source of the track, see CKnownExtension, or kDem */
    CPlotData::YSide side = CPlotData::YSide::eLeft;
  };

  /** @return elevation and DEM over distance */
  static CPlotSetup profile() { return {{{CKnownExtension::internalEle}, {kDem}}}; }

  /** @return the key of the limits for the value @p key: the DEM has those of the elevation */
  static QString limitKey(const QString& key) { return key == kDem ? CKnownExtension::internalEle : key; }

  QList<value_t> values; /**< the first one is filled; a side shows only values in the unit of its first one */
  CPlotAxis::Kind xKind = CPlotAxis::Kind::eLinear; /**< eLinear: distance, eTime: time */
};

#endif  // CPLOTSETUP_H

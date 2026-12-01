/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler <oliver.eichler@gmx.de>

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
#pragma once

#include <point.h>

#include <cstdint>
#include <limits>

using mapunit_t = int32_t;

inline mapunit_t degToMapUnit(double deg) {
  constexpr double DELTA = 360.0 / (1 << 24) / 2 + 360.0;
  constexpr double RESCALE = (1 << 24) / 360.0;
  constexpr int UNDO360 = 1 << 24;

  return (int)((deg + DELTA) * RESCALE) - UNDO360;
}

class CCoord {
 public:
  CCoord() {}
  CCoord(mapunit_t lon, mapunit_t lat) : lat(lat), lon(lon) {}
  CCoord(const CPointF& pt) {
    lat = degToMapUnit(pt.y);
    lon = degToMapUnit(pt.x);
  }
  ~CCoord() = default;

  const CPointF& operator=(const CPointF& pt) {
    lat = degToMapUnit(pt.y);
    lon = degToMapUnit(pt.x);
    return pt;
  }

  mapunit_t getLatitude() const { return lat; }
  mapunit_t getLongitude() const { return lon; }

 private:
  mapunit_t lat = 0;
  mapunit_t lon = 0;
};

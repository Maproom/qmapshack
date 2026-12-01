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

#include "types/CSubdiv.h"

#include <algorithm>
#include <cassert>

#include "items/CTile.h"
#include "types/CMapLevel.h"

CSubdiv::CSubdiv(const CMapLevel& maplevel, uint16_t n, double northbound, double eastbound, double southbound,
                 double westbound)
    : northbound_(northbound),
      eastbound_(eastbound),
      southbound_(southbound),
      westbound_(westbound),
      zoom_(maplevel.zoom()),
      shift_(24 - maplevel.bits()),
      n_(n)

{
  // centre on a multiple of 2^shift; width and height are the half extents at the level's resolution
  const mapunit_t minLon = degToMapUnit(westbound_);
  const mapunit_t maxLon = degToMapUnit(eastbound_);
  const mapunit_t minLat = degToMapUnit(southbound_);
  const mapunit_t maxLat = degToMapUnit(northbound_);
  const mapunit_t mask = (1 << shift_) - 1;
  const mapunit_t lon = ((minLon + maxLon) / 2 + mask) & ~mask;
  const mapunit_t lat = ((minLat + maxLat) / 2 + mask) & ~mask;
  center_ = CCoord(lon, lat);

  width_ = std::min(((2 * (lon - minLon) + 1) / 2 + mask) >> shift_, 0x7fff);
  height_ = std::min(((2 * (lat - minLat) + 1) / 2 + mask) >> shift_, 0xffff);
}

mapunit_t CSubdiv::roundLatToLocalShifted(mapunit_t absval) const {
  mapunit_t val = absval - center_.getLatitude();
  val += ((1 << shift_) / 2);

  mapunit_t deltaLat = val >> shift_;
  assert(deltaLat >= -0x8000 && deltaLat <= 0x7fff && "roundLatToLocalShifted");
  return deltaLat;
}

mapunit_t CSubdiv::roundLonToLocalShifted(mapunit_t absval) const {
  mapunit_t val = absval - center_.getLongitude();
  val += ((1 << shift_) / 2);

  mapunit_t deltaLon = val >> shift_;
  assert(deltaLon >= -0x8000 && deltaLon <= 0x7fff && "roundLonToLocalShifted");
  return deltaLon;
}

void CSubdiv::addTile(const CTile& tile) {
  const bytes_t& data = tile.encode(*this);
  append(polygon2_, data);
}

bytes_t CSubdiv::encode() const {
  bytes_t data;

  put8(data, rgnOffset_ & 0x0FF);
  put8(data, (rgnOffset_ >> 8) & 0x0FF);
  put8(data, (rgnOffset_ >> 16) & 0x0FF);
  put8(data, elements_);

  mapunit_t centerLon = center_.getLongitude();
  mapunit_t centerLat = center_.getLatitude();
  put8(data, centerLon & 0x0FF);
  put8(data, (centerLon >> 8) & 0x0FF);
  put8(data, (centerLon >> 16) & 0x0FF);
  put8(data, centerLat & 0x0FF);
  put8(data, (centerLat >> 8) & 0x0FF);
  put8(data, (centerLat >> 16) & 0x0FF);

  uint16_t terminate = 0x8000;  // todo: right now  we always terminate
  put16(data, uint16_t(width_ | terminate));
  put16(data, uint16_t(height_));
  if (next_ > 0) {
    put16(data, uint16_t(next_));
  }

  return data;
}

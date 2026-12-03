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

#include "items/CTile.h"

#include <cassert>

#include "helpers/COutline.h"
#include "types/CSubdiv.h"

CTile::CTile(uint32_t indexTile, uint32_t sizeTile, uint32_t indexLabel)
    : CPolyline(0x10613), indexTile_(indexTile), indexLabel_(indexLabel), sizeTile_(sizeTile) {}

void CTile::setBoundaries(double northbound, double eastbound, double southbound, double westbound) {
  northbound_ = northbound;
  eastbound_ = eastbound;
  southbound_ = southbound;
  westbound_ = westbound;

  // Garmin's order: south-west first, counter-clockwise
  points_.push_back({westbound_, southbound_});
  points_.push_back({eastbound_, southbound_});
  points_.push_back({eastbound_, northbound_});
  points_.push_back({westbound_, northbound_});
}

#define GARMIN_DEG(x) \
  ((x) < 0x800000 ? (double)(x) * 360.0 / 16777216.0 : (double)((x) - 0x1000000) * 360.0 / 16777216.0)

bytes_t CTile::encode(const CSubdiv& subdiv) const {
  // corners as shifted deltas to the subdivision centre; the first goes into the record, the steps into the outline
  std::vector<std::pair<int32_t, int32_t>> corners;
  for (const CPointF& pt : points_) {
    const CCoord co(pt);
    corners.emplace_back(subdiv.roundLonToLocalShifted(co.getLongitude()),
                         subdiv.roundLatToLocalShifted(co.getLatitude()));
  }
  std::vector<std::pair<int32_t, int32_t>> steps;
  for (size_t i = 1; i < corners.size(); i++) {
    steps.emplace_back(corners[i].first - corners[i - 1].first, corners[i].second - corners[i - 1].second);
  }

  const mapunit_t deltaLon = corners.front().first;
  const mapunit_t deltaLat = corners.front().second;

  bytes_t data;

  uint32_t t = type();
  if (indexLabel_ != 0) {
    t |= 0x20;  // has label
  }
  t |= 0x80;  // has extra bytes information

  put8(data, t >> 8);
  put8(data, t);
  put16(data, deltaLon & 0xFFFF);
  put16(data, deltaLat & 0xFFFF);

  const bytes_t outline = encodeOutline(steps, hasExtendedType());
  int blen = static_cast<int>(outline.size());
  assert(blen > 1 && "zero length bitstream");
  assert(blen < 0x10000 && "bitstream too long");

  if (blen >= 0x7f) {
    put8(data, (blen << 2) | 2);
    put8(data, (blen << 2) >> 8);
  } else {
    put8(data, (blen << 1) | 1);
  }

  append(data, outline);

  if (indexLabel_ != 0) {
    put8(data, indexLabel_);
    put8(data, indexLabel_ >> 8);
    put8(data, indexLabel_ >> 16);
  }

  // the index width must fit the subfile's tile count, else tiles are misplaced: 0x2b 1 byte, 0x2d 2 bytes
  put8(data, 0xE0);
  if (indexBytes_ == 1) {
    put8(data, 0x2b);
    put8(data, indexTile_);
  } else {
    put8(data, 0x2d);
    put16(data, indexTile_);
  }
  put32(data, degToMapUnit(northbound_) << 8);
  put32(data, degToMapUnit(eastbound_) << 8);
  put32(data, degToMapUnit(southbound_) << 8);
  put32(data, degToMapUnit(westbound_) << 8);
  put32(data, sizeTile_);

  return data;
}

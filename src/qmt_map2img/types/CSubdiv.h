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

#include "helpers/bytes.h"
#include "types/coords.h"

class CTile;
class CMapLevel;

class CSubdiv {
 public:
  using number_t = int16_t;

  CSubdiv(const CMapLevel& maplevel, uint16_t n, double northbound, double eastbound, double southbound,
          double westbound);
  virtual ~CSubdiv() = default;

  uint8_t zoom() const { return zoom_; }
  uint8_t shift() const { return shift_; }

  mapunit_t roundLatToLocalShifted(mapunit_t absval) const;
  mapunit_t roundLonToLocalShifted(mapunit_t absval) const;
  const CCoord& center() const { return center_; }

  void addTile(const CTile& tile);

  double northbound() const { return northbound_; }
  double eastbound() const { return eastbound_; }
  double southbound() const { return southbound_; }
  double westbound() const { return westbound_; }

  void setNext(number_t n) { next_ = n; }
  number_t number() const { return n_; }

  bytes_t encode() const;

  const bytes_t& polygon2() { return polygon2_; }
  const bytes_t& polyline2() { return polyline2_; }
  const bytes_t& point2() { return point2_; }

 private:
  double northbound_;
  double eastbound_;
  double southbound_;
  double westbound_;

  uint32_t rgnOffset_ = 0;
  uint8_t elements_ = 0;

  CCoord center_;
  uint8_t zoom_ = 0;
  uint8_t shift_ = 0;

  number_t next_ = -1;
  number_t n_ = -1;

  mapunit_t width_ = 0;
  mapunit_t height_ = 0;

  bytes_t polygon2_;
  bytes_t polyline2_;
  bytes_t point2_;
};

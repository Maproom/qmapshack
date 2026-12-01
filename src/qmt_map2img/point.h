/**********************************************************************************************
    Copyright (C) 2021 Oliver Eichler <oliver.eichler@gmx.de>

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

/** A point in map coordinates: x is longitude or easting, y is latitude or northing. */
struct CPointF {
  double x = 0;
  double y = 0;

  CPointF& operator*=(double f) {
    x *= f;
    y *= f;
    return *this;
  }
  bool operator==(const CPointF& o) const { return x == o.x && y == o.y; }
  bool operator!=(const CPointF& o) const { return !(*this == o); }
};

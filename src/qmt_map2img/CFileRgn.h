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

#include "headers/CHdrRgn.h"
#include "helpers/bytes.h"
#include "sections/CRgn2.h"
#include "sections/CRgn3.h"
#include "sections/CRgn4.h"
#include "sections/CSection.h"

class CFileRgn {
 public:
  CFileRgn();
  virtual ~CFileRgn() = default;

  const CHdrRgn& header() const { return hdrRgn; }

  uint32_t addPolygons2(const bytes_t& polygons) { return rgn2.addPolygons2(polygons); }
  uint32_t addPolylines2(const bytes_t& polylines) { return rgn3.addPolylines2(polylines); }
  uint32_t addPoints2(const bytes_t& points) { return rgn4.addPoints2(points); }

  void writeHdr(std::ostream& file);
  void writeData(std::ostream& file);

 private:
  CHdrRgn hdrRgn;

  CSection rgn1;
  CRgn2 rgn2;
  CRgn3 rgn3;
  CRgn4 rgn4;
  CSection rgn5;
};

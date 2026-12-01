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

#include "sections/CTre8.h"

#include <algorithm>

CTre8::CTre8() { sizeRecord_ = 3; }

// records per type: type, highest map level holding it, subtype
static void writeTypes(bytes_t& data, const std::map<uint32_t, std::set<uint8_t> >& types) {
  for (const auto& [extType, levels] : types) {
    put8(data, (extType >> 8) & 0x0FF);
    put8(data, *levels.rbegin());
    put8(data, extType & 0x0FF);
  }
}

void CTre8::write(std::ostream& file) {
  data_.clear();
  writeTypes(data_, polylines_);
  writeTypes(data_, polygons_);
  writeTypes(data_, points_);
  ISection::write(file);
}

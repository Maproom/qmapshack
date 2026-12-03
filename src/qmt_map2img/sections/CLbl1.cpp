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

#include "sections/CLbl1.h"

#include "helpers/cp1252.h"

CLbl1::CLbl1() {}

uint32_t CLbl1::add(const std::string& str) {
  uint32_t offset = static_cast<uint32_t>(data_.size());
  append(data_, utf8ToCp1252(str));
  data_.push_back('\0');
  return offset;
}

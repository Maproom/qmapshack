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

#include "headers/IHdrSubfile.h"

#include <cassert>
#include <cstring>

#include "CException.h"
#include "helpers/timestamp.h"

IHdrSubfile::IHdrSubfile(uint16_t size, const std::string& typeSpecifier) {
  common_.size = size;

  assert(typeSpecifier.size() == 3 && "Size of typeSpecifier must be 3");
  const std::string& t = "GARMIN " + typeSpecifier;
  // 10 characters, no terminator
  memcpy(common_.type, t.data(), sizeof(common_.type));

  const std::tm now = utcNow();
  common_.year = now.tm_year + 1900;
  common_.month = now.tm_mon + 1;
  common_.day = now.tm_mday;
  common_.hour = now.tm_hour;
  common_.minute = now.tm_min;
  common_.second = now.tm_sec;
}

void IHdrSubfile::write(std::ostream& file) { file.write((const char*)&common_, sizeof(common_)); }

uint32_t IHdrSubfile::offset() const {
  if (offset_ & 0xFFFFFFFF00000000LL) {
    throw CException("Offset of header exceeds 32 bit");
  }

  return offset_;
}

uint32_t IHdrSubfile::size() const {
  if (size_ & 0xFFFFFFFF00000000LL) {
    throw CException("Size of header exceeds 32 bit");
  }

  return size_;
}

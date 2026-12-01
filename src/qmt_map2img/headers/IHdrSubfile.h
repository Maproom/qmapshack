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

#include <cstdint>
#include <ostream>
#include <string>

#include "helpers/bytes.h"

using uint24_t = uint8_t[3];

class IHdrSubfile {
 public:
  IHdrSubfile(uint16_t size, const std::string& typeSpecifier);
  virtual ~IHdrSubfile() = default;

  virtual void write(std::ostream& file);
  uint32_t offset() const;
  uint32_t size() const;

 protected:
  uint64_t offset_ = 0;
  uint64_t size_ = 0;

 private:
#pragma pack(1)
  struct common_t {
    uint16_t size;
    char type[10];  ///< 0x00000002 .. 0x0000000B
    const uint8_t byte0x0000000C = 1;
    const uint8_t flag = 0;  ///< 0x0000000D
    int16_t year;
    int8_t month;
    int8_t day;
    int8_t hour;
    int8_t minute;
    int8_t second;
  };
#ifdef WIN32
#pragma pack()
#else
#pragma pack(0)
#endif
  common_t common_;
};

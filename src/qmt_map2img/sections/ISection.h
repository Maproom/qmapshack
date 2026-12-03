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

#include "helpers/bytes.h"

class ISection {
 public:
  ISection();
  virtual ~ISection() = default;

  virtual void write(std::ostream& file);
  uint32_t offset() const;
  uint32_t size() const;
  uint16_t sizeRecord() const { return sizeRecord_; }

 protected:
  uint64_t offset_ = 0;
  uint64_t size_ = 0;
  uint16_t sizeRecord_ = 0;
  /** offset() and size() refuse a section over 4 GB, so 32-bit offsets into it are safe */
  bytes_t data_;
};

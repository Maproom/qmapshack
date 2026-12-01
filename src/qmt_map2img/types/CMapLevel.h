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
#include <vector>

#include "types/CSubdiv.h"

class CMapLevel {
 public:
  CMapLevel(uint8_t zoom, uint8_t bits);
  virtual ~CMapLevel() = default;

  void write(std::ostream& file, bool& first);

  std::vector<CSubdiv>& subdivs() { return subdivs_; }

  uint8_t zoom() const { return zoom_; }
  uint8_t bits() const { return bits_; }

  bool operator<(const CMapLevel& m) const { return m.zoom() < zoom_; }

  bool operator==(const CMapLevel& m) const { return m.zoom() == zoom_; }

 private:
  uint8_t zoom_ = 0;
  uint8_t bits_ = 0;
  std::vector<CSubdiv> subdivs_;
};

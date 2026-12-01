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

#include "CMapLevel.h"

CMapLevel::CMapLevel(uint8_t zoom, uint8_t bits) : zoom_(zoom), bits_(bits) {}

void CMapLevel::write(std::ostream& file, bool& first) {
  bytes_t data;

  // the top level carries the inherited flag 0x80; zoom_ itself stays unflagged for lookups by zoom
  put8(data, first ? (zoom_ | 0x80) : zoom_);
  first = false;
  put8(data, bits_);
  put16(data, uint16_t(subdivs_.size()));

  ::write(file, data);
}

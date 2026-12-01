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

#include "sections/CTre1.h"

#include <algorithm>

CTre1::CTre1() {}

CMapLevel& CTre1::maplevel(uint8_t zoom) {
  for (CMapLevel& maplevel : maplevels_) {
    if (maplevel.zoom() == zoom) {
      return maplevel;
    }
  }

  maplevels_.push_back(CMapLevel(zoom, 24 - zoom));

  std::sort(maplevels_.begin(), maplevels_.end());

  return maplevel(zoom);
}

void CTre1::write(std::ostream& file) {
  offset_ = pos(file);

  bool first = true;
  for (CMapLevel& maplevel : maplevels_) {
    maplevel.write(file, first);
    file.flush();
  }

  size_ = pos(file) - offset_;
}

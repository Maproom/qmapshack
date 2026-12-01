/**********************************************************************************************
    Copyright (C) 2026 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "helpers/CImgGeometry.h"

#include <algorithm>

img_geometry_t imgGeometry(uint32_t numBlocks, uint32_t blockSize) {
  img_geometry_t g;

  // E = ceil((N + 1) * B / 512)
  const uint64_t bytes = (uint64_t(numBlocks) + 1) * blockSize;
  const uint64_t E = (bytes + 511) / 512;
  g.sectorCount = uint32_t(E);

  // first h, s, c with h * s * c > E, else 128, 32, 0x400
  uint32_t h = 128, s = 32, c = 0x400;
  bool found = false;
  for (uint32_t hh : {16, 32, 64, 128, 256}) {
    for (uint32_t ss : {4, 8, 16, 32}) {
      for (uint32_t cc : {0x20, 0x40, 0x80, 0x100, 0x200, 0x3FF}) {
        if (uint64_t(hh) * ss * cc > E) {
          h = hh;
          s = ss;
          c = cc;
          found = true;
          break;
        }
      }
      if (found) break;
    }
    if (found) break;
  }
  g.heads = uint16_t(h);
  g.sectors = uint16_t(s);
  g.cylinders = uint16_t(c);

  g.blocks = uint16_t(std::min<uint64_t>(E * 512 / blockSize, 0xFFFF));

  // end position of sector l = E - 1
  const uint64_t l = E - 1;
  const uint64_t endCyl = l / (uint64_t(s) * h);
  g.endHead = uint8_t((l / s) % h);
  g.endSector = uint8_t(((l % s) + 1) | (((endCyl >> 8) & 0x03) << 6));
  g.endCylinder = uint8_t(endCyl & 0xFF);

  return g;
}

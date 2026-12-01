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

#pragma once

#include <cstdint>

/** IMG header geometry for an IMG of numBlocks blocks of blockSize bytes (RASTER_IMG.md, IMG header geometry). */
struct img_geometry_t {
  uint16_t heads = 0;        ///< h, stored at 0x1A and 0x5D
  uint16_t sectors = 0;      ///< s, stored at 0x18 and 0x5F
  uint16_t cylinders = 0;    ///< c, stored at 0x1C
  uint16_t blocks = 0;       ///< stored at 0x63
  uint8_t endHead = 0;       ///< 0x1C3
  uint8_t endSector = 0;     ///< 0x1C4, cylinder bits 8 and 9 included
  uint8_t endCylinder = 0;   ///< 0x1C5
  uint32_t sectorCount = 0;  ///< E, stored at 0x1CA
};

img_geometry_t imgGeometry(uint32_t numBlocks, uint32_t blockSize);

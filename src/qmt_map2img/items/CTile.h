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

#include "helpers/bytes.h"
#include "items/CPolyline.h"

class CTile : public CPolyline {
 public:
  /**
     @brief A raster tile, drawn as extended polygon 0x10613
     @param indexTile   index of the tile in LBL28
     @param sizeTile    size of the JPEG in LBL29
     @param indexLabel  offset of the tile's name in LBL1
   */
  CTile(uint32_t indexTile, uint32_t sizeTile, uint32_t indexLabel);
  virtual ~CTile() = default;

  void setBoundaries(double northbound, double eastbound, double southbound, double westbound);
  /** @brief Width of the tile index: 1 byte for up to 256 tiles in the subfile, else 2. */
  void setIndexBytes(uint8_t bytes) { indexBytes_ = bytes; }

  bytes_t encode(const CSubdiv &subdiv) const;

 private:
  uint32_t indexTile_ = 0;
  uint8_t indexBytes_ = 2;
  uint32_t indexLabel_ = 0;
  uint32_t sizeTile_ = 0;

  double northbound_ = 0;
  double eastbound_ = 0;
  double southbound_ = 0;
  double westbound_ = 0;
};

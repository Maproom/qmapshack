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

#include "headers/CHdrGmapsupp.h"

#include <algorithm>
#include <cstring>

#include "CException.h"
#include "helpers/CImgGeometry.h"
#include "helpers/md4.h"
#include "helpers/timestamp.h"

CHdrGmapsupp::CHdrGmapsupp() {
  const std::tm now = utcNow();

  data_.upMonth = now.tm_mon + 1;
  data_.upYear = now.tm_year;

  data_.year = now.tm_year + 1900;
  data_.month = now.tm_mon + 1;
  data_.day = now.tm_mday;
  data_.hour = now.tm_hour;
  data_.minute = now.tm_min;
  data_.second = now.tm_sec;

  memset(data_.desc1, 0x20, sizeof(data_.desc1));
  memset(data_.desc2, 0x20, sizeof(data_.desc2));
}

uint32_t CHdrGmapsupp::blocksize() const { return data_.blocksize(); }

void CHdrGmapsupp::setDescription(const std::string& str) {
  if (str.size() > 50) {
    throw CException("Description must not exceed 50 characters.");
  }

  memcpy(data_.desc1, str.data(), std::min(sizeof(data_.desc1), str.size()));
  if (str.size() > 20) {
    memcpy(data_.desc2, str.data() + 20, std::min(sizeof(data_.desc2), str.size() - 20));
  }
}

void CHdrGmapsupp::setBlockcount(uint32_t count) { numBlocks = count; }

uint32_t CHdrGmapsupp::hash() const {
  const auto digest = md4(&data_, sizeof(data_));
  uint32_t p[4];
  memcpy(p, digest.data(), sizeof(p));
  return p[0] ^ p[1] ^ p[2] ^ p[3];
}

void CHdrGmapsupp::write(std::ostream& file) {
  writeSizeValues(data_.blocksize());

  file.seekp(0);
  file.write((const char*)&data_, sizeof(data_));
  file.seekp(offsetFAT());
}

void CHdrGmapsupp::writeSizeValues(int32_t blockSize) {
  const img_geometry_t geometry = imgGeometry(numBlocks, blockSize);
  data_.sectors1 = geometry.sectors;
  data_.sectors2 = geometry.sectors;
  data_.heads1 = geometry.heads;
  data_.heads2 = geometry.heads;
  data_.cylinders = geometry.cylinders;
  data_.nBlocks1 = geometry.blocks;
  data_.endHead = geometry.endHead;
  data_.endSector = geometry.endSector;
  data_.endCylinder = geometry.endCylinder;
  data_.nSectors = geometry.sectorCount;
}

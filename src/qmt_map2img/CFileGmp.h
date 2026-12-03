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

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "CFileLbl.h"
#include "CFileRgn.h"
#include "CFileTre.h"
#include "headers/CHdrGmp.h"
#include "headers/CHdrRgn.h"
#include "items/CTile.h"

class CFileGmp {
 public:
  CFileGmp(const std::string& name);
  virtual ~CFileGmp() = default;

  void write(const std::filesystem::path& path);

  void addCopyright(const std::string& str);
  void setDrawPriority(uint8_t priority) { tre.setDrawPriority(priority); }
  CSubdiv& addSubdiv(uint8_t zoom, uint8_t bits, double northbound, double eastbound, double southbound,
                     double westbound);
  CSubdiv& subdivByNumber(CSubdiv::number_t number) { return tre.subdivByNumber(number); }
  const std::string& getName() const { return name; }
  int32_t storedTiles() const { return static_cast<int32_t>(tiles.size()); }
  void addTile(const std::string& path, double northbound, double eastbound, double southbound, double westbound,
               const std::vector<int16_t>& subdivNumbers);

  void remove(const std::filesystem::path& path);

 private:
  std::string name;

  CHdrGmp hdrGmp;

  CFileTre tre;
  CFileRgn rgn;
  CFileLbl lbl;

  static const std::vector<std::string> copyright1;
  static const std::vector<std::string> copyright2;

  bytes_t copyrightData1;
  bytes_t copyrightData2;

  /// tiles with their subdivisions, encoded in write() once the tile count fixes the index width
  std::vector<std::pair<CTile, std::vector<int16_t>>> tiles;

  bool hasPolygon2Section = false;
  bool hasPolyline2Section = false;
  bool hasPoint2Section = false;
};

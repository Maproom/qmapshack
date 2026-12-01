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

#include "CFileGmp.h"

#include <fstream>

#include "CException.h"
#include "items/CTile.h"
#include "version.h"

const std::vector<std::string> CFileGmp::copyright1 = {
    "This map has been created by " WHAT_STR,
    "It might contain copyrighted data and might be restricted in distribution and copying. "
    "Please make sure you have all rights necessary before you use or copy this map.",
    WHAT_STR " is licensed under GPL V3+."};
const std::vector<std::string> CFileGmp::copyright2 = {
    "Please make sure you have all rights necessary before you use or copy this map."};

CFileGmp::CFileGmp(const std::string& name) : name(name), tre(name) {
  for (const std::string& copyright : copyright1) {
    append(copyrightData1, copyright);
    copyrightData1.push_back('\0');
  }

  for (const std::string& copyright : copyright2) {
    append(copyrightData2, copyright);
    copyrightData2.push_back('\0');
  }

  lbl.addLabel("");
  lbl.addLabel("Raster Map");
  tre.addCopyright(lbl.addLabel("Created by " WHAT_STR ". Software published under GPL V3+"));
  tre.setMapNumber(name);
}

void CFileGmp::addCopyright(const std::string& str) { tre.addCopyright(lbl.addLabel(str)); }

CSubdiv& CFileGmp::addSubdiv(uint8_t zoom, uint8_t bits, double northbound, double eastbound, double southbound,
                             double westbound) {
  return tre.addSubdiv(zoom, bits, northbound, eastbound, southbound, westbound);
}

void CFileGmp::addTile(const std::string& path, double northbound, double eastbound, double southbound,
                       double westbound, const std::vector<int16_t>& subdivNumbers) {
  auto [indexTile, sizeTile, offsetLabel] = lbl.addTile(path);
  CTile tile(indexTile, sizeTile, offsetLabel);
  tile.setBoundaries(northbound, eastbound, southbound, westbound);
  tiles.emplace_back(tile, subdivNumbers);
  hasPolygon2Section = true;
}

void CFileGmp::write(const std::filesystem::path& path) {
  // the tile index is 1 byte wide for up to 256 tiles, else 2
  if (tiles.size() > 0x10000) {
    throw CException("Subfile " + name + " holds " + std::to_string(tiles.size()) +
                     " tiles, at most 65536 are supported.");
  }

  const std::filesystem::path filename = path / (name + ".gmp");
  std::ofstream file(filename, std::ios::binary | std::ios::trunc);
  if (!file) {
    throw CException("Failed to open file " + filename.string());
  }

  const uint8_t indexBytes = tiles.size() > 0x100 ? 2 : 1;
  for (auto& [tile, subdivNumbers] : tiles) {
    tile.setIndexBytes(indexBytes);
    for (int16_t number : subdivNumbers) {
      CSubdiv& subdiv = tre.subdivByNumber(number);
      subdiv.addTile(tile);
      tre.addTre8Polygon(tile.type(), subdiv.zoom());
    }
  }

  // finalize some sections like tre2 & tre7 & rgn2..4
  uint16_t tre7RecSize = 0;
  if (hasPoint2Section) {
    tre7RecSize = 12;
  } else if (hasPolyline2Section) {
    tre7RecSize = 8;
  } else if (hasPolygon2Section) {
    tre7RecSize = 5;  // offset and kinds byte
  }
  tre.setTre7RecSize(tre7RecSize);

  for (CMapLevel& maplevel : tre.maplevels()) {
    for (CSubdiv& subdiv : maplevel.subdivs()) {
      if (tre7RecSize == 12) {
        tre.addTre7Record(rgn.addPolygons2(subdiv.polygon2()), rgn.addPolylines2(subdiv.polyline2()),
                          rgn.addPoints2(subdiv.point2()));
      } else if (tre7RecSize == 8) {
        tre.addTre7Record(rgn.addPolygons2(subdiv.polygon2()), rgn.addPolylines2(subdiv.polyline2()));
      } else if (tre7RecSize == 5) {
        tre.addTre7RecordWithKinds(rgn.addPolygons2(subdiv.polygon2()), 1);
      }
    }
  }
  // a final record holds the section ends, giving the last subdivision its size
  if (tre7RecSize == 12) {
    tre.addTre7Record(rgn.addPolygons2({}), rgn.addPolylines2({}), rgn.addPoints2({}));
  } else if (tre7RecSize == 8) {
    tre.addTre7Record(rgn.addPolygons2({}), rgn.addPolylines2({}));
  } else if (tre7RecSize == 5) {
    tre.addTre7RecordWithKinds(rgn.addPolygons2({}), 0);
  }
  tre.finalizeSubdivs();

  // 1st run with placeholders to create offset and sizes
  hdrGmp.write(file);
  ::write(file, copyrightData1);
  tre.writeHdr(file);
  ::write(file, copyrightData2);
  rgn.writeHdr(file);
  lbl.writeHdr(file);

  tre.writeData(file);
  rgn.writeData(file);
  lbl.writeData(file);

  // set offsets and sizes
  hdrGmp.setTre(tre);
  hdrGmp.setRgn(rgn);
  hdrGmp.setLbl(lbl);

  // 2nd run to write headers with offsets
  hdrGmp.write(file);
  tre.writeHdr(file);
  rgn.writeHdr(file);
  lbl.writeHdr(file);

  file.close();
}

void CFileGmp::remove(const std::filesystem::path& path) { std::filesystem::remove(path / (name + ".gmp")); }

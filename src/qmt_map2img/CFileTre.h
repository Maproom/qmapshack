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

#include "headers/CHdrTre.h"
#include "sections/CSection.h"
#include "sections/CTre1.h"
#include "sections/CTre2.h"
#include "sections/CTre3.h"
#include "sections/CTre7.h"
#include "sections/CTre8.h"

class CFileTre {
 public:
  CFileTre(const std::string& mapNumber);
  virtual ~CFileTre() = default;

  const CHdrTre& header() const { return hdrTre; }

  void writeHdr(std::ostream& file);
  void writeData(std::ostream& file);

  void setTre7RecSize(uint16_t size) { tre7.setSizeRecord(size); }
  void addTre7Record(uint32_t offsetPolygon2);
  void addTre7RecordWithKinds(uint32_t offsetPolygon2, uint8_t kinds) {
    tre7.addRecordWithKinds(offsetPolygon2, kinds);
  }
  void addTre7Record(uint32_t offsetPolygon2, uint32_t offsetPolyline2);
  void addTre7Record(uint32_t offsetPolygon2, uint32_t offsetPolyline2, uint32_t offsetPoint2);

  void addTre8Polygon(uint32_t type, uint8_t maplevel);

  void finalizeSubdivs();

  void addCopyright(uint32_t offset) { tre3.add(offset); }

  CSubdiv& addSubdiv(uint8_t zoom, uint8_t bits, double northbound, double eastbound, double southbound,
                     double westbound);

  void setMapNumber(const std::string& str) { hdrTre.setMapId(str); }
  void setDrawPriority(uint8_t priority) { hdrTre.setDrawPriority(priority); }

  std::vector<CMapLevel>& maplevels() { return tre1.maplevels(); }

  CSubdiv& subdivByNumber(CSubdiv::number_t number);

 private:
  uint32_t mapId = 0;

  CHdrTre hdrTre;
  CTre1 tre1;
  CTre2 tre2;
  CTre3 tre3;
  CSection tre4;
  CSection tre5;
  CSection tre6;
  CTre7 tre7;
  CTre8 tre8;
  CSection tre9;
  CSection tre10;

  double northbound_ = -90;
  double eastbound_ = -180;
  double southbound_ = 90;
  double westbound_ = 180;

  uint16_t cntSubdiv_ = 0;
};

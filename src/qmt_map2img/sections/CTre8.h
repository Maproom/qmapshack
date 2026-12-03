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

#include <sections/ISection.h>

#include <map>
#include <set>

/** Table of extended items visibility

  This table keeps the maximum zoom level (minimum resolution) of each
  extended item. Each item has an entry. First lines next areas and
  last points.

  The encoder has to call the add... methods each time it adds and
  item to the rgn file.

*/
class CTre8 : public ISection {
 public:
  CTre8();
  virtual ~CTre8() = default;

  void write(std::ostream& file) override;

  void addPolyline(uint32_t type, uint8_t maplevel) { polylines_[type].insert(maplevel); }
  void addPolygon(uint32_t type, uint8_t maplevel) { polygons_[type].insert(maplevel); }
  void addPoint(uint32_t type, uint8_t maplevel) { points_[type].insert(maplevel); }

  uint16_t numPolylines() const { return static_cast<uint16_t>(polylines_.size()); }
  uint16_t numPolygons() const { return static_cast<uint16_t>(polygons_.size()); }
  uint16_t numPoints() const { return static_cast<uint16_t>(points_.size()); }

 private:
  std::map<uint32_t, std::set<uint8_t> > polylines_;
  std::map<uint32_t, std::set<uint8_t> > polygons_;
  std::map<uint32_t, std::set<uint8_t> > points_;
};

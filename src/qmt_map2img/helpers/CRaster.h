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

#include <string>
#include <vector>

class GDALDataset;

/** The input raster. Unless it is in EPSG:4326 or EPSG:3857 without rotation, it is read through VRTs: a palette
    expanded to RGBA, then warped to EPSG:3857 with an alpha band that is 0 where there is no map. */
class CRaster {
 public:
  explicit CRaster(const std::string& filename);
  ~CRaster();
  CRaster(const CRaster&) = delete;
  CRaster& operator=(const CRaster&) = delete;

  GDALDataset* dataset() const { return static_cast<GDALDataset*>(chain.back()); }
  bool reprojected() const { return reprojected_; }

 private:
  void open(const std::string& filename);
  void close();

  std::vector<void*> chain;  ///< GDALDatasetH: the source, then the VRTs reading it
  bool reprojected_ = false;
};

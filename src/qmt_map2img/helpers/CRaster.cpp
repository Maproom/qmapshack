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

#include "helpers/CRaster.h"

#include <gdal_priv.h>
#include <gdal_utils.h>
#include <ogr_spatialref.h>

#include <cstdlib>

#include "CException.h"

/** @brief EPSG code of the dataset's projection; 0 if it has none. */
static int epsgOf(GDALDataset* dataset) {
  const OGRSpatialReference* oSRS = dataset->GetSpatialRef();
  if (oSRS == nullptr) {
    return 0;
  }
  OGRSpatialReference srs(*oSRS);
  if (srs.GetAuthorityCode(nullptr) == nullptr) {
    srs.AutoIdentifyEPSG();
  }
  const char* name = srs.GetAuthorityName(nullptr);
  const char* code = srs.GetAuthorityCode(nullptr);
  return (name && code && EQUAL(name, "EPSG")) ? atoi(code) : 0;
}

CRaster::CRaster(const std::string& filename) {
  try {
    open(filename);
  } catch (...) {
    close();
    throw;
  }
}

CRaster::~CRaster() { close(); }

void CRaster::close() {
  // the VRTs reference the datasets before them
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    GDALClose(*it);
  }
  chain.clear();
}

void CRaster::open(const std::string& filename) {
  GDALDatasetH source = GDALOpen(filename.c_str(), GA_ReadOnly);
  if (source == nullptr) {
    throw CException("Failed to load raster map: " + filename);
  }
  chain.push_back(source);
  GDALDataset* dataset = GDALDataset::FromHandle(source);
  if (dataset->GetSpatialRef() == nullptr) {
    throw CException("No georeference information found. " + filename);
  }

  double gt[6] = {0, 1, 0, 0, 0, 1};
  dataset->GetGeoTransform(gt);
  const int epsg = epsgOf(dataset);
  if ((epsg == 4326 || epsg == 3857) && gt[2] == 0.0 && gt[4] == 0.0) {
    return;
  }

  // a palette is expanded to RGBA first: resampling indices would mix unrelated colours
  GDALRasterBand* band = dataset->GetRasterBand(1);
  if (dataset->GetRasterCount() == 1 && band != nullptr && band->GetColorTable() != nullptr) {
    const char* argv[] = {"-of", "VRT", "-expand", "rgba", nullptr};
    GDALTranslateOptions* options = GDALTranslateOptionsNew(const_cast<char**>(argv), nullptr);
    GDALDatasetH expanded = GDALTranslate("", chain.back(), options, nullptr);
    GDALTranslateOptionsFree(options);
    if (expanded == nullptr) {
      throw CException("Failed to expand the colour table of " + filename);
    }
    chain.push_back(expanded);
  }

  // pixels without map (outside the source, its NoData or alpha 0) get alpha 0
  const char* argv[] = {"-of", "VRT", "-t_srs", "EPSG:3857", "-r", "cubic", "-dstalpha", nullptr};
  GDALWarpAppOptions* options = GDALWarpAppOptionsNew(const_cast<char**>(argv), nullptr);
  GDALDatasetH src = chain.back();
  GDALDatasetH warped = GDALWarp("", nullptr, 1, &src, options, nullptr);
  GDALWarpAppOptionsFree(options);
  if (warped == nullptr) {
    throw CException("Failed to reproject " + filename + " to EPSG:3857.");
  }
  chain.push_back(warped);
  reprojected_ = true;
}

/**********************************************************************************************
    Copyright (C) 2018 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "CApp.h"

#include <gdal_alg.h>
#include <gdal_priv.h>

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>

CApp::CApp(int32_t ncolors, const std::string& pctFilename, const std::string& sctFilename,
           const std::string& srcFilename, const std::string& tarFilename)
    : ncolors(ncolors),
      pctFilename(pctFilename),
      sctFilename(sctFilename),
      srcFilename(srcFilename),
      tarFilename(tarFilename) {
  GDALAllRegister();
}

int32_t CApp::exec() {
  int32_t res = 0;
  GDALColorTable* ct = nullptr;
  GDALDataset* dsSrc = nullptr;
  try {
    dsSrc = (GDALDataset*)GDALOpenShared(srcFilename.c_str(), GA_ReadOnly);
    if (dsSrc == nullptr) {
      throw std::runtime_error("Failed to open source file.");
    }

    if (dsSrc->GetRasterCount() < 3 || dsSrc->GetRasterCount() > 4) {
      throw std::runtime_error("Raster band count of source file must be either 3 or 4.");
    }

    if (!tarFilename.empty()) {
      std::error_code ec;
      std::filesystem::remove(tarFilename, ec);
    }

    ct = createColorTable(ncolors, pctFilename, dsSrc);
    saveColorTable(ct, sctFilename);
    ditherMap(dsSrc, tarFilename, ct);
  } catch (const std::exception& e) {
    fprintf(stderr, "%s\n", e.what());
    res = -1;
  }

  GDALClose(dsSrc);
  delete ct;
  return res;
}

GDALColorTable* CApp::createColorTable(int32_t ncolors, const std::string& pctFilename, GDALDataset* dataset) {
  if (pctFilename.empty()) {
    GDALColorTable* ct = (GDALColorTable*)GDALCreateColorTable(GPI_RGB);

    printf("Calculate optimal color table from source file\n");

    int ok = GDALComputeMedianCutPCT(dataset->GetRasterBand(1), dataset->GetRasterBand(2), dataset->GetRasterBand(3),
                                     nullptr, ncolors, ct, GDALTermProgress, 0);

    if (ok != CE_None) {
      delete ct;
      throw std::runtime_error("Failed to create color table.");
    }
    return ct;
  }

  GDALDataset* dsPct = (GDALDataset*)GDALOpenShared(pctFilename.c_str(), GA_ReadOnly);
  if (dsPct == nullptr) {
    throw std::runtime_error("Failed to open file with palette.");
  }

  GDALRasterBand* band = dsPct->GetRasterBand(1);

  if ((dsPct->GetRasterCount() != 1) || (band->GetColorInterpretation() != GCI_PaletteIndex)) {
    GDALClose(dsPct);
    throw std::runtime_error("Palette file does not have a single band with a color table");
  }

  int ok = 0;
  band->GetNoDataValue(&ok);

  if (ok || band->GetColorTable()->GetColorEntryCount() > 255) {
    GDALClose(dsPct);
    throw std::runtime_error(
        "The color table must not contain a \"no data\" value and it's size must not exceed 255 colors.");
  }

  GDALColorTable* ct = band->GetColorTable()->Clone();
  GDALClose(dsPct);
  return ct;
}

void CApp::saveColorTable(GDALColorTable* ct, std::string sctFilename) {
  if (sctFilename.empty()) {
    return;
  }

  if (!sctFilename.ends_with(".vrt")) {
    sctFilename += ".vrt";
  }

  printf("Save color table to: %s\n", sctFilename.c_str());

  GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("VRT");
  GDALDataset* dataset = driver->Create(sctFilename.c_str(), 1, 1, 1, GDT_Byte, {});

  dataset->GetRasterBand(1)->SetColorInterpretation(GCI_PaletteIndex);
  dataset->GetRasterBand(1)->SetColorTable(ct);

  dataset->FlushCache();
  GDALClose(dataset);
}

void CApp::ditherMap(GDALDataset* dsSrc, const std::string& tarFilename, GDALColorTable* ct) {
  if (tarFilename.empty()) {
    return;
  }

  const int32_t xsize = dsSrc->GetRasterBand(1)->GetXSize();
  const int32_t ysize = dsSrc->GetRasterBand(1)->GetYSize();

  const char* cargs[] = {"TILED=YES", "COMPRESS=LZW", nullptr};
  GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
  GDALDataset* dataset = driver->Create(tarFilename.c_str(), xsize, ysize, 1, GDT_Byte, (char**)cargs);

  if (dataset == nullptr) {
    throw std::runtime_error("Failed to create target file.");
  }

  try {
    dataset->GetRasterBand(1)->SetColorTable(ct);
    dataset->GetRasterBand(1)->SetNoDataValue(ct->GetColorEntryCount());
    dataset->SetProjection(dsSrc->GetProjectionRef());

    double adfGeoTransform[6] = {0};
    dsSrc->GetGeoTransform(adfGeoTransform);
    dataset->SetGeoTransform(adfGeoTransform);

    printf("Dither source file to target file\n");
    int res = GDALDitherRGB2PCT(dsSrc->GetRasterBand(1), dsSrc->GetRasterBand(2), dsSrc->GetRasterBand(3),
                                dataset->GetRasterBand(1), ct, GDALTermProgress, 0);
    if (res != CE_None) {
      throw std::runtime_error("Failed to dither file.");
    }

    if (dsSrc->GetRasterCount() == 4) {
      GDALRasterBand* alpha = dsSrc->GetRasterBand(4);
      GDALRasterBand* band = dataset->GetRasterBand(1);

      std::vector<uint8_t> buffer1(xsize, 0);
      std::vector<uint8_t> buffer2(xsize, 0);

      const uint8_t nodata = band->GetNoDataValue();
      printf("Apply alpha channel as no data value to target file\n");
      for (int y = 0; y < ysize; y++) {
        GDALTermProgress(double(xsize * y) / (xsize * ysize), 0, 0);
        res = alpha->RasterIO(GF_Read, 0, y, xsize, 1, buffer1.data(), xsize, 1, GDT_Byte, 0, 0);
        if (res != CE_None) {
          throw std::runtime_error("Failed to read from alpha channel.");
        }

        res = band->RasterIO(GF_Read, 0, y, xsize, 1, buffer2.data(), xsize, 1, GDT_Byte, 0, 0);
        if (res != CE_None) {
          throw std::runtime_error("Failed to read from target file.");
        }

        for (int x = 0; x < xsize; x++) {
          if (buffer1[x] != 0xFF) {
            buffer2[x] = nodata;
          }
        }

        res = band->RasterIO(GF_Write, 0, y, xsize, 1, buffer2.data(), xsize, 1, GDT_Byte, 0, 0);
        if (res != CE_None) {
          throw std::runtime_error("Failed to write to target file.");
        }
      }
      GDALTermProgress(1.0, 0, 0);
    }
  } catch (...) {
    GDALClose(dataset);
    throw;
  }

  dataset->FlushCache();
  GDALClose(dataset);
}

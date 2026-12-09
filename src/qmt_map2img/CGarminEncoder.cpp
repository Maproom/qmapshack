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

#include "CGarminEncoder.h"

#include <gdal_priv.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <numbers>
#include <thread>

#include "CException.h"
#include "CFileGmp.h"
#include "CFileImg.h"
#include "helpers/CRaster.h"
#include "helpers/strings.h"

constexpr uint32_t XSIZE_SUPER_TILE = 5120;
constexpr uint32_t YSIZE_SUPER_TILE = 5120;
constexpr uint32_t XSIZE_TILE = 256;
constexpr uint32_t YSIZE_TILE = 256;

bool is_equal(const double lhs, const double rhs) { return fabs(lhs - rhs) <= std::numeric_limits<double>::epsilon(); }

void CTransform::translate(double x, double y) {
  dx += x * m11 + y * m21;
  dy += y * m22 + x * m12;
}

void CTransform::scale(double sx, double sy) {
  m11 *= sx;
  m12 *= sx;
  m21 *= sy;
  m22 *= sy;
}

void CTransform::rotate(double a) {
  const double rad = a * std::numbers::pi / 180.0;
  const double s = std::sin(rad);
  const double c = std::cos(rad);
  const double t11 = c * m11 + s * m21;
  const double t12 = c * m12 + s * m22;
  const double t21 = -s * m11 + c * m21;
  const double t22 = -s * m12 + c * m22;
  m11 = t11;
  m12 = t12;
  m21 = t21;
  m22 = t22;
}

static CTransform geoTransform(GDALDataset* dataset) {
  double adfGeoTransform[6];
  dataset->GetGeoTransform(adfGeoTransform);

  CTransform trFwd;
  trFwd.translate(adfGeoTransform[0], adfGeoTransform[3]);
  trFwd.scale(adfGeoTransform[1], adfGeoTransform[5]);

  if (adfGeoTransform[4] != 0.0) {
    trFwd.rotate(std::atan(adfGeoTransform[2] / adfGeoTransform[4]));
  }
  return trFwd;
}

using pj_context_t = std::unique_ptr<PJ_CONTEXT, decltype(&proj_context_destroy)>;
using pj_t = std::unique_ptr<PJ, decltype(&proj_destroy)>;

/** @brief A PROJ context of its own: PROJ objects must not be shared between threads. */
static pj_context_t newContext() {
  pj_context_t ctx(proj_context_create(), proj_context_destroy);
  if (ctx == nullptr) {
    throw CException("Failed to create a PROJ context.");
  }
  return ctx;
}

/** @brief Transformation from the dataset's projection to EPSG:4326, longitude first, in degrees. */
static pj_t toLonLatOf(PJ_CONTEXT* ctx, GDALDataset* dataset, const std::string& filename) {
  const OGRSpatialReference* srs = dataset->GetSpatialRef();
  if (srs == nullptr) {
    throw CException("No georeference information found. " + filename);
  }
  char* wkt = nullptr;
  const char* const options[] = {"FORMAT=WKT2_2019", nullptr};
  srs->exportToWkt(&wkt, options);
  pj_t pj(proj_create_crs_to_crs(ctx, wkt ? wkt : "", "EPSG:4326", nullptr), proj_destroy);
  CPLFree(wkt);
  if (pj != nullptr) {
    pj.reset(proj_normalize_for_visualization(ctx, pj.get()));
  }
  if (pj == nullptr) {
    throw CException("No georeference information found. " + filename);
  }
  return pj;
}

static CPointF transform(PJ* pj, const CPointF& pt) {
  const PJ_COORD c = proj_trans(pj, PJ_FWD, proj_coord(pt.x, pt.y, 0, 0));
  return {c.xy.x, c.xy.y};
}

/** @brief Write the image as baseline JPEG, quality 75; colours are blended onto black by their alpha. */
static void writeJpeg(const CImage& img, const std::string& path) {
  GDALDriver* driverMem = GetGDALDriverManager()->GetDriverByName("MEM");
  GDALDriver* driverJpeg = GetGDALDriverManager()->GetDriverByName("JPEG");
  if (driverMem == nullptr || driverJpeg == nullptr) {
    throw CException("GDAL lacks the MEM or JPEG driver.");
  }

  std::vector<uint8_t> rgb(size_t(img.width) * img.height * 3);
  for (size_t i = 0; i < img.pixels.size(); i++) {
    const uint32_t pixel = img.pixels[i];
    const uint32_t alpha = pixel >> 24;
    rgb[3 * i + 0] = (((pixel >> 16) & 0xFF) * alpha + 127) / 255;
    rgb[3 * i + 1] = (((pixel >> 8) & 0xFF) * alpha + 127) / 255;
    rgb[3 * i + 2] = ((pixel & 0xFF) * alpha + 127) / 255;
  }

  GDALDataset* mem = driverMem->Create("", img.width, img.height, 3, GDT_Byte, nullptr);
  if (mem == nullptr) {
    throw CException("Failed to create tile " + path);
  }
  CPLErr err = mem->RasterIO(GF_Write, 0, 0, img.width, img.height, rgb.data(), img.width, img.height, GDT_Byte, 3,
                             nullptr, 3, 3 * img.width, 1);
  GDALDataset* jpeg = nullptr;
  if (err == CE_None) {
    const char* options[] = {"QUALITY=75", nullptr};
    jpeg = driverJpeg->CreateCopy(path.c_str(), mem, FALSE, const_cast<char**>(options), nullptr, nullptr);
  }
  GDALClose(mem);
  if (jpeg == nullptr) {
    throw CException("Failed to write tile " + path);
  }
  GDALClose(jpeg);
}

[[noreturn]] static void fatal(const char* msg) {
  std::cerr << msg << std::endl;
  std::abort();
}

CGarminEncoder::CGarminEncoder(const std::string& filename, const CEncoderOptions& options)
    : options(options),
      filename(std::filesystem::absolute(filename).string()),
      basename(std::filesystem::path(filename).filename().string().substr(
          0, std::filesystem::path(filename).filename().string().find('.'))),
      tmpdir(options.tmpdir + "/" + basename + "_") {
  if (!tmpdir.isValid()) {
    throw CException("Could not create temp. working directory in: " + options.tmpdir);
  }
  tmpdir.setAutoRemove(!options.keep);
}

std::string CGarminEncoder::formatDuration(int64_t seconds) {
  char str[32];
  if (seconds >= 3600) {
    snprintf(str, sizeof(str), "%lld:%02lld:%02lld h", (long long)(seconds / 3600), (long long)(seconds / 60 % 60),
             (long long)(seconds % 60));
  } else {
    snprintf(str, sizeof(str), "%lld:%02lld min", (long long)(seconds / 60), (long long)(seconds % 60));
  }
  return str;
}

void CGarminEncoder::print(const char* format, ...) {
  std::lock_guard<std::mutex> lock(mutex);
  va_list args;
  va_start(args, format);
  vfprintf(stdout, format, args);
  va_end(args);
  // a pipe is block buffered: without a flush the caller sees the progress only at the end
  fflush(stdout);
}

bool CGarminEncoder::isSingleColor(const CImage& img) {
  if (img.pixels.empty()) {
    return true;
  }
  const uint32_t color = img.pixels.front();
  return std::all_of(img.pixels.begin(), img.pixels.end(), [color](uint32_t pixel) { return pixel == color; });
}

bool CGarminEncoder::cropToMap(CImage& img, uint32_t& xoff, uint32_t& yoff) {
  // bounding box of the pixels with alpha > 0
  uint32_t x0 = img.width, y0 = img.height, x1 = 0, y1 = 0;
  for (uint32_t y = 0; y < img.height; y++) {
    for (uint32_t x = 0; x < img.width; x++) {
      if (img.pixels[size_t(y) * img.width + x] >> 24) {
        x0 = std::min(x0, x);
        x1 = std::max(x1, x + 1);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y + 1);
      }
    }
  }
  if (x0 >= x1) {
    return false;
  }

  // the width stays a multiple of 4, widened to the left where the tile ends
  const uint32_t width = std::min(img.width, (x1 - x0 + 3) & ~3u);
  x0 = std::min(x0, img.width - width);
  const uint32_t height = y1 - y0;
  if (width == img.width && height == img.height) {
    xoff = yoff = 0;
    return true;
  }

  std::vector<uint32_t> pixels(size_t(width) * height);
  for (uint32_t y = 0; y < height; y++) {
    std::copy_n(img.pixels.begin() + size_t(y0 + y) * img.width + x0, width, pixels.begin() + size_t(y) * width);
  }
  img.pixels = std::move(pixels);
  img.width = width;
  img.height = height;
  xoff = x0;
  yoff = y0;
  return true;
}

void CGarminEncoder::splitIntoTiles() {
  const CRaster raster(filename);
  GDALDataset* dataset = raster.dataset();
  if (raster.reprojected()) {
    print("Reprojecting %s to EPSG:3857\n", filename.c_str());
  }

  // ------- setup projection ---------------
  const pj_context_t ctx = newContext();
  const pj_t toLonLat = toLonLatOf(ctx.get(), dataset, filename);

  // ------- conversion matrix ---------------
  const CTransform trFwd = geoTransform(dataset);

  // ------- bounds and sanity checks ---------------
  uint32_t xsize_px = dataset->GetRasterXSize();
  uint32_t ysize_px = dataset->GetRasterYSize();

  ref1 = trFwd.map({0, 0});
  ref2 = trFwd.map({double(xsize_px), 0});
  ref3 = trFwd.map({double(xsize_px), double(ysize_px)});
  ref4 = trFwd.map({0, double(ysize_px)});

  // longitude and latitude lines must be straight: EPSG:4326 and EPSG:3857 are read as they are, others warped
  const CPointF _ref1 = transform(toLonLat.get(), ref1);
  const CPointF _ref2 = transform(toLonLat.get(), ref2);
  const CPointF _ref3 = transform(toLonLat.get(), ref3);
  const CPointF _ref4 = transform(toLonLat.get(), ref4);

  if (!is_equal(_ref1.y, _ref2.y) || !is_equal(_ref3.y, _ref4.y) || !is_equal(_ref1.x, _ref4.x) ||
      !is_equal(_ref2.x, _ref3.x)) {
    throw CException("Longitude and latitude lines are not straight in " + filename);
  }

  // ground m/px at the centre latitude: 22 bits at 1.8345 m/px, as Garmin's raster maps
  const double pixelDeg = std::abs(_ref2.x - _ref1.x) / xsize_px;
  const double latCentre = (_ref1.y + _ref4.y) / 2 * std::numbers::pi / 180.0;
  const double pixelM = pixelDeg * std::numbers::pi / 180.0 * 6371010.0 * std::cos(latCentre);
  bitsCoarsest = uint8_t(std::clamp(22 - int(std::lround(std::log2(pixelM / 1.8345))), 4, 24));
  // a subfile's half extent must fit the subdivision's 15-bit width and the 16-bit deltas
  const double pixelDegMax = std::max(pixelDeg, std::abs(_ref4.y - _ref1.y) / ysize_px);
  const int bitsFit = int(std::floor(std::log2(0x7fff * 360.0 / (XSIZE_SUPER_TILE / 2 * pixelDegMax))));
  bitsFinest = uint8_t(std::clamp(std::min(bitsCoarsest + 2, bitsFit), 4, 24));
  bitsCoarsest = std::min(bitsCoarsest, bitsFinest);
  print("Levels with %d to %d bits, an empty top level with %d bits\n", bitsFinest, bitsCoarsest, bitsCoarsest - 1);

  // ------- export tiles ---------------
  uint32_t xoff = 0;
  uint32_t yoff = 0;

  const int N = std::ceil(double(xsize_px) / XSIZE_SUPER_TILE);
  const int M = std::ceil(double(ysize_px) / YSIZE_SUPER_TILE);
  if (N * M > 1000) {
    throw CException("The map needs " + std::to_string(N * M) +
                     " subfiles, at most 1000 are supported. Split it into smaller maps: " + filename);
  }

  // subfile names are the FAT names and map IDs, 8 digits: the map name counted up, or longitude 3,
  // latitude 2, running number 3
  const uint32_t firstMapId = options.map.mapname.empty()
                                  ? toUInt(zeroPadded(std::abs(int64_t(std::floor(_ref1.x))), 3) +
                                           zeroPadded(std::abs(int64_t(std::floor(_ref1.y))), 2) + "000")
                                  : toUInt(options.map.mapname);
  if (uint64_t(firstMapId) + N * M - 1 > 99999999) {
    throw CException("The map needs " + std::to_string(N * M) + " map IDs; counted up from " +
                     zeroPadded(firstMapId, 8) + " they exceed 99999999.");
  }

  const int numThreads = options.numThreads;
  const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
  subfilesTotal = N * M;
  const int32_t threads = numThreads > 0 ? numThreads : int32_t(cores);
  const int32_t workers = std::min(subfilesTotal, threads);
  subfilesParallel = workers;
  print("Encoding %d sub-file(s)\n", subfilesTotal);
  encodingStart = std::chrono::steady_clock::now();

  int32_t subfileCount = 0;
  std::vector<std::function<void()>> tasks;

  for (int m = 0; m < M; m++) {
    for (int n = 0; n < N; n++) {
      std::string subfileName = zeroPadded(firstMapId + subfileCount++, 8);

      uint32_t xsize = std::min(XSIZE_SUPER_TILE, xsize_px - xoff);
      uint32_t ysize = std::min(YSIZE_SUPER_TILE, ysize_px - yoff);

      if (numThreads == 1) {
        exportSubfileTile(xoff, yoff, xsize, ysize, filename, subfileName);
      } else {
        tasks.push_back([this, xoff, yoff, xsize, ysize, subfileName]() {
          exportSubfileTile(xoff, yoff, xsize, ysize, filename, subfileName);
        });
      }
      xoff += XSIZE_SUPER_TILE;
    }
    yoff += YSIZE_SUPER_TILE;
    xoff = 0;
  }

  if (!tasks.empty()) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (int32_t i = 0; i < workers; i++) {
      pool.emplace_back([&tasks, &next]() {
        for (size_t t = next++; t < tasks.size(); t = next++) {
          try {
            tasks[t]();
          } catch (const CException& e) {
            std::cerr << e.what();
            exit(-1);
          }
        }
      });
    }
    for (std::thread& thread : pool) {
      thread.join();
    }
  }
}

void CGarminEncoder::exportSubfileTile(uint32_t xoff, uint32_t yoff, uint32_t xsize, uint32_t ysize,
                                       const std::string& filename, const std::string& subfileName) {
  try {
    const CRaster raster(filename);
    GDALDataset* dataset = raster.dataset();

    // ------- setup color table ---------
    std::vector<uint32_t> colortable;
    int rasterBandCount = dataset->GetRasterCount();
    if (rasterBandCount == 1) {
      GDALRasterBand* pBand = dataset->GetRasterBand(1);

      if (nullptr == pBand) {
        throw CException("No bands in file: " + filename);
      }

      if (pBand->GetColorInterpretation() == GCI_PaletteIndex) {
        GDALColorTable* pct = pBand->GetColorTable();
        for (int i = 0; i < pct->GetColorEntryCount(); ++i) {
          const GDALColorEntry& e = *pct->GetColorEntry(i);
          colortable.push_back((uint32_t(e.c4 & 0xFF) << 24) | (uint32_t(e.c1 & 0xFF) << 16) |
                               (uint32_t(e.c2 & 0xFF) << 8) | uint32_t(e.c3 & 0xFF));
        }
      } else if (pBand->GetColorInterpretation() == GCI_GrayIndex) {
        for (uint32_t i = 0; i < 256; ++i) {
          colortable.push_back(0xFF000000 | (i << 16) | (i << 8) | i);
        }
      } else {
        throw CException("File must be 8 bit palette or gray indexed. " + filename);
      }

      int success = 0;
      double idx = pBand->GetNoDataValue(&success);
      if (success) {
        if ((idx >= 0) && (idx < colortable.size())) {
          colortable[size_t(idx)] &= 0x00FFFFFF;
        } else {
          throw CException("Index for no data value is out of bound. " + filename);
        }
      }

      // indices without an entry are transparent black; an empty table is a gray ramp
      if (colortable.empty()) {
        for (uint32_t i = 0; i < 256; ++i) {
          colortable.push_back(0xFF000000 | (i << 16) | (i << 8) | i);
        }
      }
      colortable.resize(256, 0);
    }

    // ------- setup projection ---------------
    const pj_context_t ctx = newContext();
    const pj_t toLonLat = toLonLatOf(ctx.get(), dataset, filename);

    // ------- conversion matrix ---------------
    const CTransform trFwd = geoTransform(dataset);

    const std::filesystem::path dir = tmpdir.path();

    const CPointF ref1 = transform(toLonLat.get(), trFwd.map({double(xoff), double(yoff)}));
    const CPointF ref2 = transform(toLonLat.get(), trFwd.map({double(xoff + xsize), double(yoff + ysize)}));

    const int N = std::ceil(double(xsize) / XSIZE_TILE);
    const int M = std::ceil(double(ysize) / YSIZE_TILE);

    uint32_t xoffTile = 0;
    uint32_t yoffTile = 0;

    CFileGmp gmpFile(subfileName);
    if (!options.map.copyright.empty()) {
      gmpFile.addCopyright(options.map.copyright);
    }
    gmpFile.setDrawPriority(options.map.drawPriority);
    // an empty top level above the levels holding the tiles
    // numbers only: adding a level re-sorts the levels and invalidates references to subdivisions
    std::vector<CSubdiv::number_t> levelNumbers;
    for (int zoom = bitsFinest - bitsCoarsest + 1; zoom >= 0; --zoom) {
      levelNumbers.push_back(
          gmpFile.addSubdiv(uint8_t(zoom), uint8_t(bitsFinest - zoom), ref1.y, ref2.x, ref2.y, ref1.x).number());
    }
    for (size_t i = 0; i + 1 < levelNumbers.size(); ++i) {
      gmpFile.subdivByNumber(levelNumbers[i]).setNext(levelNumbers[i + 1]);
    }

    const std::vector<CSubdiv::number_t> subdivNumbers(levelNumbers.begin() + 1, levelNumbers.end());

    int32_t tileCount = 0;
    for (int m = 0; m < M; m++) {
      for (int n = 0; n < N; n++) {
        uint32_t xsizeTile = std::min(XSIZE_TILE, xsize - xoffTile) & 0xFFFFFFFC;
        uint32_t ysizeTile = std::min(YSIZE_TILE, ysize - yoffTile);
        uint32_t x = xoff + xoffTile;
        uint32_t y = yoff + yoffTile;

        CImage img;
        img.width = xsizeTile;
        img.height = ysizeTile;

        if (rasterBandCount == 1) {
          GDALRasterBand* pBand = dataset->GetRasterBand(1);

          std::vector<uint8_t> indices(size_t(xsizeTile) * ysizeTile);
          CPLErr err = pBand->RasterIO(GF_Read, x, y, xsizeTile, ysizeTile, indices.data(), xsizeTile, ysizeTile,
                                       GDT_Byte, 0, 0);
          if (err != CE_None) {
            throw CException("Failed to export tile from " + subfileName);
          }

          img.pixels.resize(indices.size());
          for (size_t i = 0; i < indices.size(); i++) {
            img.pixels[i] = colortable[indices[i]];
          }

        } else {
          img.pixels.assign(size_t(xsizeTile) * ysizeTile, 0xFFFFFFFF);

          std::vector<uint8_t> buffer(size_t(xsizeTile) * ysizeTile);

          for (int b = 1; b <= rasterBandCount; ++b) {
            GDALRasterBand* pBand = dataset->GetRasterBand(b);

            CPLErr err = pBand->RasterIO(GF_Read, x, y, xsizeTile, ysizeTile, buffer.data(), xsizeTile, ysizeTile,
                                         GDT_Byte, 0, 0);
            if (err != CE_None) {
              throw CException("Failed to export tile from " + subfileName);
            }

            // bands other than gray, red, green, blue and alpha are ignored
            int shift = -1;
            switch (pBand->GetColorInterpretation()) {
              case GCI_GrayIndex:
                for (size_t i = 0; i < buffer.size(); ++i) {
                  img.pixels[i] = (img.pixels[i] & 0xFF000000) | (uint32_t(buffer[i]) * 0x010101);
                }
                break;
              case GCI_RedBand:
                shift = 16;
                break;
              case GCI_GreenBand:
                shift = 8;
                break;
              case GCI_BlueBand:
                shift = 0;
                break;
              case GCI_AlphaBand:
                shift = 24;
                break;
              default:
                break;
            }
            if (shift >= 0) {
              const uint32_t mask = ~(uint32_t(0xFF) << shift);
              for (size_t i = 0; i < buffer.size(); ++i) {
                img.pixels[i] = (img.pixels[i] & mask) | (uint32_t(buffer[i]) << shift);
              }
            }
          }
        }
        uint32_t xcrop = 0;
        uint32_t ycrop = 0;
        if (cropToMap(img, xcrop, ycrop)) {
          saveTile(img, trFwd, x + xcrop, y + ycrop, img.width, img.height, dir, toLonLat.get(), ++tileCount, gmpFile,
                   subdivNumbers);
        }

        xoffTile += XSIZE_TILE;
      }
      yoffTile += XSIZE_TILE;
      xoffTile = 0;
    }

    gmpFile.write(dir);

    // tileCount counts single coloured tiles too, which are not stored
    if (gmpFile.storedTiles() == 0) {
      gmpFile.remove(dir);
    }

    const int32_t done = ++subfilesDone;
    if (done == subfilesTotal || done < subfilesParallel) {
      print("Exported tiles for sub-file %s: %d of %d\n", subfileName.c_str(), done, subfilesTotal);
    } else {
      // the time per sub-file so far times the sub-files left; before the first parallel round has ended, sub-files
      // still running would count as no time
      const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - encodingStart).count();
      const int64_t left = std::llround(elapsed / done * (subfilesTotal - done));
      print("Exported tiles for sub-file %s: %d of %d, about %s left\n", subfileName.c_str(), done, subfilesTotal,
            formatDuration(left).c_str());
    }
  } catch (const CException& e) {
    fatal(e.what());
  }
}

void CGarminEncoder::saveTile(const CImage& img, const CTransform& trFwd, uint32_t x, uint32_t y, uint32_t xsizeTile,
                              uint32_t ysizeTile, const std::filesystem::path& path, PJ* toLonLat, uint32_t tileCount,
                              CFileGmp& gmpFile, const std::vector<CSubdiv::number_t>& subdivNumbers) {
  if (!isSingleColor(img)) {
    // unique across subfiles: they are encoded in parallel into the same folder
    const std::string tilepath = (path / (gmpFile.getName() + "_" + zeroPadded(tileCount, 5) + ".jpg")).string();
    writeJpeg(img, tilepath);

    const CPointF ref1 = transform(toLonLat, trFwd.map({double(x), double(y)}));
    const CPointF ref2 = transform(toLonLat, trFwd.map({double(x + xsizeTile), double(y + ysizeTile)}));

    gmpFile.addTile(tilepath, ref1.y, ref2.x, ref2.y, ref1.x, subdivNumbers);

    std::filesystem::remove(tilepath);
  }
}

void CGarminEncoder::createImage(const std::string& filename) {
  print("Writing %s\n", filename.c_str());
  const CMapInfo& map = options.map;
  CFileImg tableFAT;
  tableFAT.setDescription(map.description);
  const std::filesystem::path& dir = tmpdir.path();

  char hash[16];
  snprintf(hash, sizeof(hash), "%X", tableFAT.hash());
  const std::string filenameMps = std::string(hash) + ".mps";
  const std::filesystem::path pathMps = dir / filenameMps;

  std::ofstream fileMps(pathMps, std::ios::binary | std::ios::trunc);
  if (!fileMps) {
    throw CException("Failed to open file " + pathMps.string());
  }
  bytes_t mps;

  const std::string& familyName = map.familyName.empty() ? map.description : map.familyName;
  const std::string& seriesName = map.seriesName.empty() ? map.description : map.seriesName;
  // a string with its terminating 0
  auto putString = [&mps](const std::string& str) { append(mps, str.c_str(), str.size() + 1); };

  std::vector<std::filesystem::path> files;
  for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir)) {
    if (entry.is_regular_file()) {
      files.push_back(entry.path());
    }
  }
  std::sort(files.begin(), files.end(),
            [](const std::filesystem::path& a, const std::filesystem::path& b) { return a.filename() < b.filename(); });

  // map blocks, product block, mapset block
  for (const std::filesystem::path& path : files) {
    if (filenameMps == path.filename().string()) {
      continue;
    }

    tableFAT << path;

    const std::string& name = path.filename().string();
    const uint32_t mapId = toUInt(name.substr(0, name.find('.')));
    put8(mps, 0x4c);
    put16(mps,
          static_cast<uint16_t>(8 + seriesName.size() + 1 + map.description.size() + 1 + map.areaName.size() + 1 + 8));
    put16(mps, map.productId);
    put16(mps, map.familyId);
    put32(mps, mapId);
    putString(seriesName);
    putString(map.description);
    putString(map.areaName);
    put32(mps, mapId);
    put32(mps, 0);
  }

  put8(mps, 0x46);
  put16(mps, static_cast<uint16_t>(4 + familyName.size() + 1));
  put16(mps, map.productId);
  put16(mps, map.familyId);
  putString(familyName);

  put8(mps, 0x56);
  put16(mps, static_cast<uint16_t>(familyName.size() + 2));
  putString(familyName);
  put8(mps, 0);

  write(fileMps, mps);
  fileMps.close();
  if (!fileMps) {
    throw CException("Failed to write file " + pathMps.string());
  }
  tableFAT << pathMps;
  tableFAT.finalize();

  tableFAT.write(filename);
}

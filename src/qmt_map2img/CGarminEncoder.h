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

#include <point.h>
#include <proj.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "helpers/CTempDir.h"
#include "types/CSubdiv.h"

class CFileGmp;

/** Affine transformation with the semantics of QTransform: operations added later apply to the point first. */
struct CTransform {
  double m11 = 1, m12 = 0, m21 = 0, m22 = 1, dx = 0, dy = 0;

  void translate(double x, double y);
  void scale(double sx, double sy);
  /** @param a angle in degrees */
  void rotate(double a);
  CPointF map(const CPointF& p) const { return {m11 * p.x + m21 * p.y + dx, m12 * p.x + m22 * p.y + dy}; }
};

/** A tile's pixels as 0xAARRGGBB. */
struct CImage {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint32_t> pixels;
};

/** Map identity; strings in codepage 1252, the copyright in UTF-8. */
struct CMapInfo {
  std::string mapname;      ///< first subfile's map ID, 8 digits; empty: from the position
  std::string description;  ///< IMG header and MPS map blocks, 1 to 50 characters
  std::string familyName;   ///< MPS product and mapset blocks; empty: description
  std::string seriesName;   ///< MPS map blocks; empty: description
  std::string areaName;     ///< MPS map blocks
  std::string copyright;    ///< TRE3 copyright label, UTF-8; empty: none
  uint16_t familyId = 2300;
  uint16_t productId = 1;
  uint8_t drawPriority = 0x14;
};

struct CEncoderOptions {
  int numThreads = -1;  ///< 1 runs single threaded, more than 1 sets the thread count, else one per core
  std::string tmpdir;   ///< existing folder for the working folder
  bool keep = false;    ///< keep the working folder
  CMapInfo map;
};

class CGarminEncoder {
 public:
  CGarminEncoder(const std::string& filename, const CEncoderOptions& options);
  virtual ~CGarminEncoder() = default;

  void splitIntoTiles();
  void createImage(const std::string& filename);

 private:
  void print(const char* format, ...);
  /** @return seconds as "m:ss min", from one hour on as "h:mm:ss h" */
  static std::string formatDuration(int64_t seconds);
  void exportSubfileTile(uint32_t xoff, uint32_t yoff, uint32_t xsize, uint32_t ysize, const std::string& filename,
                         const std::string& subfileName);
  bool isSingleColor(const CImage& img);
  /** @brief Crop img to the bounding box of its pixels with alpha > 0, the width a multiple of 4.
      @return false if no pixel has alpha > 0; else xoff, yoff are the crop's offset in the tile */
  static bool cropToMap(CImage& img, uint32_t& xoff, uint32_t& yoff);
  void saveTile(const CImage& img, const CTransform& trFwd, uint32_t x, uint32_t y, uint32_t xsizeTile,
                uint32_t ysizeTile, const std::filesystem::path& path, PJ* toLonLat, uint32_t tileCount,
                CFileGmp& gmpFile, const std::vector<CSubdiv::number_t>& subdivNumbers);
  std::mutex mutex;

  CEncoderOptions options;
  std::string filename;
  std::string basename;
  CTempDir tmpdir;

  CPointF ref1;
  CPointF ref2;
  CPointF ref3;
  CPointF ref4;

  uint8_t bitsFinest = 24;   /**< bits of level 0; each further level one bit fewer */
  uint8_t bitsCoarsest = 22; /**< bits of the coarsest level with tiles; an empty level above */

  int32_t subfilesTotal = 0;                           /**< sub-files of the map, for the progress messages */
  int32_t subfilesParallel = 1;                        /**< sub-files encoded at the same time */
  std::atomic<int32_t> subfilesDone = 0;               /**< sub-files encoded so far, by all threads */
  std::chrono::steady_clock::time_point encodingStart; /**< start of the encoding, for the time left */
};

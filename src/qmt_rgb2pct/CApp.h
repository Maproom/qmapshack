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

#ifndef CAPP_H
#define CAPP_H

#include <gdal.h>

#include <cstdint>
#include <string>

class GDALColorTable;
class GDALDataset;

/** Converts an RGB(A) raster into one band with a colour table. */
class CApp {
 public:
  CApp(int32_t ncolors, const std::string& pctFilename, const std::string& sctFilename, const std::string& srcFilename,
       const std::string& tarFilename);
  virtual ~CApp() = default;

  int32_t exec();

 private:
  static GDALColorTable* createColorTable(int32_t ncolors, const std::string& pctFilename, GDALDataset* dataset);
  static void saveColorTable(GDALColorTable* ct, std::string sctFilename);
  static void ditherMap(GDALDataset* dsSrc, const std::string& tarFilename, GDALColorTable* ct);

  int32_t ncolors = 0;
  std::string pctFilename;
  std::string sctFilename;
  std::string srcFilename;
  std::string tarFilename;
};

#endif  // CAPP_H

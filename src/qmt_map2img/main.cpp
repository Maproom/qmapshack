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

#include <cpl_conv.h>
#include <gdal_priv.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "CException.h"
#include "CGarminEncoder.h"
#include "helpers/cp1252.h"
#include "helpers/strings.h"
#include "version.h"

static std::string helpText(const std::string& tmpPath) {
  return "Usage: " _MKSTR(APPLICATION_NAME) " [options] <raster>\n"
         "Encode a raster map into a Garmin IMG file (" WHAT_STR ").\n"
         "\n"
         "The raster is any file GDAL reads, either one 8 bit band with a colour table or gray values, or\n"
         "red, green, blue and optionally alpha bands (other bands are ignored). A raster in a projection other\n"
         "than EPSG:4326 or EPSG:3857 is reprojected to EPSG:3857. It is cut into subfiles of 5120 x 5120 px,\n"
         "at most 1000, and those into tiles of 256 x 256 px. Tiles are cut to the pixels with map; pixels\n"
         "without map (outside the raster, NoData, alpha 0) are black. Tiles of one colour are left out.\n"
         "\n"
         "Options:\n"
         "  -o, --output <file>         IMG file to write, replaced if it exists. Required.\n"
         "  -j <threads>                Subfiles encoded in parallel; 1 runs single threaded.\n"
         "                              Default: one per CPU core\n"
         "  --tmpdir <dir>              Existing folder for the working folder <raster name>_XXXXXX, which\n"
         "                              is removed at the end. Default: " +
         tmpPath +
         "\n"
         "  --keep                      Keep the working folder (subfiles and MPS file).\n"
         "  -h, --help                  Show this help.\n"
         "  -v, --version               Show the version.\n"
         "\n"
         "Map options (values as --option=value or --option value; text is stored in codepage 1252):\n"
         "  -n, --mapname <number>      Map ID of the first subfile, 8 digits; the next subfiles count up.\n"
         "                              Default: longitude 3, latitude 2 and running number 3 digits\n"
         "  --description <text>        Map name, shown in the device's map list; at most 50 characters.\n"
         "                              Default: the raster's file name, cut to 50 characters\n"
         "  --family-id <number>        Family ID, 1 to 65535. Default: 2300\n"
         "  --product-id <number>       Product ID within the family, 1 to 65535. Default: 1\n"
         "  --family-name <text>        Family name. Default: the description\n"
         "  --series-name <text>        Series name. Default: the description\n"
         "  --area-name <text>          Area name. Default: empty\n"
         "  --copyright-message <text>  Copyright message. Default: none\n"
         "  --draw-priority <number>    Draw priority, 0 to 255; maps with higher values are drawn on top.\n"
         "                              Default: 20\n";
}

/** @brief Parse a decimal number in [min, max]; false if str is no such number. */
static bool parseNumber(const std::string& str, uint32_t min, uint32_t max, uint32_t& number) {
  bool ok = false;
  number = toUInt(str, &ok);
  return ok && number >= min && number <= max;
}

int main(int argc, char** argv) {
  std::string tmpPath = std::filesystem::temp_directory_path().string();
  while (tmpPath.size() > 1 && tmpPath.back() == '/') {
    tmpPath.pop_back();
  }

  CEncoderOptions options;
  options.tmpdir = tmpPath;
  CMapInfo& map = options.map;
  std::string output;
  std::vector<std::string> sourcefiles;

  auto fail = [&](const std::string& msg) {
    std::cerr << msg << "\n" << helpText(tmpPath);
    exit(-1);
  };

  for (int i = 1; i < argc; i++) {
    const std::string arg = argv[i];
    // value of an option: "--tmpdir dir", "--tmpdir=dir", "-j 4", "-j4"
    auto value = [&](const std::string& name, const std::string& inline_) -> std::string {
      if (!inline_.empty()) {
        return inline_;
      }
      if (i + 1 >= argc) {
        fail("Missing value after '" + name + "'.");
      }
      return argv[++i];
    };

    // true for "-x", "-xvalue", "--long" and "--long=value"
    auto is = [&](const char* shortName, const char* longName) {
      const std::string s = shortName ? shortName : "";
      const std::string l = longName ? longName : "";
      return (!s.empty() && arg.rfind(s, 0) == 0) || (!l.empty() && (arg == l || arg.rfind(l + "=", 0) == 0));
    };
    // inline value of the option matched by is()
    auto inlineValue = [&](const char* shortName, const char* longName) -> std::string {
      if (longName && arg.rfind(std::string(longName), 0) == 0) {
        return arg.size() > strlen(longName) ? arg.substr(strlen(longName) + 1) : "";
      }
      return arg.substr(strlen(shortName));
    };

    if (arg == "-h" || arg == "--help") {
      std::cout << helpText(tmpPath);
      exit(0);
    } else if (arg == "-v" || arg == "--version") {
      std::cout << WHAT_STR << "\n";
      exit(0);
    } else if (is("-o", "--output")) {
      output = value(arg, inlineValue("-o", "--output"));
    } else if (is("-n", "--mapname")) {
      map.mapname = value(arg, inlineValue("-n", "--mapname"));
      if (map.mapname.size() != 8 || map.mapname.find_first_not_of("0123456789") != std::string::npos) {
        fail("The map name must be a number of 8 digits: '" + map.mapname + "'.");
      }
    } else if (is(nullptr, "--description")) {
      const std::string str = value(arg, inlineValue(nullptr, "--description"));
      map.description = utf8ToCp1252(str);
      // the IMG header holds 50 characters
      if (map.description.empty() || map.description.size() > 50) {
        fail("The description must have 1 to 50 characters: '" + str + "'.");
      }
    } else if (is(nullptr, "--family-id") || is(nullptr, "--product-id")) {
      const bool family = is(nullptr, "--family-id");
      const std::string str = value(arg, inlineValue(nullptr, family ? "--family-id" : "--product-id"));
      uint32_t number = 0;
      if (!parseNumber(str, 1, 65535, number)) {
        fail(std::string(family ? "The family ID" : "The product ID") + " must be 1 to 65535: '" + str + "'.");
      }
      (family ? map.familyId : map.productId) = number;
    } else if (is(nullptr, "--draw-priority")) {
      const std::string str = value(arg, inlineValue(nullptr, "--draw-priority"));
      uint32_t number = 0;
      if (!parseNumber(str, 0, 255, number)) {
        fail("The draw priority must be 0 to 255: '" + str + "'.");
      }
      map.drawPriority = number;
    } else if (is(nullptr, "--family-name") || is(nullptr, "--series-name") || is(nullptr, "--area-name") ||
               is(nullptr, "--copyright-message")) {
      const std::string option = arg.substr(0, arg.find('='));
      const std::string str = value(arg, inlineValue(nullptr, option.c_str()));
      const std::string str1252 = utf8ToCp1252(str);
      if (str1252.size() > 255) {
        fail("'" + option + "' takes at most 255 characters.");
      }
      // labels are converted by LBL, so the copyright stays UTF-8
      (option == "--family-name"   ? map.familyName
       : option == "--series-name" ? map.seriesName
       : option == "--area-name"   ? map.areaName
                                   : map.copyright) = option == "--copyright-message" ? str : str1252;
    } else if (arg == "--keep") {
      options.keep = true;
    } else if (arg == "--tmpdir" || arg.rfind("--tmpdir=", 0) == 0) {
      options.tmpdir = value(arg, arg.size() > 9 ? arg.substr(9) : "");
    } else if (arg.rfind("-j", 0) == 0) {
      const std::string& str = value(arg, arg.substr(2));
      try {
        options.numThreads = std::stoi(str);
      } catch (const std::exception&) {
        options.numThreads = 0;
      }
    } else if (arg.size() > 1 && arg[0] == '-') {
      fail("Unknown option '" + arg + "'.");
    } else {
      sourcefiles.push_back(arg);
    }
  }

  if (sourcefiles.size() != 1) {
    fail(sourcefiles.empty() ? "No raster given." : "Only one raster can be given.");
  }
  if (output.empty()) {
    fail("No IMG file given (-o).");
  }
  if (map.description.empty()) {
    map.description = utf8ToCp1252(std::filesystem::path(sourcefiles[0]).stem().string()).substr(0, 50);
  }

  int result = 0;
  GDALAllRegister();
  // no .aux.xml next to the tiles: every file in the working folder goes into the IMG
  CPLSetConfigOption("GDAL_PAM_ENABLED", "NO");
  try {
    CGarminEncoder encoder(sourcefiles[0], options);
    encoder.splitIntoTiles();
    encoder.createImage(output);
  } catch (const CException& e) {
    std::cerr << e.what();
    result = -1;
  }

  printf("\n\n\n");
  GDALDestroyDriverManager();
  return result;
}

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

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "CApp.h"
#include "version.h"

static void printHelp(FILE* out) {
  fprintf(out, "Usage: " APP_STR
               " [options] source target\n"
               "\n"
               "Convert a map file with RGBA color coding to a color palette coding.\n"
               "\n"
               "Options:\n"
               "  -h, --help              Displays help on commandline options.\n"
               "  -v, --version           Displays version information.\n"
               "  -n, --ncolors <number>  Number of colors. (default: 255)\n"
               "  -p, --pct <filename>    Input palette file for color table (*.vrt)\n"
               "  -s, --sct <filename>    Save color table to palette file (*.vrt)\n"
               "\n"
               "Arguments:\n"
               "  source                  Source file.\n"
               "  target                  Target file.\n");
}

/** @brief A command line that cannot be parsed: print @p msg, exit with 1. */
[[noreturn]] static void parseError(const std::string& msg) {
  fprintf(stderr, "%s\n", msg.c_str());
  exit(1);
}

/** @brief Print @p msg framed by empty lines and the help, then exit with -1. */
[[noreturn]] static void fail(const std::string& msg) {
  if (!msg.empty()) {
    fprintf(stderr, "\n%s\n\n", msg.c_str());
  }
  printHelp(stdout);
  exit(-1);
}

int main(int argc, char** argv) {
  std::string ncolorsStr = "255";
  std::string pctFilename;
  std::string sctFilename;
  std::vector<std::string> positional;
  bool endOfOptions = false;

  for (int i = 1; i < argc; i++) {
    const std::string arg = argv[i];
    if (endOfOptions) {
      positional.push_back(arg);
      continue;
    }

    // value of an option: "-n 16", "-n16", "-n=16", "--ncolors 16", "--ncolors=16"
    auto option = [&](const char* shortName, const char* longName, std::string& value) {
      const std::string s = shortName;
      const std::string l = longName;
      std::string inlineValue;
      if (arg == s || arg == l) {
        if (i + 1 >= argc) {
          parseError("Missing value after '" + arg + "'.");
        }
        value = argv[++i];
        return true;
      }
      if (arg.rfind(l + "=", 0) == 0) {
        value = arg.substr(l.size() + 1);
        return true;
      }
      if (arg.size() > s.size() && arg.rfind(s, 0) == 0 && arg[1] != '-') {
        value = arg.substr(arg[s.size()] == '=' ? s.size() + 1 : s.size());
        return true;
      }
      return false;
    };

    if (arg == "--") {
      endOfOptions = true;
    } else if (arg == "-h" || arg == "--help") {
      printHelp(stdout);
      return 0;
    } else if (arg == "-v" || arg == "--version") {
      const std::string suffix = VER_SUFFIX;
      printf("%s %s%s\n", APP_STR, VER_STR, suffix.empty() ? "" : ("." + suffix).c_str());
      return 0;
    } else if (option("-n", "--ncolors", ncolorsStr) || option("-p", "--pct", pctFilename) ||
               option("-s", "--sct", sctFilename)) {
      continue;
    } else if (arg.size() > 1 && arg[0] == '-') {
      parseError("Unknown option '" + arg + "'.");
    } else {
      positional.push_back(arg);
    }
  }

  if (positional.size() == 1 && sctFilename.empty()) {
    fail("There must be a source and destination file.");
  }

  if (positional.empty()) {
    fail("");
  }

  const std::string& srcFilename = positional[0];
  const std::string tarFilename = positional.size() > 1 ? positional[1] : "";

  // digits only, as std::stoi would also take a sign, spaces and trailing text
  const bool isNumber =
      !ncolorsStr.empty() && ncolorsStr.size() <= 3 && ncolorsStr.find_first_not_of("0123456789") == std::string::npos;
  const int32_t ncolors = isNumber ? std::stoi(ncolorsStr) : 0;
  if (ncolors < 1 || ncolors > 255) {
    fail("--ncolors must be an integer value from 1 to 255");
  }

  CApp theApp(ncolors, pctFilename, sctFilename, srcFilename, tarFilename);
  return theApp.exec();
}

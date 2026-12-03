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

#include "sections/CLbl29.h"

#include <fstream>
#include <iterator>

#include "CException.h"

CLbl29::CLbl29() {}

std::tuple<uint32_t, uint32_t> CLbl29::add(const std::string& path) {
  uint32_t offset = static_cast<uint32_t>(data_.size());

  std::ifstream tile(path, std::ios::binary);
  if (!tile) {
    throw CException("Failed to create: " + path);
  }
  const bytes_t jpeg{std::istreambuf_iterator<char>(tile), std::istreambuf_iterator<char>()};
  append(data_, jpeg);

  return {offset, static_cast<uint32_t>(jpeg.size())};
}

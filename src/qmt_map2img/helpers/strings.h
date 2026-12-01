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

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>

/** @brief Parse a decimal unsigned 32 bit number; the whole string must be digits. */
inline uint32_t toUInt(const std::string& str, bool* ok = nullptr) {
  bool valid = !str.empty() && str.size() <= 10 && str.find_first_not_of("0123456789") == std::string::npos;
  uint64_t value = valid ? std::stoull(str) : 0;
  valid = valid && value <= 0xFFFFFFFF;
  if (ok) {
    *ok = valid;
  }
  return valid ? uint32_t(value) : 0;
}

/** @brief ASCII upper case. */
inline std::string toUpper(std::string str) {
  std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) { return std::toupper(c); });
  return str;
}

/** @brief Decimal number, left padded with '0' to at least width digits. */
inline std::string zeroPadded(uint64_t value, size_t width) {
  std::string s = std::to_string(value);
  return s.size() < width ? std::string(width - s.size(), '0') + s : s;
}

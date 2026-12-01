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

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

/** Byte buffer for binary records; all put functions append little-endian. */
using bytes_t = std::vector<uint8_t>;

inline void put8(bytes_t& b, uint8_t v) { b.push_back(v); }

inline void put16(bytes_t& b, uint16_t v) {
  b.push_back(v & 0xFF);
  b.push_back(v >> 8);
}

inline void put32(bytes_t& b, uint32_t v) {
  for (int i = 0; i < 4; i++) {
    b.push_back((v >> (8 * i)) & 0xFF);
  }
}

inline void append(bytes_t& b, const void* data, size_t size) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  b.insert(b.end(), p, p + size);
}

inline void append(bytes_t& b, const bytes_t& data) { b.insert(b.end(), data.begin(), data.end()); }

inline void append(bytes_t& b, const std::string& str) { append(b, str.data(), str.size()); }

inline void write(std::ostream& out, const bytes_t& b) { out.write(reinterpret_cast<const char*>(b.data()), b.size()); }

inline uint64_t pos(std::ostream& out) { return uint64_t(out.tellp()); }

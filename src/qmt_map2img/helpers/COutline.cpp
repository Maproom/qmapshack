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

#include "helpers/COutline.h"

#include <stdexcept>
#include <string>

namespace {
/** Appends bits least significant first, from bit 0 of the first byte on. */
class BitStream {
 public:
  void put(uint64_t value, int n) {
    for (int i = 0; i < n; i++) {
      if (bits % 8 == 0) {
        data.push_back(0);
      }
      if ((value >> i) & 1) {
        data.back() |= uint8_t(1u << (bits % 8));
      }
      bits++;
    }
  }

  /** L = floor(B / 8) + 1 bytes, unwritten bits 0. */
  bytes_t finish() const {
    bytes_t out = data;
    out.resize(bits / 8 + 1, 0);
    return out;
  }

 private:
  bytes_t data;
  uint64_t bits = 0;
};

/** Coding of one axis: base nibble, sign flags and field width. */
struct Axis {
  uint32_t base = 0;
  bool sameSign = true;
  bool negative = false;
  int width = 0;
};

uint64_t magnitude(int32_t v) { return v < 0 ? uint64_t(-int64_t(v)) : uint64_t(v); }

Axis analyse(const std::vector<int32_t>& values) {
  Axis axis;
  bool hasNeg = false;
  bool hasPos = false;
  uint64_t maxMag = 0;
  for (int32_t v : values) {
    hasNeg |= v < 0;
    hasPos |= v > 0;
    if (magnitude(v) > maxMag) {
      maxMag = magnitude(v);
    }
  }
  axis.sameSign = !(hasNeg && hasPos);
  axis.negative = hasNeg;

  int b = 0;
  while (b < 64 && (maxMag >> b) != 0) {
    b++;
  }

  uint32_t base = b > 2 ? b - 2 : 0;
  if (base > 10) {
    base += (base - 9) & 1;  // round up to odd
    base = 9 + (base - 9) / 2;
  }
  if (base > 0xF) {
    throw std::runtime_error("Outline: base " + std::to_string(base) + " does not fit a nibble");
  }
  axis.base = base;
  axis.width = base < 10 ? int(base) + 2 : int(2 * base) - 7;
  if (!axis.sameSign) {
    axis.width++;
  }
  if (axis.width > 32) {
    throw std::runtime_error("Outline: field needs " + std::to_string(axis.width) + " bits");
  }
  return axis;
}

void putValue(BitStream& bs, const Axis& axis, int32_t v) {
  const int n = axis.width;
  uint64_t mag = magnitude(v);
  if (axis.sameSign) {
    bs.put(mag, n);
    return;
  }
  const uint64_t top = uint64_t(1) << (n - 1);
  const uint64_t m = top - 1;
  while (mag > m) {
    bs.put(top, n);
    mag -= m;
  }
  bs.put(v >= 0 ? mag : ((top - mag) | top), n);
}
}  // namespace

bytes_t encodeOutline(const std::vector<std::pair<int32_t, int32_t>>& steps, bool extendedType) {
  std::vector<int32_t> dx;
  std::vector<int32_t> dy;
  for (const auto& s : steps) {
    dx.push_back(s.first);
    dy.push_back(s.second);
  }
  const Axis x = analyse(dx);
  const Axis y = analyse(dy);

  BitStream bs;
  bs.put(x.base, 4);
  bs.put(y.base, 4);
  bs.put(x.sameSign, 1);
  if (x.sameSign) {
    bs.put(x.negative, 1);
  }
  bs.put(y.sameSign, 1);
  if (y.sameSign) {
    bs.put(y.negative, 1);
  }
  if (extendedType) {
    bs.put(0, 1);
  }
  for (const auto& s : steps) {
    putValue(bs, x, s.first);
    putValue(bs, y, s.second);
  }
  return bs.finish();
}

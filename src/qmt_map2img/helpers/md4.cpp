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

#include "helpers/md4.h"

#include <cstring>
#include <vector>

static inline uint32_t rotl(uint32_t x, int s) { return (x << s) | (x >> (32 - s)); }
static inline uint32_t F(uint32_t x, uint32_t y, uint32_t z) { return (x & y) | (~x & z); }
static inline uint32_t G(uint32_t x, uint32_t y, uint32_t z) { return (x & y) | (x & z) | (y & z); }
static inline uint32_t H(uint32_t x, uint32_t y, uint32_t z) { return x ^ y ^ z; }

std::array<uint8_t, 16> md4(const void* data, size_t size) {
  // message, a 1 bit, zeros up to 56 mod 64, the bit length as 64 bit little-endian
  std::vector<uint8_t> msg(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
  msg.push_back(0x80);
  while (msg.size() % 64 != 56) {
    msg.push_back(0);
  }
  const uint64_t bits = uint64_t(size) * 8;
  for (int i = 0; i < 8; i++) {
    msg.push_back((bits >> (8 * i)) & 0xFF);
  }

  uint32_t a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476;

  for (size_t off = 0; off < msg.size(); off += 64) {
    uint32_t X[16];
    for (int i = 0; i < 16; i++) {
      const uint8_t* p = &msg[off + 4 * i];
      X[i] = uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    }
    const uint32_t aa = a, bb = b, cc = c, dd = d;

    for (int i : {0, 4, 8, 12}) {
      a = rotl(a + F(b, c, d) + X[i + 0], 3);
      d = rotl(d + F(a, b, c) + X[i + 1], 7);
      c = rotl(c + F(d, a, b) + X[i + 2], 11);
      b = rotl(b + F(c, d, a) + X[i + 3], 19);
    }
    for (int i : {0, 1, 2, 3}) {
      a = rotl(a + G(b, c, d) + X[i + 0] + 0x5a827999, 3);
      d = rotl(d + G(a, b, c) + X[i + 4] + 0x5a827999, 5);
      c = rotl(c + G(d, a, b) + X[i + 8] + 0x5a827999, 9);
      b = rotl(b + G(c, d, a) + X[i + 12] + 0x5a827999, 13);
    }
    for (int i : {0, 2, 1, 3}) {
      a = rotl(a + H(b, c, d) + X[i + 0] + 0x6ed9eba1, 3);
      d = rotl(d + H(a, b, c) + X[i + 8] + 0x6ed9eba1, 9);
      c = rotl(c + H(d, a, b) + X[i + 4] + 0x6ed9eba1, 11);
      b = rotl(b + H(c, d, a) + X[i + 12] + 0x6ed9eba1, 15);
    }

    a += aa;
    b += bb;
    c += cc;
    d += dd;
  }

  std::array<uint8_t, 16> digest;
  const uint32_t words[4] = {a, b, c, d};
  for (int w = 0; w < 4; w++) {
    for (int i = 0; i < 4; i++) {
      digest[4 * w + i] = (words[w] >> (8 * i)) & 0xFF;
    }
  }
  return digest;
}

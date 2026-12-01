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

#include "helpers/CTreKey.h"

namespace {
const uint8_t P[16] = {0x0, 0x1, 0xF, 0x5, 0xD, 0x4, 0x7, 0x6, 0xB, 0x9, 0xE, 0x8, 0x2, 0xA, 0xC, 0x3};
const uint8_t Q[16] = {0x6, 0x7, 0x5, 0xB, 0x3, 0xA, 0xD, 0xC, 0x1, 0xF, 0x4, 0xE, 0x8, 0x0, 0x2, 0x9};

/** Packs eight 4-bit values plus q, the first value into the top nibble. */
uint32_t word(const uint32_t v[8], uint32_t q) {
  uint32_t w = 0;
  for (int i = 0; i < 8; i++) {
    w = (w << 4) | ((v[i] + q) & 0xF);
  }
  return w;
}
}  // namespace

void treKey(uint32_t mapId, uint16_t headerLength, uint8_t key[16]) {
  uint32_t d[8];
  for (int i = 0; i < 8; i++) {
    d[i] = (mapId >> (4 * (7 - i))) & 0xF;
  }
  const uint32_t h = headerLength;

  uint32_t c[8];
  for (int i = 0; i < 8; i++) {
    c[i ^ 1] = P[d[i]];
  }

  const uint32_t k1[8] = {c[0],        c[1] + (h >> 8), c[2] + (h >> 4), c[3] + h,
                          c[4] + d[0], c[5] + d[1],     c[6] + d[2],     c[7] + d[3]};
  const uint32_t k0[8] = {c[0] + d[4], c[1] + d[5], c[2] + d[6], c[3] + d[7], c[4], c[5], c[6], c[7] + 1};
  const uint32_t q = Q[(d[1] + d[3] + d[5] + d[7]) & 0xF];

  const uint32_t words[4] = {word(k0, q), word(k1, q), word(c, q), word(c, q)};
  for (int w = 0; w < 4; w++) {
    for (int b = 0; b < 4; b++) {
      key[4 * w + b] = (words[w] >> (8 * b)) & 0xFF;
    }
  }
}

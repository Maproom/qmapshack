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

#include "sections/CTre7.h"

#include <cassert>

CTre7::CTre7() {}

void CTre7::addRecord(uint32_t offsetPolygon2) {
  assert(sizeRecord_ == 4 && "Record size does not match");
  put32(data_, offsetPolygon2);
}

void CTre7::addRecordWithKinds(uint32_t offsetPolygon2, uint8_t kinds) {
  assert(sizeRecord_ == 5 && "Record size does not match");
  put32(data_, offsetPolygon2);
  put8(data_, kinds);
}

void CTre7::addRecord(uint32_t offsetPolygon2, uint32_t offsetPolyline2) {
  assert(sizeRecord_ == 8 && "Record size does not match");
  put32(data_, offsetPolygon2);
  put32(data_, offsetPolyline2);
}

void CTre7::addRecord(uint32_t offsetPolygon2, uint32_t offsetPolyline2, uint32_t offsetPoint2) {
  assert(sizeRecord_ == 12 && "Record size does not match");
  put32(data_, offsetPolygon2);
  put32(data_, offsetPolyline2);
  put32(data_, offsetPoint2);
}

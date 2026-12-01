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

#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "helpers/bytes.h"

/** @brief Outline bitstream of a raster record, base nibbles included (the L bytes of the record).
    @param steps         dx, dy from each corner to the next, in shifted map units (3 steps for 4 corners)
    @param extendedType  true for extended types: adds the "no extra bits" bit */
bytes_t encodeOutline(const std::vector<std::pair<int32_t, int32_t>>& steps, bool extendedType);

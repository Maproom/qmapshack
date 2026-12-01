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

#include <point.h>

#include <vector>

#include "items/IItem.h"

class CPolyline : public IItem {
 public:
  CPolyline(uint32_t type);
  virtual ~CPolyline() = default;

  std::vector<CPointF>& points() { return points_; }
  const std::vector<CPointF>& points() const { return points_; }

 protected:
  std::vector<CPointF> points_;
};

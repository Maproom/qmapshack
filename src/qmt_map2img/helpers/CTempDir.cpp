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

#include "helpers/CTempDir.h"

#include <random>

CTempDir::CTempDir(const std::string& prefix) {
  static const char chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  std::mt19937 gen(std::random_device{}());
  std::uniform_int_distribution<size_t> pick(0, sizeof(chars) - 2);
  for (int attempt = 0; attempt < 100; attempt++) {
    std::string name = prefix;
    for (int i = 0; i < 6; i++) {
      name += chars[pick(gen)];
    }
    // false without error: the name is taken
    std::error_code ec;
    if (std::filesystem::create_directory(name, ec)) {
      path_ = name;
      return;
    }
    if (ec) {
      return;
    }
  }
}

CTempDir::~CTempDir() {
  if (autoRemove_ && isValid()) {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }
}

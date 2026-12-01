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

#include <filesystem>
#include <string>

/** A new, uniquely named folder, removed with its content on destruction unless kept. */
class CTempDir {
 public:
  /** @param prefix path and name start; six random characters complete the name */
  CTempDir(const std::string& prefix);
  ~CTempDir();
  CTempDir(const CTempDir&) = delete;
  CTempDir& operator=(const CTempDir&) = delete;

  bool isValid() const { return !path_.empty(); }
  const std::filesystem::path& path() const { return path_; }
  void setAutoRemove(bool autoRemove) { autoRemove_ = autoRemove; }

 private:
  std::filesystem::path path_;
  bool autoRemove_ = true;
};

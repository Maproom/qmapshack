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

#include "helpers/CLimitShared.h"

#include "helpers/CSettings.h"
#include "units/IUnit.h"

CLimitShared::CLimitShared(const QString& cfgPath) : cfgPath(cfgPath) {}

CLimitShared::limit_t CLimitShared::get(const QString& source) const {
  QMutexLocker lock(&mutex);
  auto it = cache.find(source);
  if (it == cache.end()) {
    SETTINGS;
    cfg.beginGroup(cfgPath);
    const limit_t limit{cfg.value(source + "/min", NOFLOAT).toReal(), cfg.value(source + "/max", NOFLOAT).toReal()};
    cfg.endGroup();
    it = cache.insert(source, limit);
  }
  return *it;
}

void CLimitShared::set(const QString& source, const limit_t& limit) {
  {
    QMutexLocker lock(&mutex);
    cache.insert(source, limit);
  }
  SETTINGS;
  cfg.beginGroup(cfgPath);
  cfg.setValue(source + "/min", limit.min);
  cfg.setValue(source + "/max", limit.max);
  cfg.endGroup();
  emit sigChanged(source);
}

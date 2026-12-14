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

qreal CLimitShared::getMin(const QString& source) const {
  QMutexLocker lock(&mutex);
  return lookup(source).min;
}

qreal CLimitShared::getMax(const QString& source) const {
  QMutexLocker lock(&mutex);
  return lookup(source).max;
}

void CLimitShared::setMin(const QString& source, qreal val) {
  {
    QMutexLocker lock(&mutex);
    lookup(source).min = val;
  }
  write(source + "/min", val);
  emit sigChanged(source);
}

void CLimitShared::setMax(const QString& source, qreal val) {
  {
    QMutexLocker lock(&mutex);
    lookup(source).max = val;
  }
  write(source + "/max", val);
  emit sigChanged(source);
}

CLimitShared::range_t& CLimitShared::lookup(const QString& source) const {
  auto it = cache.find(source);
  if (it == cache.end()) {
    SETTINGS;
    cfg.beginGroup(cfgPath);
    const range_t range{cfg.value(source + "/min", NOFLOAT).toReal(), cfg.value(source + "/max", NOFLOAT).toReal()};
    cfg.endGroup();
    it = cache.insert(source, range);
  }
  return *it;
}

void CLimitShared::write(const QString& key, qreal val) const {
  SETTINGS;
  cfg.beginGroup(cfgPath);
  cfg.setValue(key, val);
  cfg.endGroup();
}

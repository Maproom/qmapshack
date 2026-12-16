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

#include "helpers/CLimitSet.h"

#include <QDataStream>

static constexpr quint8 kVersionLimit = 1;

static void writeRecord(QDataStream& stream, CLimit::mode_e mode, const QString& source, qreal min, qreal max) {
  stream << kVersionLimit << quint8(mode) << source << min << max;
}

CLimitSet::CLimitSet(ILimitStore& shared, fGetLimit getMin, fGetLimit getMax, fGetLimit getMinAuto,
                     fGetLimit getMaxAuto, fGetUnit getUnit, fMarkChanged markChanged, CLimit::mode_e modeDefault)
    : shared(shared),
      funcGetMin(getMin),
      funcGetMax(getMax),
      funcGetMinAuto(getMinAuto),
      funcGetMaxAuto(getMaxAuto),
      funcGetUnit(getUnit),
      funcMarkChanged(markChanged),
      modeDefault(modeDefault) {}

CLimit& CLimitSet::get(const QString& source) {
  // creates the limit only if there is none yet
  return limits
      .try_emplace(source, shared, funcGetMin, funcGetMax, funcGetMinAuto, funcGetMaxAuto, funcGetUnit, funcMarkChanged,
                   source, modeDefault)
      .first->second;
}

void CLimitSet::reset() {
  for (auto& [source, limit] : limits) {
    limit.setDefault();
  }
}

void CLimitSet::write(QDataStream& stream) const {
  QList<const CLimit*> stored;
  for (const auto& [source, limit] : limits) {
    if (!limit.isDefault()) {
      stored << &limit;
    }
  }

  stream << quint32(stored.size());
  for (const CLimit* limit : std::as_const(stored)) {
    writeRecord(stream, limit->mode, limit->source, limit->minUser, limit->maxUser);
  }
}

void CLimitSet::read(QDataStream& stream) {
  reset();

  quint32 size = 0;
  stream >> size;
  for (quint32 i = 0; i < size && stream.status() == QDataStream::Ok; i++) {
    readSingle(stream);
  }
}

void CLimitSet::writeSingle(QDataStream& stream, const QString& source) const {
  const auto it = limits.find(source);
  // older versions have automatic limits as default
  const bool hasLimit = it != limits.end() && !it->second.isDefault();
  const CLimit::mode_e mode = hasLimit ? it->second.mode : CLimit::eModeAuto;
  const qreal min = hasLimit ? it->second.minUser : NOFLOAT;
  const qreal max = hasLimit ? it->second.maxUser : NOFLOAT;
  writeRecord(stream, mode, source, min == NOFLOAT ? funcGetMin(source) : min,
              max == NOFLOAT ? funcGetMax(source) : max);
}

QString CLimitSet::readSingle(QDataStream& stream) {
  quint8 version = 0;
  quint8 mode = CLimit::eModeAuto;
  QString source;
  qreal min = NOFLOAT;
  qreal max = NOFLOAT;
  stream >> version >> mode >> source >> min >> max;

  if (stream.status() == QDataStream::Ok && !source.isEmpty()) {
    get(source).takeStored(CLimit::mode_e(mode), min, max);
  }
  return source;
}

void CLimitSet::dropUnusedRanges() {
  for (auto& [source, limit] : limits) {
    if (limit.mode != CLimit::eModeUser) {
      limit.minUser = NOFLOAT;
      limit.maxUser = NOFLOAT;
    }
  }
}

void CLimitSet::merge(const QString& from, const QString& into) {
  const auto it = limits.find(from);
  if (it == limits.end()) {
    return;
  }
  CLimit& limit = it->second;
  if (limit.mode == CLimit::eModeUser) {
    get(into).takeStored(limit.mode, limit.minUser, limit.maxUser);
  }
  limit.setDefault();
}

void CLimitSet::dropAutoMode() {
  for (auto& [source, limit] : limits) {
    if (limit.mode == CLimit::eModeAuto) {
      limit.mode = modeDefault;
    }
  }
}

/**********************************************************************************************
    Copyright (C) 2014-2016 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "helpers/CLimit.h"

#include "helpers/CLimitShared.h"

CLimit::CLimit(CLimitShared& shared, fGetLimit getMin, fGetLimit getMax, fGetLimit getMinAuto, fGetLimit getMaxAuto,
               fGetUnit getUnit, fMarkChanged markChanged, const QString& source)
    : shared(shared),
      funcGetMin(getMin),
      funcGetMax(getMax),
      funcGetMinAuto(getMinAuto),
      funcGetMaxAuto(getMaxAuto),
      funcGetUnit(getUnit),
      funcMarkChanged(markChanged),
      source(source) {
  connect(&shared, &CLimitShared::sigChanged, this, [this](const QString& src) {
    if (mode == eModeSys && src == this->source) {
      emit sigChanged();
    }
  });
}

void CLimit::setMode(mode_e m) {
  bool markAsChanged = mode != m;

  mode = m;

  if (mode == eModeUser) {
    // user limits never set start with the range of the data
    minUser = minUser == NOFLOAT ? funcGetMin(source) : minUser;
    maxUser = maxUser == NOFLOAT ? funcGetMax(source) : maxUser;
  }

  if (markAsChanged) {
    funcMarkChanged();
  }

  emit sigChanged();
}

bool CLimit::isDefault() const { return mode == eModeAuto && minUser == NOFLOAT && maxUser == NOFLOAT; }

void CLimit::setDefault() {
  mode = eModeAuto;
  minUser = NOFLOAT;
  maxUser = NOFLOAT;
}

void CLimit::takeStored(mode_e storedMode, qreal storedMin, qreal storedMax) {
  if (!isDefault() && (mode == eModeUser || storedMode != eModeUser)) {
    return;
  }

  // old tracks have the limits of the type double for a value without a range
  auto valid = [](qreal val) { return qAbs(val) < NOFLOAT ? val : NOFLOAT; };
  mode = storedMode;
  minUser = valid(storedMin);
  maxUser = valid(storedMax);
}

qreal CLimit::getMin() const {
  qreal val = NOFLOAT;

  switch (mode) {
    case eModeUser:
      val = minUser;
      break;

    case eModeAuto:
      val = funcGetMinAuto(source);
      break;

    case eModeSys:
      val = shared.getMin(source);
      // nothing stored yet: every track shows its own range
      if (val == NOFLOAT) {
        val = funcGetMin(source);
      }
      break;
  }

  return val;
}

qreal CLimit::getMax() const {
  qreal val = NOFLOAT;

  switch (mode) {
    case eModeUser:
      val = maxUser;
      break;

    case eModeAuto:
      val = funcGetMaxAuto(source);
      break;

    case eModeSys:
      val = shared.getMax(source);
      if (val == NOFLOAT) {
        val = funcGetMax(source);
      }
      break;
  }

  return val;
}

void CLimit::setMin(const qreal& val) {
  switch (mode) {
    case eModeUser: {
      bool markAsChanged = (minUser != NOFLOAT) && (minUser != val);
      minUser = val;
      if (markAsChanged) {
        funcMarkChanged();
      }
      break;
    }

    case eModeSys:
      // the store signals every limit of this value, this one included
      shared.setMin(source, val);
      return;
  }

  emit sigChanged();
}

void CLimit::setMax(const qreal& val) {
  switch (mode) {
    case eModeUser: {
      bool markAsChanged = (maxUser != NOFLOAT) && (maxUser != val);
      maxUser = val;
      if (markAsChanged) {
        funcMarkChanged();
      }
      break;
    }

    case eModeSys:
      // the store signals every limit of this value, this one included
      shared.setMax(source, val);
      return;
  }

  emit sigChanged();
}

QString CLimit::getUnit() const { return funcGetUnit(source); }

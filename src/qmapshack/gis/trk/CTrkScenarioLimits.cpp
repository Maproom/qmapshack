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

#include "gis/trk/CTrkScenarioLimits.h"

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CTrkScenario.h"
#include "units/IUnit.h"

// the scenario has base units, as it is used with any unit setting; the one of the slope is degrees

static bool isSlopeInPercent(const QString& source) {
  return source == CKnownExtension::internalSlope && IUnit::getSlopeMode() == IUnit::eSlopePercent;
}

static qreal toShown(const QString& source, qreal val) {
  if (val == NOFLOAT) {
    return NOFLOAT;
  }
  return isSlopeInPercent(source) ? IUnit::slopeConvert(IUnit::eSlopeDegrees, val)
                                  : val * CKnownExtension::get(source).factor;
}

static qreal toBase(const QString& source, qreal val) {
  if (val == NOFLOAT) {
    return NOFLOAT;
  }
  return isSlopeInPercent(source) ? IUnit::slopeConvert(IUnit::eSlopePercent, val)
                                  : val / CKnownExtension::get(source).factor;
}

CTrkScenarioLimits::limit_t CTrkScenarioLimits::get(const QString& source) const {
  const limit_t& limit = trk.getScenario().limit(source);
  return {toShown(source, limit.min), toShown(source, limit.max)};
}

void CTrkScenarioLimits::set(const QString& source, const limit_t& limit) {
  trk.setScenarioLimit(source, {toBase(source, limit.min), toBase(source, limit.max)});
  emit sigChanged(source);
}

/**********************************************************************************************
    Copyright (C) 2014-2015 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "gis/trk/CPropertyTrk.h"

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "units/IUnit.h"

CPropertyTrk::CPropertyTrk(CGisItemTrk& trk) : trk(trk) { setupData(); }

void CPropertyTrk::setupData() {
  properties.clear();

  properties << property_t{};

  const QStringList& keys = trk.getExistingDataSources();
  for (const QString& key : keys) {
    const CKnownExtension& ext = CKnownExtension::get(key);
    QString nameShortText = (ext.known ? ext.nameShortText : key);

    property_t property{key, nameShortText, ext.unit, ext.factor, ext.valueFunc};

    if ((key == CKnownExtension::internalProgress) || (key == CKnownExtension::internalSpeedDist) ||
        (key == CKnownExtension::internalAscentRate) || (key == CKnownExtension::internalDescentRate) ||
        (key == CKnownExtension::internalSectionAscentRate) || (key == CKnownExtension::internalSectionDescentRate)) {
      property.min = 0;
    }

    if (key == CKnownExtension::internalSlope) {
      qreal val;
      QString unit;
      IUnit::self().slope2unit(0, val, unit);
      property.unit = unit;
      property.getY = [](const CTrackData::trkpt_t& p) {
        qreal val;
        QString unit;
        IUnit::self().slope2unit(p.slope1, val, unit);
        return val;
      };
    }

    properties << property;
  }
}

const CPropertyTrk::property_t& CPropertyTrk::propBySource(const QString& source) const {
  for (const property_t& prop : properties) {
    if (prop.key == source) {
      return prop;
    }
  }

  return properties[0];
}

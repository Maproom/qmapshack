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

#ifndef CTRKSCENARIOLIMITS_H
#define CTRKSCENARIOLIMITS_H

#include "helpers/ILimitStore.h"

class CGisItemTrk;

/**
   @brief The graph limits in the scenario of a track, in the units of the user
 */
class CTrkScenarioLimits : public ILimitStore {
  Q_OBJECT
 public:
  explicit CTrkScenarioLimits(CGisItemTrk& trk) : trk(trk) {}
  virtual ~CTrkScenarioLimits() = default;

  limit_t get(const QString& source) const override;
  // the details of the track have to be open: a change stays there until the user saves the scenario
  void set(const QString& source, const limit_t& limit) override;

 private:
  CGisItemTrk& trk;
};

#endif  // CTRKSCENARIOLIMITS_H

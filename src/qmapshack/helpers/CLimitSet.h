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

#ifndef CLIMITSET_H
#define CLIMITSET_H

#include <map>

#include "helpers/CLimit.h"

class QDataStream;

/**
   @brief The limits of a track by the key of the value they belong to, and how they are stored.
 */
class CLimitSet {
 public:
  /** @param shared, modeDefault  see CLimit; shared must outlive the set */
  CLimitSet(ILimitStore& shared, fGetLimit getMin, fGetLimit getMax, fGetLimit getMinAuto, fGetLimit getMaxAuto,
            fGetUnit getUnit, fMarkChanged markChanged, CLimit::mode_e modeDefault = CLimit::eModeAuto);

  /**
     @brief Get the limits of a value. They are created on the first call.

     @param source  the key of the value
     @return The set owns the object. It stays valid as long as the set and must not be deleted.
   */
  CLimit& get(const QString& source);

  /** @brief Set all limits to their default, without a signal or a changed mark. */
  void reset();

  /** @brief Write all limits that are not the default. */
  void write(QDataStream& stream) const;
  /** @brief Replace all limits by the ones written by write(). */
  void read(QDataStream& stream);

  /**
     @brief Write the limits of one value for versions that know no set of limits.

     They need the key and a range, even if the value has no limits of its own. For the color gradient the key is read
     by all versions, it is the only place the current colorize source is stored.
   */
  void writeSingle(QDataStream& stream, const QString& source) const;
  /**
     @brief Read the limits of one value.

     @return The key of the value. It can be empty, there are no limits then.
   */
  QString readSingle(QDataStream& stream);
  /**
     @brief Forget the ranges not in use, without a signal or a changed mark.

     Old versions stored the range of the data with every value. It can be outdated. To be called after the last
     readSingle().
   */
  void dropUnusedRanges();
  /**
     @brief The value @p from has no limits of its own any more, without a signal or a changed mark.

     User limits of @p from go to @p into unless that has its own; all others are forgotten.
   */
  void merge(const QString& from, const QString& into);
  /** @brief Automatic limits take the default mode, without a signal or a changed mark. */
  void dropAutoMode();

 private:
  ILimitStore& shared;
  const fGetLimit funcGetMin;
  const fGetLimit funcGetMax;
  const fGetLimit funcGetMinAuto;
  const fGetLimit funcGetMaxAuto;
  const fGetUnit funcGetUnit;
  const fMarkChanged funcMarkChanged;
  const CLimit::mode_e modeDefault;

  std::map<QString, CLimit> limits;
};

#endif  // CLIMITSET_H

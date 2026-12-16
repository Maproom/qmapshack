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

#ifndef ILIMITSTORE_H
#define ILIMITSTORE_H

#include <QObject>
#include <QString>

#include "units/IUnit.h"

/**
   @brief Limits several tracks share, by the key of the value, see CLimit::eModeSys
 */
class ILimitStore : public QObject {
  Q_OBJECT
 public:
  struct limit_t {
    qreal min = NOFLOAT; /**< NOFLOAT if not set */
    qreal max = NOFLOAT; /**< NOFLOAT if not set */

    bool operator==(const limit_t&) const = default;
  };

  ILimitStore() = default;
  virtual ~ILimitStore() = default;

  virtual limit_t get(const QString& source) const = 0;
  virtual void set(const QString& source, const limit_t& limit) = 0;

 signals:
  void sigChanged(const QString& source);
};

#endif  // ILIMITSTORE_H

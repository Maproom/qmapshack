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

#ifndef CLIMITSHARED_H
#define CLIMITSHARED_H

#include <QHash>
#include <QMutex>
#include <QString>

#include "helpers/ILimitStore.h"

/**
   @brief The limits all tracks share, by the key of the value, stored in one settings group.

   Thread safe: the GIS draw thread reads the limits of the color gradient.
 */
class CLimitShared : public ILimitStore {
  Q_OBJECT
 public:
  explicit CLimitShared(const QString& cfgPath);

  virtual ~CLimitShared() = default;

  limit_t get(const QString& source) const override;
  void set(const QString& source, const limit_t& limit) override;

 private:
  const QString cfgPath;
  mutable QMutex mutex;
  mutable QHash<QString, limit_t> cache;
};

#endif  // CLIMITSHARED_H

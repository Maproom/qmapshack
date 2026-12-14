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
#include <QObject>
#include <QString>

/**
   @brief The limits all tracks share, by the key of the value, stored in one settings group.

   Thread safe: the GIS draw thread reads the limits of the color gradient.
 */
class CLimitShared : public QObject {
  Q_OBJECT
 public:
  explicit CLimitShared(const QString& cfgPath);

  /** @return the stored minimum of the value, NOFLOAT if none is stored */
  qreal getMin(const QString& source) const;
  /** @return the stored maximum of the value, NOFLOAT if none is stored */
  qreal getMax(const QString& source) const;

  void setMin(const QString& source, qreal val);
  void setMax(const QString& source, qreal val);

 signals:
  void sigChanged(const QString& source);

 private:
  struct range_t {
    qreal min; /**< NOFLOAT if not stored */
    qreal max; /**< NOFLOAT if not stored */
  };

  /** @return the range of the value, read from the settings on the first call; mutex locked by the caller */
  range_t& lookup(const QString& source) const;
  void write(const QString& key, qreal val) const;

  const QString cfgPath;
  mutable QMutex mutex;
  mutable QHash<QString, range_t> cache;
};

#endif  // CLIMITSHARED_H

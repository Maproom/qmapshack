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

#ifndef CLIMIT_H
#define CLIMIT_H

#include <QObject>
#include <QString>
#include <QVariant>
#include <functional>

#include "units/IUnit.h"

using fGetLimit = std::function<qreal(const QString&)>;
using fGetUnit = std::function<QString(const QString&)>;
using fMarkChanged = std::function<void(void)>;

class ILimitStore;

class CLimit : public QObject {
  Q_OBJECT
 public:
  enum mode_e { eModeSys, eModeUser, eModeAuto };

  /**
     @param shared       the limits used in eModeSys; must outlive the limit
     @param modeDefault  the mode without stored limits
   */
  CLimit(ILimitStore& shared, fGetLimit getMin, fGetLimit getMax, fGetLimit getMinAuto, fGetLimit getMaxAuto,
         fGetUnit getUnit, fMarkChanged markChanged, const QString& source, mode_e modeDefault = eModeAuto);
  ~CLimit() override = default;

  void setMode(mode_e m);

  const QString& getSource() const { return source; }

  mode_e getMode() const { return mode; }

  /** @brief True if there is nothing to store: the default mode and no user limits. */
  bool isDefault() const;
  /** @brief Back to the default, without a signal or a changed mark. */
  void setDefault();
  /**
     @brief Take over limits read from a file, without a signal or a changed mark.

     Old tracks can have a value twice: user limits win, else the first one.
   */
  void takeStored(mode_e storedMode, qreal storedMin, qreal storedMax);

  qreal getMin() const;
  qreal getMax() const;

  /** @return the limit someone has set for the current mode, NOFLOAT if there is none and the automatic one is used */
  qreal getMinSet() const;
  qreal getMaxSet() const;
  QString getUnit() const;

 public slots:
  void setMin(const qreal& val);
  void setMax(const qreal& val);

 signals:
  void sigChanged();

 private:
  friend class CLimitSet;

  const mode_e modeDefault;
  mode_e mode;
  ILimitStore& shared;
  qreal minUser = NOFLOAT;
  qreal maxUser = NOFLOAT;

  fGetLimit funcGetMin;
  fGetLimit funcGetMax;
  fGetLimit funcGetMinAuto;
  fGetLimit funcGetMaxAuto;
  fGetUnit funcGetUnit;
  fMarkChanged funcMarkChanged;

  const QString source;
};

#endif  // CLIMIT_H

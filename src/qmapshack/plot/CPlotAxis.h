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

#ifndef CPLOTAXIS_H
#define CPLOTAXIS_H

#include <QList>
#include <QString>
#include <QTimeZone>

/**
   @brief Range, tic marks and tic labels of one plot axis

   A value class without widgets or units: the caller hands over the range in the stored unit, the factor to
   the shown unit and, for a time axis, the time zone of the labels.
 */
class CPlotAxis {
 public:
  enum class Kind {
    eLinear, /**< any value */
    eTime    /**< seconds since the epoch */
  };

  struct tic_t {
    qreal val = 0; /**< position, stored unit */
    QString label; /**< shown value */
  };

  static constexpr qint32 kMaxTics = 10;

  CPlotAxis() = default;
  /**
     @brief An axis over [lower, upper]; an empty or nearly empty range is widened around its value

     @param axisKind linear or time
     @param lower    lower end, stored unit
     @param upper    upper end, stored unit
     @param factor   stored to shown unit, e.g. 0.001 for m to km; linear only
     @param tz       time zone of the labels; time only
   */
  CPlotAxis(Kind axisKind, qreal lower, qreal upper, qreal factor = 1.0, const QTimeZone& tz = QTimeZone::UTC);

  qreal min() const { return rangeMin; }
  qreal max() const { return rangeMax; }

  /**
     @return false for a default axis, a reversed range, a value that is not finite, a factor of 0 or less, an invalid
     time zone or a time outside the years 1 to 9999
   */
  bool isValid() const { return valid; }

  /** @return nominal distance of two tics, stored unit; 0 if not valid */
  qreal interval() const { return ticInterval; }

  /** @return tics inside [min, max] at whole multiples of the interval, at most kMaxTics + 1 */
  QList<tic_t> tics() const;

  /** @return any value as text in the precision of the tics */
  QString label(qreal val) const;

  /** @return a linear value as text, one digit finer than the tics; whole numbers for tics of 10 and more */
  QString fineLabel(qreal val) const;

 private:
  QString toText(qreal val, qint32 digits) const;
  void calcLinear();
  void calcTime();

  Kind kind = Kind::eLinear;
  qreal rangeMin = 0;
  qreal rangeMax = 0;
  qreal scale = 1.0;
  QTimeZone timeZone = QTimeZone::UTC;

  bool valid = false;
  qreal ticInterval = 0;
  qint32 decimals = 0; /**< linear: digits after the decimal point */
};

#endif  // CPLOTAXIS_H

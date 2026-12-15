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

#include "plot/CPlotAxis.h"

#include <QDateTime>
#include <QLocale>
#include <algorithm>
#include <cmath>

namespace {
constexpr qint64 kDay = 86400;
// Steps below one day divide a day, so tics on multiples of the step meet local midnight.
constexpr qint64 kTimeSteps[] = {1,   2,    5,    10,   15,    30,    60,    120,  300,      600,
                                 900, 1800, 3600, 7200, 10800, 21600, 43200, kDay, 2 * kDay, 7 * kDay};
constexpr qreal kEps = 1e-9;
constexpr qreal kMinRelativeRange = 1e-12;
// 0001-01-01 and 9999-12-31 23:59:59 UTC
constexpr qreal kMinTime = -62135596800;
constexpr qreal kMaxTime = 253402300799;

/** @return the local wall clock of a UTC time as seconds since the epoch */
qint64 toWall(qint64 utc, const QTimeZone& tz) { return utc + QDateTime::fromSecsSinceEpoch(utc, tz).offsetFromUtc(); }

/**
   @return the UTC times of a local wall clock in ascending order: two in the hour repeated when DST ends, none in the
   hour skipped when it starts
 */
QList<qint64> fromWall(qint64 wall, const QTimeZone& tz) {
  QList<qint64> list;
  // the UTC offsets a day before and a day after cover both sides of a DST change
  for (const qint64 near : {wall - kDay, wall + kDay}) {
    const qint64 utc = wall - (toWall(near, tz) - near);
    if (toWall(utc, tz) == wall && !list.contains(utc)) {
      list << utc;
    }
  }
  std::sort(list.begin(), list.end());
  return list;
}
}  // namespace

CPlotAxis::CPlotAxis(Kind axisKind, qreal lower, qreal upper, qreal factor, const QTimeZone& tz)
    : kind(axisKind), rangeMin(lower), rangeMax(upper), scale(factor), timeZone(tz) {
  if (!std::isfinite(lower) || !std::isfinite(upper) || !std::isfinite(factor) || factor <= 0 || lower > upper) {
    return;
  }
  if (kind == Kind::eTime && (!tz.isValid() || lower < kMinTime || upper > kMaxTime)) {
    return;
  }

  // a linear range too narrow for distinct tics in a double counts as empty
  const qreal size = qMax(qAbs(lower), qAbs(upper));
  if (lower == upper || (kind == Kind::eLinear && upper - lower <= size * kMinRelativeRange)) {
    const qreal mid = (lower + upper) / 2;
    const qreal delta = kind == Kind::eTime ? 1.0 : (mid == 0 ? 0.1 : qAbs(mid) / 10.0);
    rangeMin = mid - delta;
    rangeMax = mid + delta;
  }

  if (kind == Kind::eTime) {
    calcTime();
  } else {
    calcLinear();
  }
}

QList<CPlotAxis::tic_t> CPlotAxis::tics() const {
  QList<tic_t> list;
  if (!valid) {
    return list;
  }

  if (kind == Kind::eLinear) {
    const qint64 first = qint64(std::ceil(rangeMin / ticInterval - kEps));
    const qint64 last = qint64(std::floor(rangeMax / ticInterval + kEps));
    for (qint64 i = first; i <= last; i++) {
      // i * interval may miss an end of the range by rounding
      const qreal val = qBound(rangeMin, i * ticInterval, rangeMax);
      list << tic_t{val, label(val)};
    }
    return list;
  }

  const qint64 step = qint64(ticInterval);
  const qint64 utcMin = qint64(std::ceil(rangeMin));
  const qint64 utcMax = qint64(std::floor(rangeMax));
  qint64 wall = toWall(utcMin, timeZone);
  if (step >= kDay) {
    // day steps count from Monday 1970-01-05
    const qint64 day = qint64(std::ceil(qreal(wall - 4 * kDay) / step)) * step + 4 * kDay;
    wall = day;
  } else {
    wall = qint64(std::ceil(qreal(wall) / step)) * step;
  }

  for (;; wall += step) {
    const QList<qint64> utcs = fromWall(wall, timeZone);
    if (!utcs.isEmpty() && utcs.first() > utcMax) {
      break;
    }
    for (const qint64 utc : utcs) {
      if (utc >= utcMin && utc <= utcMax) {
        list << tic_t{qreal(utc), label(utc)};
      }
    }
  }
  // the repeated hour adds its tics out of order
  std::sort(list.begin(), list.end(), [](const tic_t& a, const tic_t& b) { return a.val < b.val; });
  return list;
}

QString CPlotAxis::label(qreal val) const {
  if (!valid || !std::isfinite(val)) {
    return QString();
  }

  if (kind == Kind::eLinear) {
    return toText(val, decimals);
  }

  const QDateTime& dt = QDateTime::fromSecsSinceEpoch(qint64(std::round(val)), timeZone);
  const bool atMidnight = dt.time() == QTime(0, 0);
  if (ticInterval >= kDay || (atMidnight && rangeMax - rangeMin > kDay)) {
    return QLocale().toString(dt.date(), QLocale::ShortFormat);
  }
  return dt.toString(ticInterval < 60 ? "hh:mm:ss" : "hh:mm");
}

QString CPlotAxis::fineLabel(qreal val) const {
  if (!valid || !std::isfinite(val) || kind != Kind::eLinear) {
    return QString();
  }
  const bool isFine = ticInterval * scale < 10 * (1 - kEps);
  return toText(val, isFine ? decimals + 1 : 0);
}

QString CPlotAxis::toText(qreal val, qint32 digits) const {
  qreal shown = val * scale;
  // a tic at 0 reached by rounding must not show as "-0.0"
  if (qAbs(shown) < ticInterval * scale * kEps) {
    shown = 0;
  }
  QLocale plain;
  plain.setNumberOptions(QLocale::OmitGroupSeparator);
  return plain.toString(shown, 'f', digits);
}

void CPlotAxis::calcLinear() {
  const qreal raw = (rangeMax - rangeMin) * scale / kMaxTics;
  const qreal magnitude = std::pow(10.0, std::floor(std::log10(raw)));
  qreal step = 10;
  for (const qreal s : {1.0, 2.0, 5.0}) {
    if (raw <= s * magnitude * (1 + kEps)) {
      step = s;
      break;
    }
  }
  const qreal shownInterval = step * magnitude;

  ticInterval = shownInterval / scale;
  decimals = qMax(0, -qint32(std::floor(std::log10(shownInterval) + kEps)));
  valid = std::isfinite(ticInterval) && ticInterval > 0;
}

void CPlotAxis::calcTime() {
  const qreal raw = qMax(rangeMax - rangeMin, 1.0) / kMaxTics;

  qint64 step = 0;
  for (const qint64 s : kTimeSteps) {
    if (raw <= s) {
      step = s;
      break;
    }
  }
  if (step == 0) {
    step = qint64(std::ceil(raw / kDay)) * kDay;
  }

  ticInterval = step;
  valid = true;
}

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

#ifndef CPLOTSETUP_H
#define CPLOTSETUP_H

#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

#include "plot/CPlotData.h"

/**
   @brief What a graph shows of a track: its values and the x axis

   Knows no track: what there is to choose from comes as a list of choice_t, see CPlotController::choices().
 */
class CPlotSetup {
 public:
  /** The key of the elevation from DEM files; it is no data source of a track */
  static constexpr QLatin1StringView kDem{"ql:dem"};

  struct value_t {
    QString key; /**< a data source of the track, see CKnownExtension, or kDem */
    CPlotData::YSide side = CPlotData::YSide::eLeft;
    qint32 colorIdx = -1; /**< below CPlotData::kColorCount, see CPlotRenderer::seriesColor(); -1: by its place */

    bool operator==(const value_t&) const = default;
  };

  /** How a graph marks the activities of the track */
  /** How a graph marks the activities; eFill without a fill is drawn as eLine. The order of the graph dialog's list */
  enum class Activities { eNone, eLine, eFill };

  /** A value a graph can show */
  struct choice_t {
    /** @return true if both have the same unit; the one of a value over time only depends on the track's length */
    bool canShareAxisWith(const choice_t& other) const {
      return (unit == other.unit) && (factor == other.factor) && (isTimeOnly == other.isTimeOnly);
    }

    QString key;
    QString name;
    QString unit;
    qreal factor = 1.0;      /**< stored to shown unit */
    bool isTimeOnly = false; /**< not over distance */
    bool isAvailable = true; /**< false: the track lacks it */
  };

  bool operator==(const CPlotSetup&) const = default;

  bool hasValue(const QString& key) const;

  /** @return the side for a value not shown yet: the one with its unit, else an empty one, else none */
  std::optional<CPlotData::YSide> sideFor(const choice_t& choice, const QList<choice_t>& choices) const;

  /**
     @brief Show the value @p key on the side sideFor() gives; the filled value stays, the lines follow in the order of
            @p choices

     Does nothing if it is shown already, not among @p choices or there is no side for it.
   */
  void addValue(const QString& key, const QList<choice_t>& choices);
  void removeValue(const QString& key);

  /** @brief Fill the value @p key, the others become lines in the order of @p choices */
  void setFilledValue(const QString& key, const QList<choice_t>& choices);

  /** @brief Show the value @p key on @p side; if that side has another unit, all values change their side */
  void setSide(const QString& key, CPlotData::YSide side, const QList<choice_t>& choices);

  /** @brief Draw the value @p key in series colour @p colorIdx, see value_t::colorIdx */
  void setColorIdx(const QString& key, qint32 colorIdx);

  /** @brief Set the x axis; a distance axis drops the values that work over time only */
  void setXKind(CPlotAxis::Kind kind, const QList<choice_t>& choices);

  /** @return the setup as text, to be stored */
  QStringList toStringList() const;
  /** @return the setup written by toStringList(), none if @p list is not valid */
  static std::optional<CPlotSetup> fromStringList(const QStringList& list);

  QList<value_t> values; /**< the first one is filled if isFilled, the others are lines; a side shows only values in the
                            unit of its first one */
  CPlotAxis::Kind xKind = CPlotAxis::Kind::eLinear; /**< eLinear: distance, eTime: time */
  Activities activities = Activities::eLine;
  bool isFilled = true; /**< false: every value is a line */
};

#endif  // CPLOTSETUP_H

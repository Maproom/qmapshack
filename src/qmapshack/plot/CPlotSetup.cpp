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

#include "plot/CPlotSetup.h"

#include <algorithm>

using YSide = CPlotData::YSide;

namespace {
constexpr QLatin1StringView kDistance{"distance"};
constexpr QLatin1StringView kTime{"time"};
constexpr QLatin1StringView kActivityFill{"activities"};  // in the fill
constexpr QLatin1StringView kActivityLine{"activity line"};
constexpr QLatin1StringView kNoActivities{"no activities"};
constexpr QLatin1StringView kNoFill{"no fill"};
constexpr QLatin1Char kLeft{'L'};
constexpr QLatin1Char kRight{'R'};

/** @return the index in @p choices, -1 if there is none */
qsizetype indexOf(const QList<CPlotSetup::choice_t>& choices, const QString& key) {
  const auto it = std::find_if(choices.cbegin(), choices.cend(),
                               [&key](const CPlotSetup::choice_t& choice) { return choice.key == key; });
  return it == choices.cend() ? -1 : std::distance(choices.cbegin(), it);
}

/** @return the choice with @p key, a default one if there is none */
CPlotSetup::choice_t choiceOf(const QList<CPlotSetup::choice_t>& choices, const QString& key) {
  return choices.value(indexOf(choices, key));
}

YSide otherSide(YSide side) { return side == YSide::eLeft ? YSide::eRight : YSide::eLeft; }
}  // namespace

bool CPlotSetup::hasValue(const QString& key) const {
  return std::any_of(values.cbegin(), values.cend(), [&key](const value_t& value) { return value.key == key; });
}

std::optional<YSide> CPlotSetup::sideFor(const choice_t& choice, const QList<choice_t>& choices) const {
  for (const value_t& value : values) {
    if (choiceOf(choices, value.key).canShareAxisWith(choice)) {
      return value.side;
    }
  }
  for (const YSide side : {YSide::eLeft, YSide::eRight}) {
    if (std::none_of(values.cbegin(), values.cend(), [side](const value_t& value) { return value.side == side; })) {
      return side;
    }
  }
  return {};
}

void CPlotSetup::addValue(const QString& key, const QList<choice_t>& choices) {
  const qsizetype idx = indexOf(choices, key);
  if ((idx < 0) || hasValue(key)) {
    return;
  }
  const std::optional<YSide>& side = sideFor(choices[idx], choices);
  if (!side.has_value()) {
    return;
  }
  values << value_t{key, *side};
  // a copy: the sort moves the values
  const QString keyFilled = values.first().key;
  setFilledValue(keyFilled, choices);
}

void CPlotSetup::removeValue(const QString& key) {
  values.removeIf([&key](const value_t& value) { return value.key == key; });
}

void CPlotSetup::setFilledValue(const QString& key, const QList<choice_t>& choices) {
  if (!hasValue(key)) {
    return;
  }
  std::stable_sort(values.begin(), values.end(), [&key, &choices](const value_t& v1, const value_t& v2) {
    if ((v1.key == key) || (v2.key == key)) {
      return (v1.key == key) && (v2.key != key);
    }
    return indexOf(choices, v1.key) < indexOf(choices, v2.key);
  });
}

void CPlotSetup::setSide(const QString& key, YSide side, const QList<choice_t>& choices) {
  const auto it = std::find_if(values.begin(), values.end(), [&key](const value_t& value) { return value.key == key; });
  if ((it == values.end()) || (it->side == side)) {
    return;
  }

  const choice_t& choice = choiceOf(choices, key);
  const bool hasOtherUnit = std::any_of(values.cbegin(), values.cend(), [&](const value_t& value) {
    return (value.side == side) && !choiceOf(choices, value.key).canShareAxisWith(choice);
  });
  if (!hasOtherUnit) {
    it->side = side;
    return;
  }
  for (value_t& value : values) {
    value.side = otherSide(value.side);
  }
}

void CPlotSetup::setColorIdx(const QString& key, qint32 colorIdx) {
  for (value_t& value : values) {
    if (value.key == key) {
      value.colorIdx = colorIdx;
    }
  }
}

void CPlotSetup::setXKind(CPlotAxis::Kind kind, const QList<choice_t>& choices) {
  xKind = kind;
  if (kind == CPlotAxis::Kind::eTime) {
    return;
  }
  values.removeIf([&choices](const value_t& value) { return choiceOf(choices, value.key).isTimeOnly; });
}

QStringList CPlotSetup::toStringList() const {
  QStringList list;
  list << (xKind == CPlotAxis::Kind::eTime ? kTime : kDistance);
  switch (activities) {
    case Activities::eNone:
      list << kNoActivities;
      break;
    case Activities::eLine:
      list << kActivityLine;
      break;
    case Activities::eFill:
      list << kActivityFill;
      break;
  }
  if (!isFilled) {
    list << kNoFill;
  }
  for (const value_t& value : values) {
    const QString& colorIdx = value.colorIdx >= 0 ? QString::number(value.colorIdx) : QString();
    list << colorIdx + (value.side == YSide::eLeft ? kLeft : kRight) + value.key;
  }
  return list;
}

std::optional<CPlotSetup> CPlotSetup::fromStringList(const QStringList& list) {
  if ((list.size() < 2) || ((list[0] != kTime) && (list[0] != kDistance)) ||
      ((list[1] != kActivityFill) && (list[1] != kActivityLine) && (list[1] != kNoActivities))) {
    return {};
  }

  CPlotSetup setup;
  setup.xKind = list[0] == kTime ? CPlotAxis::Kind::eTime : CPlotAxis::Kind::eLinear;
  setup.activities = list[1] == kActivityFill   ? Activities::eFill
                     : list[1] == kActivityLine ? Activities::eLine
                                                : Activities::eNone;
  // optional, a value starts with its side, after its colour if it has one
  setup.isFilled = (list.size() < 3) || (list[2] != kNoFill);
  const QStringList& values = list.mid(setup.isFilled ? 2 : 3);
  for (const QString& entry : values) {
    // one digit; a colour the list lacks is dropped
    const qint32 digit = entry.isEmpty() ? -1 : entry[0].unicode() - u'0';
    const bool hasColor = digit >= 0 && digit <= 9;
    const QString& text = hasColor ? entry.mid(1) : entry;
    const QString& key = text.mid(1);
    if (key.isEmpty() || setup.hasValue(key) || ((text[0] != kLeft) && (text[0] != kRight))) {
      return {};
    }
    setup.values << value_t{key, text[0] == kLeft ? YSide::eLeft : YSide::eRight,
                            hasColor && digit < CPlotData::kColorCount ? digit : -1};
  }
  return setup;
}

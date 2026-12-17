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

#include <QTest>

#include "plot/CPlotSetup.h"

using YSide = CPlotData::YSide;
using Kind = CPlotAxis::Kind;

namespace {
/** Two values in m, one in km/h, one in km over time only, one in % */
const QList<CPlotSetup::choice_t> kChoices = {{"ele", "Elevation", "m", 1.0},
                                              {"dem", "Elevation (DEM)", "m", 1.0},
                                              {"speed", "Speed", "km/h", 3.6},
                                              {"progress", "Progress", "km", 0.001, true},
                                              {"slope", "Slope", "%", 1.0}};

/** @return e.g. "ele:L speed:R" */
QString textOf(const CPlotSetup& setup) {
  QStringList list;
  for (const CPlotSetup::value_t& value : setup.values) {
    list << value.key + (value.side == YSide::eLeft ? ":L" : ":R");
  }
  return list.join(' ');
}

CPlotSetup makeSetup(const QStringList& keys) {
  CPlotSetup setup;
  setup.xKind = Kind::eTime;
  for (const QString& key : keys) {
    setup.addValue(key, kChoices);
  }
  return setup;
}
}  // namespace

class test_CPlotSetup : public QObject {
  Q_OBJECT

 private slots:
  void addValue_data();
  void addValue();
  void addValueRefused();
  void sameUnitOtherFactor();
  void timeOnlyHasItsOwnAxis();
  void setFilledValue();
  void noFill();
  void setSide_data();
  void setSide();
  void distanceDropsTimeOnly();
  void textForm();
  void textFormInvalid_data();
  void textFormInvalid();
};

void test_CPlotSetup::addValue_data() {
  QTest::addColumn<QStringList>("keys");
  QTest::addColumn<QString>("expected");
  QTest::newRow("first goes left") << QStringList{"speed"} << "speed:L";
  QTest::newRow("same unit, same side") << QStringList{"ele", "dem"} << "ele:L dem:L";
  QTest::newRow("other unit goes right") << QStringList{"ele", "speed"} << "ele:L speed:R";
  QTest::newRow("the filled one stays first") << QStringList{"speed", "dem", "ele"} << "speed:L ele:R dem:R";
  QTest::newRow("a third unit is refused") << QStringList{"ele", "speed", "slope", "dem"} << "ele:L dem:L speed:R";
}

void test_CPlotSetup::addValue() {
  QFETCH(QStringList, keys);
  QFETCH(QString, expected);
  QCOMPARE(textOf(makeSetup(keys)), expected);
}

void test_CPlotSetup::addValueRefused() {
  CPlotSetup setup = makeSetup({"ele"});
  setup.addValue("ele", kChoices);
  setup.addValue("unknown", kChoices);
  QCOMPARE(textOf(setup), "ele:L");

  // the left side is free again
  setup.addValue("speed", kChoices);
  setup.removeValue("ele");
  setup.addValue("slope", kChoices);
  QCOMPARE(textOf(setup), "speed:R slope:L");
}

void test_CPlotSetup::sameUnitOtherFactor() {
  const QList<CPlotSetup::choice_t> choices = {{"a", "A", "m", 1.0}, {"b", "B", "m", 2.0}};
  CPlotSetup setup;
  setup.addValue("a", choices);
  setup.addValue("b", choices);
  QCOMPARE(textOf(setup), "a:L b:R");
}

void test_CPlotSetup::timeOnlyHasItsOwnAxis() {
  // a short track: the progress is in m as the elevation
  const QList<CPlotSetup::choice_t> choices = {{"ele", "Elevation", "m", 1.0},
                                               {"progress", "Progress", "m", 1.0, true}};
  CPlotSetup setup;
  setup.xKind = Kind::eTime;
  setup.addValue("ele", choices);
  setup.addValue("progress", choices);
  QCOMPARE(textOf(setup), "ele:L progress:R");
  setup.setSide("ele", YSide::eRight, choices);
  QCOMPARE(textOf(setup), "ele:R progress:L");
}

void test_CPlotSetup::setFilledValue() {
  CPlotSetup setup = makeSetup({"ele", "dem", "speed"});
  setup.setFilledValue("speed", kChoices);
  QCOMPARE(textOf(setup), "speed:R ele:L dem:L");
  // the one filled before goes back to its place
  setup.setFilledValue("dem", kChoices);
  QCOMPARE(textOf(setup), "dem:L ele:L speed:R");
  setup.setFilledValue("slope", kChoices);
  QCOMPARE(textOf(setup), "dem:L ele:L speed:R");
  // the next one is filled
  setup.removeValue("dem");
  QCOMPARE(textOf(setup), "ele:L speed:R");
}

void test_CPlotSetup::noFill() {
  CPlotSetup setup = makeSetup({"ele", "speed"});
  setup.isFilled = false;
  // the order stays, a new value is a line too
  setup.addValue("dem", kChoices);
  QVERIFY(!setup.isFilled);
  QCOMPARE(textOf(setup), "ele:L dem:L speed:R");
}

void test_CPlotSetup::setSide_data() {
  QTest::addColumn<QStringList>("keys");
  QTest::addColumn<QString>("key");
  QTest::addColumn<YSide>("side");
  QTest::addColumn<QString>("expected");
  QTest::newRow("empty side") << QStringList{"ele", "dem"} << "dem" << YSide::eRight << "ele:L dem:R";
  QTest::newRow("side in use swaps") << QStringList{"ele", "dem", "speed"} << "dem" << YSide::eRight
                                     << "ele:R dem:R speed:L";
  QTest::newRow("side it has") << QStringList{"ele", "speed"} << "ele" << YSide::eLeft << "ele:L speed:R";
  QTest::newRow("value not shown") << QStringList{"ele"} << "speed" << YSide::eRight << "ele:L";
}

void test_CPlotSetup::setSide() {
  QFETCH(QStringList, keys);
  QFETCH(QString, key);
  QFETCH(YSide, side);
  QFETCH(QString, expected);
  CPlotSetup setup = makeSetup(keys);
  setup.setSide(key, side, kChoices);
  QCOMPARE(textOf(setup), expected);
}

void test_CPlotSetup::distanceDropsTimeOnly() {
  CPlotSetup setup = makeSetup({"ele", "progress"});
  QCOMPARE(textOf(setup), "ele:L progress:R");
  setup.setXKind(Kind::eLinear, kChoices);
  QCOMPARE(setup.xKind, Kind::eLinear);
  QCOMPARE(textOf(setup), "ele:L");
}

void test_CPlotSetup::textForm() {
  CPlotSetup setup = makeSetup({"ele", "speed"});
  setup.activities = CPlotSetup::Activities::eNone;
  // a key of an unknown extension can hold any character
  setup.values << CPlotSetup::value_t{"ns:a,b;c d", YSide::eRight};
  const std::optional<CPlotSetup>& read = CPlotSetup::fromStringList(setup.toStringList());
  QVERIFY(read.has_value());
  QVERIFY(*read == setup);

  setup.xKind = Kind::eLinear;
  QVERIFY(*read != setup);

  // each way to mark the activities
  for (const CPlotSetup::Activities activities :
       {CPlotSetup::Activities::eLine, CPlotSetup::Activities::eFill, CPlotSetup::Activities::eNone}) {
    setup.activities = activities;
    QCOMPARE(CPlotSetup::fromStringList(setup.toStringList())->activities, activities);
  }

  setup.isFilled = false;
  const std::optional<CPlotSetup>& readNoFill = CPlotSetup::fromStringList(setup.toStringList());
  QVERIFY(readNoFill.has_value());
  QVERIFY(*readNoFill == setup);

  // a chosen colour goes before the side
  setup.values[0].colorIdx = 7;
  setup.values[1].colorIdx = 0;
  // a key may start with a digit too
  setup.values << CPlotSetup::value_t{"5ns", YSide::eRight, 2};
  QVERIFY(setup.toStringList().contains("7Lele"));
  QVERIFY(setup.toStringList().contains("0Rspeed"));
  QVERIFY(setup.toStringList().contains("2R5ns"));
  QVERIFY(!setup.toStringList().contains("R5ns"));
  QCOMPARE(CPlotSetup::fromStringList(setup.toStringList()), setup);
  setup.setColorIdx(setup.values[0].key, -1);
  QCOMPARE(CPlotSetup::fromStringList(setup.toStringList())->values[0].colorIdx, -1);

  // a colour the list lacks is dropped, the value stays
  const std::optional<CPlotSetup>& readBeyond = CPlotSetup::fromStringList({"time", "activities", "9Lele"});
  QVERIFY(readBeyond.has_value());
  QCOMPARE(readBeyond->values.first().key, "ele");
  QCOMPARE(readBeyond->values.first().colorIdx, -1);

  // a setup stored without the fill entry is filled
  const std::optional<CPlotSetup>& readOld = CPlotSetup::fromStringList({"time", "activities", "Lele"});
  QVERIFY(readOld.has_value());
  QVERIFY(readOld->isFilled);
  QCOMPARE(readOld->values.size(), 1);

  // a new graph has no values yet
  const std::optional<CPlotSetup>& readEmpty = CPlotSetup::fromStringList(CPlotSetup().toStringList());
  QVERIFY(readEmpty.has_value());
  QVERIFY(*readEmpty == CPlotSetup());
}

void test_CPlotSetup::textFormInvalid_data() {
  QTest::addColumn<QStringList>("list");
  QTest::newRow("empty") << QStringList{};
  QTest::newRow("colour without side") << QStringList{"time", "activities", "3ele"};
  QTest::newRow("colour only") << QStringList{"time", "activities", "3"};
  QTest::newRow("x axis only") << QStringList{"time"};
  QTest::newRow("x axis") << QStringList{"foo", "activities", "Lele"};
  QTest::newRow("activities") << QStringList{"time", "foo", "Lele"};
  QTest::newRow("side") << QStringList{"time", "activities", "Xele"};
  QTest::newRow("no key") << QStringList{"time", "activities", "L"};
  QTest::newRow("empty value") << QStringList{"time", "activities", ""};
  QTest::newRow("value twice") << QStringList{"time", "activities", "Lele", "Rele"};
  QTest::newRow("no fill twice") << QStringList{"time", "activities", "no fill", "no fill"};
}

void test_CPlotSetup::textFormInvalid() {
  QFETCH(QStringList, list);
  QVERIFY(!CPlotSetup::fromStringList(list).has_value());
}

QTEST_GUILESS_MAIN(test_CPlotSetup)
#include "test_CPlotSetup.moc"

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

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <limits>

#include "helpers/CLimit.h"
#include "helpers/CLimitShared.h"
#include "setup/CAppOpts.h"

// CSettings reads the config file from here.
CAppOpts* qlOpts = nullptr;

class test_CLimit : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanupTestCase();
  void userChangeMarksChanged_data();
  void userChangeMarksChanged();
  void userChangeFromNoValue_data();
  void userChangeFromNoValue();
  void userModeStartsWithDataRange();
  void userLimitsSurviveModeChange();
  void setDefaultIsSilent();
  void takeStored_data();
  void takeStored();
  void takeStoredWithoutRange();
  void sysLimitIsShared();
  void sysChangeIgnoredInOtherModes();
  void sysAsDefault();

 private:
  QTemporaryDir dir;
  CLimitShared shared{"Test"};
};

static void setLimit(CLimit& limit, bool isMax, qreal val) {
  if (isMax) {
    limit.setMax(val);
  } else {
    limit.setMin(val);
  }
}

void test_CLimit::initTestCase() {
  QVERIFY(dir.isValid());
  qlOpts = new CAppOpts(false, false, false, dir.filePath("test.conf"), "", "", "", "", CShotOptions::opts_t(), {});
}

void test_CLimit::cleanupTestCase() {
  delete qlOpts;
  qlOpts = nullptr;
}

void test_CLimit::userChangeMarksChanged_data() {
  QTest::addColumn<bool>("isMax");
  QTest::newRow("min") << false;
  QTest::newRow("max") << true;
}

void test_CLimit::userChangeMarksChanged() {
  QFETCH(bool, isMax);

  int cntChanged = 0;
  auto getMin = [](const QString&) { return 1.0; };
  auto getMax = [](const QString&) { return 10.0; };
  CLimit limit(
      shared, getMin, getMax, getMin, getMax, [](const QString&) { return QString(); },
      [&cntChanged]() { ++cntChanged; }, "src");
  limit.setMode(CLimit::eModeUser);
  cntChanged = 0;

  setLimit(limit, isMax, 5.0);
  QCOMPARE(cntChanged, 1);
  setLimit(limit, isMax, 5.0);
  QCOMPARE(cntChanged, 1);
  setLimit(limit, isMax, 6.0);
  QCOMPARE(cntChanged, 2);
}

void test_CLimit::userChangeFromNoValue_data() { userChangeMarksChanged_data(); }

void test_CLimit::userChangeFromNoValue() {
  QFETCH(bool, isMax);

  int cntChanged = 0;
  auto getNone = [](const QString&) { return NOFLOAT; };
  CLimit limit(
      shared, getNone, getNone, getNone, getNone, [](const QString&) { return QString(); },
      [&cntChanged]() { ++cntChanged; }, "src");
  limit.setMode(CLimit::eModeUser);
  cntChanged = 0;

  setLimit(limit, isMax, 5.0);
  QCOMPARE(cntChanged, 1);
}

static qreal dataMin(const QString&) { return 1.0; }
static qreal dataMax(const QString&) { return 10.0; }
static qreal noLimit(const QString&) { return NOFLOAT; }
static QString noUnit(const QString&) { return QString(); }

void test_CLimit::userModeStartsWithDataRange() {
  int cntChanged = 0;
  CLimit limit(shared, dataMin, dataMax, noLimit, noLimit, noUnit, [&cntChanged]() { ++cntChanged; }, "src");
  QCOMPARE(limit.getSource(), QString("src"));
  QVERIFY(limit.isDefault());
  QCOMPARE(limit.getMin(), NOFLOAT);
  QCOMPARE(limit.getMax(), NOFLOAT);

  limit.setMode(CLimit::eModeUser);
  QCOMPARE(limit.getMin(), 1.0);
  QCOMPARE(limit.getMax(), 10.0);
  QCOMPARE(cntChanged, 1);
  QVERIFY(!limit.isDefault());
}

void test_CLimit::userLimitsSurviveModeChange() {
  CLimit limit(shared, dataMin, dataMax, noLimit, noLimit, noUnit, []() {}, "src");
  limit.setMode(CLimit::eModeUser);
  limit.setMin(3.0);
  limit.setMax(7.0);

  limit.setMode(CLimit::eModeAuto);
  QCOMPARE(limit.getMin(), NOFLOAT);
  QVERIFY(!limit.isDefault());

  limit.setMode(CLimit::eModeUser);
  QCOMPARE(limit.getMin(), 3.0);
  QCOMPARE(limit.getMax(), 7.0);
}

void test_CLimit::setDefaultIsSilent() {
  int cntChanged = 0;
  CLimit limit(shared, dataMin, dataMax, noLimit, noLimit, noUnit, [&cntChanged]() { ++cntChanged; }, "src");
  limit.setMode(CLimit::eModeUser);
  limit.setMin(3.0);
  cntChanged = 0;

  QSignalSpy spy(&limit, &CLimit::sigChanged);
  limit.setDefault();
  QVERIFY(limit.isDefault());
  QCOMPARE(limit.getSource(), QString("src"));
  QCOMPARE(cntChanged, 0);
  QCOMPARE(spy.count(), 0);
}

void test_CLimit::takeStored_data() {
  QTest::addColumn<CLimit::mode_e>("mode1");
  QTest::addColumn<CLimit::mode_e>("mode2");
  QTest::addColumn<bool>("isFirst");
  QTest::newRow("user, user") << CLimit::eModeUser << CLimit::eModeUser << true;
  QTest::newRow("user, all tracks") << CLimit::eModeUser << CLimit::eModeSys << true;
  QTest::newRow("all tracks, user") << CLimit::eModeSys << CLimit::eModeUser << false;
  QTest::newRow("automatic, user") << CLimit::eModeAuto << CLimit::eModeUser << false;
  QTest::newRow("automatic, all tracks") << CLimit::eModeAuto << CLimit::eModeSys << true;
}

void test_CLimit::takeStored() {
  QFETCH(CLimit::mode_e, mode1);
  QFETCH(CLimit::mode_e, mode2);
  QFETCH(bool, isFirst);

  int cntChanged = 0;
  CLimit limit(shared, dataMin, dataMax, noLimit, noLimit, noUnit, [&cntChanged]() { ++cntChanged; }, "src");
  QSignalSpy spy(&limit, &CLimit::sigChanged);
  limit.takeStored(mode1, 2.0, 3.0);
  limit.takeStored(mode2, 4.0, 5.0);
  QCOMPARE(cntChanged, 0);
  QCOMPARE(spy.count(), 0);
  QCOMPARE(limit.getMode(), isFirst ? mode1 : mode2);

  limit.setMode(CLimit::eModeUser);
  QCOMPARE(limit.getMin(), isFirst ? 2.0 : 4.0);
  QCOMPARE(limit.getMax(), isFirst ? 3.0 : 5.0);
}

void test_CLimit::takeStoredWithoutRange() {
  CLimit limit(shared, noLimit, noLimit, noLimit, noLimit, noUnit, []() {}, "src");
  limit.takeStored(CLimit::eModeUser, std::numeric_limits<qreal>::max(), std::numeric_limits<qreal>::lowest());
  QCOMPARE(limit.getMin(), NOFLOAT);
  QCOMPARE(limit.getMax(), NOFLOAT);
}

void test_CLimit::sysLimitIsShared() {
  // the automatic limits apply to values without stored ones
  CLimit limit1(shared, noLimit, noLimit, dataMin, dataMax, noUnit, []() {}, "src");
  CLimit limit2(shared, noLimit, noLimit, dataMin, dataMax, noUnit, []() {}, "src");
  CLimit other(shared, noLimit, noLimit, dataMin, dataMax, noUnit, []() {}, "other");
  for (CLimit* limit : {&limit1, &limit2, &other}) {
    limit->setMode(CLimit::eModeSys);
    QCOMPARE(limit->getMin(), 1.0);
  }

  QSignalSpy spy1(&limit1, &CLimit::sigChanged);
  QSignalSpy spy2(&limit2, &CLimit::sigChanged);
  QSignalSpy spyOther(&other, &CLimit::sigChanged);
  limit1.setMin(4.0);
  QCOMPARE(limit1.getMin(), 4.0);
  QCOMPARE(spy1.count(), 1);
  QCOMPARE(limit2.getMin(), 4.0);
  QCOMPARE(spy2.count(), 1);
  QCOMPARE(other.getMin(), 1.0);
  QCOMPARE(spyOther.count(), 0);
}

void test_CLimit::sysChangeIgnoredInOtherModes() {
  CLimit sys(shared, dataMin, dataMax, noLimit, noLimit, noUnit, []() {}, "mode");
  CLimit user(shared, dataMin, dataMax, noLimit, noLimit, noUnit, []() {}, "mode");
  CLimit automatic(shared, dataMin, dataMax, noLimit, noLimit, noUnit, []() {}, "mode");
  sys.setMode(CLimit::eModeSys);
  user.setMode(CLimit::eModeUser);

  QSignalSpy spyUser(&user, &CLimit::sigChanged);
  QSignalSpy spyAuto(&automatic, &CLimit::sigChanged);
  sys.setMax(8.0);
  QCOMPARE(spyUser.count(), 0);
  QCOMPARE(spyAuto.count(), 0);
  QCOMPARE(user.getMax(), 10.0);
}

void test_CLimit::sysAsDefault() {
  CLimit limit(shared, noLimit, noLimit, dataMin, dataMax, noUnit, []() {}, "default", CLimit::eModeSys);
  QCOMPARE(limit.getMode(), CLimit::eModeSys);
  QVERIFY(limit.isDefault());
  QCOMPARE(limit.getMinSet(), NOFLOAT);
  QCOMPARE(limit.getMin(), 1.0);

  limit.setMin(4.0);
  QCOMPARE(limit.getMinSet(), 4.0);
  QCOMPARE(limit.getMin(), 4.0);
  QCOMPARE(limit.getMax(), 10.0);

  // own limits start automatic, and each side can stay so
  limit.setMode(CLimit::eModeUser);
  QVERIFY(!limit.isDefault());
  QCOMPARE(limit.getMinSet(), NOFLOAT);
  QCOMPARE(limit.getMin(), 1.0);
  limit.setMax(5.0);
  QCOMPARE(limit.getMin(), 1.0);
  QCOMPARE(limit.getMax(), 5.0);

  limit.setMode(CLimit::eModeSys);
  QCOMPARE(limit.getMin(), 4.0);
  QCOMPARE(limit.getMax(), 10.0);
}

QTEST_GUILESS_MAIN(test_CLimit)
#include "test_CLimit.moc"

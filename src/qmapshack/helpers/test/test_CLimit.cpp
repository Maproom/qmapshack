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

#include <QTemporaryDir>
#include <QTest>

#include "helpers/CLimit.h"
#include "setup/CAppOpts.h"

// CSettings reads the config file from here.
CAppOpts* qlOpts = nullptr;

// gis/qms/serialization.cpp defines them; the meta type code of CLimit needs them.
QDataStream& operator<<(QDataStream& stream, const CLimit&) { return stream; }
QDataStream& operator>>(QDataStream& stream, CLimit&) { return stream; }

class test_CLimit : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanupTestCase();
  void userChangeMarksChanged_data();
  void userChangeMarksChanged();
  void userChangeFromNoValue_data();
  void userChangeFromNoValue();

 private:
  QTemporaryDir dir;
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
      "Test", getMin, getMax, getMin, getMax, [](const QString&) { return QString(); },
      [&cntChanged]() { ++cntChanged; });
  limit.setSource("src");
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
      "Test", getNone, getNone, getNone, getNone, [](const QString&) { return QString(); },
      [&cntChanged]() { ++cntChanged; });
  limit.setSource("src");
  limit.setMode(CLimit::eModeUser);
  cntChanged = 0;

  setLimit(limit, isMax, 5.0);
  QCOMPARE(cntChanged, 0);
}

QTEST_GUILESS_MAIN(test_CLimit)
#include "test_CLimit.moc"

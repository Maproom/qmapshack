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

#include "helpers/CLimitShared.h"
#include "helpers/CSettings.h"
#include "setup/CAppOpts.h"
#include "units/IUnit.h"

// CSettings reads the config file from here.
CAppOpts* qlOpts = nullptr;

class test_CLimitShared : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanupTestCase();
  void noValueWhenNotStored();
  void readsStoredValue();
  void setWritesAndSignals();
  void storesAreApart();

 private:
  QTemporaryDir dir;
};

void test_CLimitShared::initTestCase() {
  QVERIFY(dir.isValid());
  qlOpts = new CAppOpts(false, false, false, dir.filePath("test.conf"), "", "", "", "", CShotOptions::opts_t(), {});
}

void test_CLimitShared::cleanupTestCase() {
  delete qlOpts;
  qlOpts = nullptr;
}

void test_CLimitShared::noValueWhenNotStored() {
  CLimitShared shared("NotStored");
  QCOMPARE(shared.getMin("ele"), NOFLOAT);
  QCOMPARE(shared.getMax("ele"), NOFLOAT);
}

void test_CLimitShared::readsStoredValue() {
  {
    SETTINGS;
    cfg.setValue("Read/ele/min", 5.0);
  }

  CLimitShared shared("Read");
  QCOMPARE(shared.getMin("ele"), 5.0);
  QCOMPARE(shared.getMax("ele"), NOFLOAT);
}

void test_CLimitShared::setWritesAndSignals() {
  CLimitShared shared("Write");
  QSignalSpy spy(&shared, &CLimitShared::sigChanged);
  shared.setMin("ele", 3.0);
  shared.setMax("ele", 7.0);
  QCOMPARE(spy.count(), 2);
  QCOMPARE(spy.at(0).at(0).toString(), QString("ele"));
  QCOMPARE(shared.getMin("ele"), 3.0);
  QCOMPARE(shared.getMax("ele"), 7.0);

  CLimitShared other("Write");
  QCOMPARE(other.getMin("ele"), 3.0);
  QCOMPARE(other.getMax("ele"), 7.0);
}

void test_CLimitShared::storesAreApart() {
  CLimitShared graphs("Graphs");
  CLimitShared style("Style");
  QSignalSpy spy(&style, &CLimitShared::sigChanged);
  graphs.setMin("ele", 3.0);
  QCOMPARE(style.getMin("ele"), NOFLOAT);
  QCOMPARE(spy.count(), 0);
}

QTEST_GUILESS_MAIN(test_CLimitShared)
#include "test_CLimitShared.moc"

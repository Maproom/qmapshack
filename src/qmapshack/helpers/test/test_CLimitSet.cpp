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

#include <QDataStream>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

#include "helpers/CLimitSet.h"
#include "helpers/CLimitShared.h"
#include "setup/CAppOpts.h"

// CSettings reads the config file from here.
CAppOpts* qlOpts = nullptr;

class test_CLimitSet : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanupTestCase();
  void limitsBelongToTheValue();
  void resetIsSilent();
  void writeAndRead();
  void readReplaces();
  void readSingleFromOldFile();
  void readSingleWithoutSource();
  void dropUnusedRanges_data();
  void dropUnusedRanges();
  void readSetAfterSingle();
  void readTruncated();
  void writeSingleForOldVersion_data();
  void writeSingleForOldVersion();
  void merge_data();
  void merge();
  void sharedAsDefault();

 private:
  QTemporaryDir dir;
};

static qreal dataMin(const QString& source) { return source == "speed" ? 1.0 : 100.0; }
static qreal dataMax(const QString& source) { return source == "speed" ? 10.0 : 900.0; }
static QString noUnit(const QString&) { return QString(); }

/** A set that counts how often it marks its track as changed. */
struct set_t {
  int cntChanged = 0;
  CLimitShared shared{"Test"};
  CLimitSet set{shared, dataMin, dataMax, dataMin, dataMax, noUnit, [this]() { ++cntChanged; }};
};

static void setUser(CLimit& limit, qreal min, qreal max) {
  limit.setMode(CLimit::eModeUser);
  limit.setMin(min);
  limit.setMax(max);
}

static void compareUser(const CLimit& limit, qreal min, qreal max) {
  QCOMPARE(limit.getMode(), CLimit::eModeUser);
  QCOMPARE(limit.getMin(), min);
  QCOMPARE(limit.getMax(), max);
}

void test_CLimitSet::initTestCase() {
  QVERIFY(dir.isValid());
  qlOpts = new CAppOpts(false, false, false, dir.filePath("test.conf"), "", "", "", "", CShotOptions::opts_t(), {});
}

void test_CLimitSet::cleanupTestCase() {
  delete qlOpts;
  qlOpts = nullptr;
}

void test_CLimitSet::limitsBelongToTheValue() {
  set_t s;
  CLimit& ele = s.set.get("ele");
  setUser(ele, 200, 800);

  CLimit& speed = s.set.get("speed");
  QCOMPARE(speed.getSource(), QString("speed"));
  QCOMPARE(speed.getMode(), CLimit::eModeAuto);
  QCOMPARE(speed.getMax(), 10.0);
  setUser(speed, 2, 5);

  QCOMPARE(&s.set.get("ele"), &ele);
  compareUser(ele, 200, 800);
  compareUser(speed, 2, 5);
}

void test_CLimitSet::resetIsSilent() {
  set_t s;
  CLimit& ele = s.set.get("ele");
  setUser(ele, 200, 800);
  s.cntChanged = 0;

  QSignalSpy spy(&ele, &CLimit::sigChanged);
  s.set.reset();
  QVERIFY(ele.isDefault());
  QCOMPARE(s.cntChanged, 0);
  QCOMPARE(spy.count(), 0);
}

void test_CLimitSet::writeAndRead() {
  set_t s1;
  setUser(s1.set.get("ele"), 200, 800);
  setUser(s1.set.get("speed"), 2, 5);
  s1.set.get("speed").setMode(CLimit::eModeSys);
  s1.set.get("slope");

  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  s1.set.write(out);
  out << QString("end");

  set_t s2;
  QDataStream in(buffer);
  s2.set.read(in);
  compareUser(s2.set.get("ele"), 200, 800);
  QCOMPARE(s2.set.get("speed").getMode(), CLimit::eModeSys);
  s2.set.get("speed").setMode(CLimit::eModeUser);
  compareUser(s2.set.get("speed"), 2, 5);
  QVERIFY(s2.set.get("slope").isDefault());

  // nothing of what follows is consumed
  QString end;
  in >> end;
  QCOMPARE(end, QString("end"));
}

void test_CLimitSet::readReplaces() {
  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  set_t().set.write(out);

  set_t s;
  setUser(s.set.get("ele"), 200, 800);
  s.cntChanged = 0;
  QDataStream in(buffer);
  s.set.read(in);
  QVERIFY(s.set.get("ele").isDefault());
  QCOMPARE(s.cntChanged, 0);
}

static QByteArray oldRecord(CLimit::mode_e mode, const QString& source, qreal min, qreal max) {
  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  out << quint8(1) << quint8(mode) << source << min << max;
  return buffer;
}

void test_CLimitSet::readSingleFromOldFile() {
  set_t s;
  QDataStream in(oldRecord(CLimit::eModeUser, "ele", 200, 800));
  QCOMPARE(s.set.readSingle(in), QString("ele"));
  compareUser(s.set.get("ele"), 200, 800);
  QVERIFY(s.set.get("speed").isDefault());
  QCOMPARE(s.cntChanged, 0);
}

void test_CLimitSet::readSingleWithoutSource() {
  set_t s;
  // a track with a solid color keeps the mode of the last value
  QDataStream in(oldRecord(CLimit::eModeUser, "", NOFLOAT, NOFLOAT));
  QCOMPARE(s.set.readSingle(in), QString());
  QVERIFY(s.set.get("").isDefault());
}

void test_CLimitSet::dropUnusedRanges_data() {
  QTest::addColumn<CLimit::mode_e>("mode");
  QTest::addColumn<bool>("isKept");
  QTest::newRow("this track") << CLimit::eModeUser << true;
  QTest::newRow("automatic") << CLimit::eModeAuto << false;
  QTest::newRow("all tracks") << CLimit::eModeSys << false;
}

void test_CLimitSet::dropUnusedRanges() {
  QFETCH(CLimit::mode_e, mode);
  QFETCH(bool, isKept);

  set_t s;
  QDataStream in(oldRecord(mode, "ele", 200, 800));
  s.set.readSingle(in);
  CLimit& ele = s.set.get("ele");
  QSignalSpy spy(&ele, &CLimit::sigChanged);
  s.set.dropUnusedRanges();
  QCOMPARE(ele.getMode(), mode);
  QCOMPARE(s.cntChanged, 0);
  QCOMPARE(spy.count(), 0);

  // without a stored range it starts with the one of the data
  ele.setMode(CLimit::eModeUser);
  compareUser(ele, isKept ? 200 : 100, isKept ? 800 : 900);
}

void test_CLimitSet::readSetAfterSingle() {
  // a track stores both: the record for old versions first, then the set
  set_t s1;
  setUser(s1.set.get("speed"), 2, 5);
  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  s1.set.writeSingle(out, "ele");
  s1.set.write(out);

  // a track that is loaded again, e.g. from its history
  set_t s2;
  setUser(s2.set.get("slope"), 300, 400);
  QDataStream in(buffer);
  CLimit& current = s2.set.get(s2.set.readSingle(in));
  s2.set.read(in);

  QCOMPARE(current.getSource(), QString("ele"));
  QVERIFY(current.isDefault());
  compareUser(s2.set.get("speed"), 2, 5);
  QVERIFY(s2.set.get("slope").isDefault());
}

void test_CLimitSet::readTruncated() {
  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  out << quint32(2);
  buffer += oldRecord(CLimit::eModeUser, "ele", 200, 800);
  buffer += oldRecord(CLimit::eModeUser, "speed", 2, 5).chopped(4);

  set_t s;
  QDataStream in(buffer);
  s.set.read(in);
  compareUser(s.set.get("ele"), 200, 800);
  QVERIFY(s.set.get("speed").isDefault());
}

void test_CLimitSet::writeSingleForOldVersion_data() {
  QTest::addColumn<bool>("hasUser");
  QTest::newRow("user limits") << true;
  QTest::newRow("range of the data") << false;
}

void test_CLimitSet::writeSingleForOldVersion() {
  QFETCH(bool, hasUser);

  set_t s;
  if (hasUser) {
    setUser(s.set.get("ele"), 200, 800);
  }
  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  s.set.writeSingle(out, "ele");
  QCOMPARE(buffer,
           hasUser ? oldRecord(CLimit::eModeUser, "ele", 200, 800) : oldRecord(CLimit::eModeAuto, "ele", 100, 900));
}

void test_CLimitSet::merge_data() {
  QTest::addColumn<CLimit::mode_e>("modeFrom");
  QTest::addColumn<CLimit::mode_e>("modeInto");
  QTest::addColumn<bool>("isTaken");
  QTest::newRow("only the old value has user limits") << CLimit::eModeUser << CLimit::eModeAuto << true;
  QTest::newRow("user limits win over all tracks") << CLimit::eModeUser << CLimit::eModeSys << true;
  QTest::newRow("both have user limits") << CLimit::eModeUser << CLimit::eModeUser << false;
  QTest::newRow("all tracks is not taken") << CLimit::eModeSys << CLimit::eModeAuto << false;
}

void test_CLimitSet::merge() {
  QFETCH(CLimit::mode_e, modeFrom);
  QFETCH(CLimit::mode_e, modeInto);
  QFETCH(bool, isTaken);

  set_t s;
  CLimit& from = s.set.get("speedtime");
  CLimit& into = s.set.get("speed");
  setUser(from, 3, 4);
  from.setMode(modeFrom);
  if (modeInto == CLimit::eModeUser) {
    setUser(into, 2, 5);
  } else {
    into.setMode(modeInto);
  }
  s.cntChanged = 0;
  QSignalSpy spy(&into, &CLimit::sigChanged);

  s.set.merge("speedtime", "speed");
  QVERIFY(from.isDefault());
  QCOMPARE(s.cntChanged, 0);
  QCOMPARE(spy.count(), 0);
  if (isTaken) {
    compareUser(into, 3, 4);
  } else if (modeInto == CLimit::eModeUser) {
    compareUser(into, 2, 5);
  } else {
    QCOMPARE(into.getMode(), modeInto);
  }
}

void test_CLimitSet::sharedAsDefault() {
  CLimitShared shared{"Default"};
  const auto create = [&shared]() {
    return std::make_unique<CLimitSet>(shared, dataMin, dataMax, dataMin, dataMax, noUnit, []() {}, CLimit::eModeSys);
  };
  const auto set = create();
  QVERIFY(set->get("ele").isDefault());
  // own limits, automatic on both sides
  set->get("speed").setMode(CLimit::eModeUser);
  set->get("slope").setMode(CLimit::eModeAuto);

  QByteArray buffer;
  QDataStream out(&buffer, QIODevice::WriteOnly);
  set->write(out);
  const auto read = create();
  QDataStream in(buffer);
  read->read(in);
  QCOMPARE(read->get("ele").getMode(), CLimit::eModeSys);
  QCOMPARE(read->get("speed").getMode(), CLimit::eModeUser);
  QCOMPARE(read->get("speed").getMinSet(), NOFLOAT);
  QCOMPARE(read->get("slope").getMode(), CLimit::eModeAuto);

  read->dropAutoMode();
  QVERIFY(read->get("slope").isDefault());
  QCOMPARE(read->get("speed").getMode(), CLimit::eModeUser);

  // for an older version
  QByteArray single;
  QDataStream outSingle(&single, QIODevice::WriteOnly);
  set->writeSingle(outSingle, "ele");
  QCOMPARE(single, oldRecord(CLimit::eModeAuto, "ele", 100, 900));
}

QTEST_GUILESS_MAIN(test_CLimitSet)
#include "test_CLimitSet.moc"

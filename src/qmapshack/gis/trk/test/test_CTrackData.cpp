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

#include "gis/trk/CTrackData.h"

using QListInt = QList<qint32>;

class test_CTrackData : public QObject {
  Q_OBJECT

 private slots:
  void getVisibleRange_data();
  void getVisibleRange();
  void getVisibleRangeNull();
  void rangeStats();
  void rangeStatsUnknown();
};

// Segments of the given sizes, points numbered across them, the listed points hidden.
static CTrackData makeTrack(const QListInt& segSizes, const QListInt& hidden) {
  CTrackData trk;
  qint32 idx = 0;
  for (qint32 size : segSizes) {
    CTrackData::trkseg_t seg;
    for (qint32 n = 0; n < size; n++) {
      CTrackData::trkpt_t pt;
      pt.idxTotal = idx;
      if (hidden.contains(idx)) {
        pt.setFlag(CTrackData::trkpt_t::eFlagHidden);
      }
      seg.pts << pt;
      ++idx;
    }
    trk.segs << seg;
  }
  return trk;
}

void test_CTrackData::getVisibleRange_data() {
  QTest::addColumn<QListInt>("segSizes");
  QTest::addColumn<QListInt>("hidden");
  QTest::addColumn<qint32>("idx1");
  QTest::addColumn<qint32>("idx2");
  QTest::addColumn<bool>("isRange");
  QTest::addColumn<qint32>("first");
  QTest::addColumn<qint32>("last");

  QTest::newRow("all visible") << QListInt{10} << QListInt{} << 2 << 5 << true << 2 << 5;
  QTest::newRow("reversed") << QListInt{10} << QListInt{} << 5 << 2 << true << 2 << 5;
  QTest::newRow("hidden ends") << QListInt{10} << QListInt{2, 5} << 2 << 5 << true << 3 << 4;
  QTest::newRow("one hidden run") << QListInt{10} << QListInt{2, 3, 4} << 2 << 4 << false << 2 << 4;
  QTest::newRow("part of a hidden run") << QListInt{10} << QListInt{2, 3, 4, 5} << 3 << 4 << false << 3 << 4;
  QTest::newRow("hidden run at segment end") << QListInt{4, 4} << QListInt{2, 3} << 2 << 3 << false << 2 << 3;
  QTest::newRow("across the segment border") << QListInt{4, 4} << QListInt{2, 3, 4} << 2 << 6 << true << 5 << 6;
  QTest::newRow("hidden run at track end") << QListInt{4, 4} << QListInt{6, 7} << 6 << 7 << false << 6 << 7;
  QTest::newRow("hidden run at track start") << QListInt{4, 4} << QListInt{0, 1} << 1 << 0 << false << 1 << 0;
  QTest::newRow("single point") << QListInt{10} << QListInt{} << 3 << 3 << true << 3 << 3;
}

void test_CTrackData::getVisibleRange() {
  QFETCH(QListInt, segSizes);
  QFETCH(QListInt, hidden);
  QFETCH(qint32, idx1);
  QFETCH(qint32, idx2);
  QFETCH(bool, isRange);
  QFETCH(qint32, first);
  QFETCH(qint32, last);

  const CTrackData trk = makeTrack(segSizes, hidden);
  const CTrackData::trkpt_t* pt1 = trk.getTrkPtByTotalIndex(idx1);
  const CTrackData::trkpt_t* pt2 = trk.getTrkPtByTotalIndex(idx2);
  QVERIFY(pt1 != nullptr);
  QVERIFY(pt2 != nullptr);

  QCOMPARE(trk.getVisibleRange(pt1, pt2), isRange);
  QCOMPARE(pt1->idxTotal, first);
  QCOMPARE(pt2->idxTotal, last);
}

void test_CTrackData::getVisibleRangeNull() {
  const CTrackData trk = makeTrack({10}, {});
  const CTrackData::trkpt_t* pt1 = nullptr;
  const CTrackData::trkpt_t* pt2 = trk.getTrkPtByTotalIndex(3);
  QVERIFY(!trk.getVisibleRange(pt1, pt2));
  QVERIFY(pt1 == nullptr);
}

static CTrackData::trkpt_t makePoint(qint32 idx, qreal distance, qreal ascent, qreal descent, const QDateTime& time) {
  CTrackData::trkpt_t pt;
  pt.idxTotal = idx;
  pt.distance = distance;
  pt.ascent = ascent;
  pt.descent = descent;
  pt.time = time;
  return pt;
}

static QDateTime startTime() { return QDateTime(QDate(2026, 6, 14), QTime(8, 0), QTimeZone::UTC); }

void test_CTrackData::rangeStats() {
  const CTrackData::trkpt_t pt1 = makePoint(3, 1000, 50, 20, startTime());
  const CTrackData::trkpt_t pt2 = makePoint(9, 1400, 450, 30, startTime().addSecs(200));

  // the order of the points does not matter
  for (const CTrackData::range_stats_t& stats :
       {CTrackData::getRangeStats(pt1, pt2), CTrackData::getRangeStats(pt2, pt1)}) {
    QCOMPARE(stats.distance, 400.0);
    QCOMPARE(stats.ascent, 400.0);
    QCOMPARE(stats.descent, 10.0);
    QCOMPARE(stats.seconds, 200.0);
    QCOMPARE(stats.perSecond(stats.distance), 2.0);
    QCOMPARE(stats.climbRate(stats.ascent), 2.0);
    QCOMPARE(stats.climbRate(stats.descent), NOFLOAT);
    QCOMPARE(stats.climbRate(50), 0.25);
    QCOMPARE(stats.climbRate(45), NOFLOAT);
    QCOMPARE(stats.slope(stats.ascent), 45.0);
    QCOMPARE(stats.slope(0), 0.0);
  }
}

// a stop has no slope, a range without passed time no speed, and what a point lacks stays unknown
void test_CTrackData::rangeStatsUnknown() {
  const CTrackData::trkpt_t pt1 = makePoint(1, 1000, 50, 20, startTime());

  const auto stop = CTrackData::getRangeStats(pt1, makePoint(2, 1000, 50, 20, startTime().addSecs(60)));
  QCOMPARE(stop.distance, 0.0);
  QCOMPARE(stop.slope(stop.ascent), NOFLOAT);
  QCOMPARE(stop.perSecond(stop.distance), 0.0);

  const auto sameTime = CTrackData::getRangeStats(pt1, makePoint(2, 1100, 50, 20, startTime()));
  QCOMPARE(sameTime.seconds, 0.0);
  QCOMPARE(sameTime.perSecond(sameTime.distance), NOFLOAT);

  const auto backwards = CTrackData::getRangeStats(pt1, makePoint(2, 1100, 50, 20, startTime().addSecs(-5)));
  QCOMPARE(backwards.seconds, NOFLOAT);

  const auto bare = CTrackData::getRangeStats(pt1, makePoint(2, 1100, NOFLOAT, NOFLOAT, QDateTime()));
  QCOMPARE(bare.distance, 100.0);
  QCOMPARE(bare.ascent, NOFLOAT);
  QCOMPARE(bare.descent, NOFLOAT);
  QCOMPARE(bare.seconds, NOFLOAT);
  QCOMPARE(bare.slope(bare.ascent), NOFLOAT);
  QCOMPARE(bare.perSecond(bare.ascent), NOFLOAT);
  QCOMPARE(bare.climbRate(bare.ascent), NOFLOAT);
  QCOMPARE(bare.climbRate(100), NOFLOAT);
}

QTEST_GUILESS_MAIN(test_CTrackData)
#include "test_CTrackData.moc"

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

QTEST_GUILESS_MAIN(test_CTrackData)
#include "test_CTrackData.moc"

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

#include "plot/CPlotData.h"

using YSide = CPlotData::YSide;

namespace {
CPlotData::series_t makeSeries(const QPolygonF& points, YSide side = YSide::eLeft, const QList<qint32>& idx = {}) {
  CPlotData::series_t series;
  series.points = points;
  series.side = side;
  series.idxTotal = idx;
  return series;
}
}  // namespace

class test_CPlotData : public QObject {
  Q_OBJECT

 private slots:
  void addSeriesDropsPointsWithoutX();
  void addSeriesWithoutTrackIndex();
  void extentsOfNoData();
  void extentsSkipGaps();
  void extentsPerSide();
  void valueAt_data();
  void valueAt();
  void valueAtBadIndex();
};

// B11: a point without time has x NOFLOAT on a time axis
void test_CPlotData::addSeriesDropsPointsWithoutX() {
  CPlotData data(CPlotAxis::Kind::eTime);
  const qsizetype idx =
      data.addSeries(makeSeries({{100, 1}, {NOFLOAT, 2}, {300, 3}, {NOFLOAT, 4}}, YSide::eLeft, {10, 11, 12, 13}));

  QCOMPARE(idx, 0);
  QCOMPARE(data.series()[0].points, (QPolygonF{{100, 1}, {300, 3}}));
  QCOMPARE(data.series()[0].idxTotal, QList<qint32>({10, 12}));

  const CPlotData::extent_t x = data.xExtent();
  QCOMPARE(x.min, 100.0);
  QCOMPARE(x.max, 300.0);

  QCOMPARE(data.addSeries(makeSeries({{0, 0}})), 1);
}

void test_CPlotData::addSeriesWithoutTrackIndex() {
  CPlotData data;
  data.addSeries(makeSeries({{0, 1}, {NOFLOAT, 2}, {2, 3}}));
  QCOMPARE(data.series()[0].points.size(), 2);
  QVERIFY(data.series()[0].idxTotal.isEmpty());
}

void test_CPlotData::extentsOfNoData() {
  CPlotData data;
  QVERIFY(!data.xExtent().isValid());
  QVERIFY(!data.yExtent(YSide::eLeft).isValid());

  data.addSeries(makeSeries({}));
  data.addSeries(makeSeries({{0, NOFLOAT}, {1, NOFLOAT}}));
  data.addSeries(makeSeries({{NOFLOAT, 5}}));
  QVERIFY(!data.xExtent().isValid());
  QVERIFY(!data.yExtent(YSide::eLeft).isValid());
}

void test_CPlotData::extentsSkipGaps() {
  CPlotData data;
  data.addSeries(makeSeries({{-10, NOFLOAT}, {0, 5}, {1, NOFLOAT}, {2, -3}, {50, NOFLOAT}}));

  const CPlotData::extent_t x = data.xExtent();
  QCOMPARE(x.min, 0.0);
  QCOMPARE(x.max, 2.0);

  const CPlotData::extent_t y = data.yExtent(YSide::eLeft);
  QCOMPARE(y.min, -3.0);
  QCOMPARE(y.max, 5.0);
}

void test_CPlotData::extentsPerSide() {
  CPlotData data;
  data.addSeries(makeSeries({{0, 100}, {10, 200}}, YSide::eLeft));
  data.addSeries(makeSeries({{5, 1}, {20, 2}}, YSide::eRight));
  data.addSeries(makeSeries({{-5, 150}}, YSide::eLeft));

  const CPlotData::extent_t x = data.xExtent();
  QCOMPARE(x.min, -5.0);
  QCOMPARE(x.max, 20.0);

  const CPlotData::extent_t left = data.yExtent(YSide::eLeft);
  QCOMPARE(left.min, 100.0);
  QCOMPARE(left.max, 200.0);

  const CPlotData::extent_t right = data.yExtent(YSide::eRight);
  QCOMPARE(right.min, 1.0);
  QCOMPARE(right.max, 2.0);

  CPlotData onlyLeft;
  onlyLeft.addSeries(makeSeries({{0, 1}}, YSide::eLeft));
  QVERIFY(!onlyLeft.yExtent(YSide::eRight).isValid());
}

void test_CPlotData::valueAt_data() {
  QTest::addColumn<QPolygonF>("points");
  QTest::addColumn<qreal>("x");
  QTest::addColumn<qreal>("y");

  const QPolygonF line = {{0, 0}, {10, 100}, {20, 50}};
  QTest::newRow("first point") << line << 0.0 << 0.0;
  QTest::newRow("exact") << line << 10.0 << 100.0;
  QTest::newRow("last point") << line << 20.0 << 50.0;
  QTest::newRow("between") << line << 2.5 << 25.0;
  QTest::newRow("falling") << line << 15.0 << 75.0;
  QTest::newRow("left of series") << line << -1.0 << NOFLOAT;
  QTest::newRow("right of series") << line << 21.0 << NOFLOAT;
  QTest::newRow("x NOFLOAT") << line << NOFLOAT << NOFLOAT;

  const QPolygonF gap = {{0, 0}, {10, NOFLOAT}, {20, 20}, {30, 30}};
  QTest::newRow("before gap") << gap << 5.0 << NOFLOAT;
  QTest::newRow("after gap") << gap << 15.0 << NOFLOAT;
  QTest::newRow("in gap") << gap << 10.0 << NOFLOAT;
  QTest::newRow("past gap") << gap << 25.0 << 25.0;

  QTest::newRow("one point, hit") << QPolygonF{{5, 7}} << 5.0 << 7.0;
  QTest::newRow("one point, miss") << QPolygonF{{5, 7}} << 6.0 << NOFLOAT;
  QTest::newRow("empty") << QPolygonF() << 0.0 << NOFLOAT;

  QTest::newRow("same x twice: first") << QPolygonF{{0, 0}, {5, 1}, {5, 3}, {10, 5}} << 5.0 << 1.0;
  QTest::newRow("x falls back: first segment") << QPolygonF{{0, 0}, {10, 10}, {5, 20}} << 7.0 << 7.0;
}

void test_CPlotData::valueAt() {
  QFETCH(QPolygonF, points);
  QFETCH(qreal, x);
  QFETCH(qreal, y);

  CPlotData data;
  data.addSeries(makeSeries(points));
  QCOMPARE(data.valueAt(0, x), y);
}

void test_CPlotData::valueAtBadIndex() {
  CPlotData data;
  QCOMPARE(data.valueAt(0, 0), NOFLOAT);

  data.addSeries(makeSeries({{0, 1}, {1, 2}}));
  QCOMPARE(data.valueAt(-1, 0), NOFLOAT);
  QCOMPARE(data.valueAt(1, 0), NOFLOAT);
  QCOMPARE(data.valueAt(0, 0), 1.0);
}

QTEST_GUILESS_MAIN(test_CPlotData)
#include "test_CPlotData.moc"

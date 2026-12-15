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
CPlotData::series_t makeSeries(const QPolygonF& points, YSide side = YSide::eLeft) {
  CPlotData::series_t series;
  series.points = points;
  series.side = side;
  return series;
}
}  // namespace

class test_CPlotData : public QObject {
  Q_OBJECT

 private slots:
  void addSeriesDropsPointsWithoutX();
  void extentsOfNoData();
  void extentsSkipGaps();
  void extentsPerSide();
  void focusValue();
};

// the point of the focus by its id: several points at one x, points without x or value, ids the series lacks
void test_CPlotData::focusValue() {
  CPlotData data;
  CPlotData::series_t series = makeSeries({{0, 1}, {NOFLOAT, 2}, {5, 3}, {5, 4}, {6, NOFLOAT}});
  series.ids = {10, 11, 12, 14, 15};
  data.addSeries(series);
  data.addSeries(makeSeries({{0, 1}}));
  QCOMPARE(data.series()[0].ids, (QList<qint32>{10, 12, 14, 15}));

  QCOMPARE(data.focusValue(0), NOFLOAT);
  const QList<QPair<qint32, qreal>> expected = {{9, NOFLOAT},  {10, 1}, {11, NOFLOAT}, {12, 3},
                                                {13, NOFLOAT}, {14, 4}, {15, NOFLOAT}, {16, NOFLOAT}};
  for (const auto& [id, y] : expected) {
    data.focusId = id;
    QCOMPARE(data.focusValue(0), y);
  }
  data.focusId = 10;
  QCOMPARE(data.focusValue(1), NOFLOAT);  // no ids
  QCOMPARE(data.focusValue(-1), NOFLOAT);
  QCOMPARE(data.focusValue(2), NOFLOAT);
}

// B11: a point without time has x NOFLOAT on a time axis
void test_CPlotData::addSeriesDropsPointsWithoutX() {
  CPlotData data(CPlotAxis::Kind::eTime);
  const qsizetype idx = data.addSeries(makeSeries({{100, 1}, {NOFLOAT, 2}, {300, 3}, {NOFLOAT, 4}}));

  QCOMPARE(idx, 0);
  QCOMPARE(data.series()[0].points, (QPolygonF{{100, 1}, {300, 3}}));

  const CPlotData::extent_t x = data.xExtent();
  QCOMPARE(x.min, 100.0);
  QCOMPARE(x.max, 300.0);

  QCOMPARE(data.addSeries(makeSeries({{0, 0}})), 1);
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

QTEST_GUILESS_MAIN(test_CPlotData)
#include "test_CPlotData.moc"

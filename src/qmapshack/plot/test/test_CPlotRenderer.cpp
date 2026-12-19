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

#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QSet>
#include <QTest>
#include <QtMath>
#include <algorithm>
#include <cmath>

#include "plot/CPlotRenderer.h"

using YSide = CPlotData::YSide;

namespace {
const QRect kRect(0, 0, 400, 300);

QPalette lightPalette() {
  QPalette palette;
  palette.setColor(QPalette::Base, Qt::white);
  palette.setColor(QPalette::Text, Qt::black);
  palette.setColor(QPalette::Mid, Qt::gray);
  palette.setColor(QPalette::Highlight, Qt::blue);
  return palette;
}

QPalette darkPalette() {
  QPalette palette;
  palette.setColor(QPalette::Base, QColor(0x20, 0x20, 0x20));
  palette.setColor(QPalette::Text, Qt::white);
  // as dark as the background, like Fusion's dark palette
  palette.setColor(QPalette::Mid, QColor(0x22, 0x22, 0x22));
  palette.setColor(QPalette::Highlight, Qt::cyan);
  return palette;
}

CPlotData lineData(const QPolygonF& points) {
  CPlotData data;
  CPlotData::series_t series;
  series.points = points;
  data.addSeries(series);
  return data;
}

QImage render(CPlotRenderer& renderer, const QPalette& palette = lightPalette()) {
  QImage image(kRect.size(), QImage::Format_ARGB32);
  image.fill(Qt::transparent);
  QPainter p(&image);
  renderer.render(p, kRect, palette);
  return image;
}

/** The gap between the graph, its labels and the border, as the renderer computes it */
qint32 gap(const QFont& font) { return qMax(2, QFontMetrics(font).height() / 4); }

/** A flat line at y 10 in a y view of 0 to 20, so the fill reaches from the bottom to the middle */
CPlotRenderer halfFilled(const CPlotData& data) {
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  renderer.setYView(YSide::eLeft, 0, 20);
  return renderer;
}

bool isUniform(const QImage& image) {
  const QRgb first = image.pixel(0, 0);
  for (qint32 y = 0; y < image.height(); y++) {
    for (qint32 x = 0; x < image.width(); x++) {
      if (image.pixel(x, y) != first) {
        return false;
      }
    }
  }
  return true;
}
}  // namespace

class test_CPlotRenderer : public QObject {
  Q_OBJECT

 private slots:
  void styles();
  void seriesColorRepeats();
  void visibleRuns_data();
  void visibleRuns();
  void pixelMapping();
  void zoomedView();
  void noData_data();
  void noData();
  void onePoint();
  void flatData();
  void chosenColor();
  void rightAxisOnly();
  void ticMarks_data();
  void ticMarks();
  void gridVisible();
  void markerSide();
  void scaleKeepsTics();
  void scaleWithoutOverlap_data();
  void scaleWithoutOverlap();
  void extentNumbers_data();
  void extentNumbers();
  void extentNumbersNeedRoom();
  void tooSmall();
  void highResolution();
  void linesThroughSelection_data();
  void linesThroughSelection();
  void crossingFill();
  void markerWithoutValue();
  void markerIconPosition();
  void focusLabel();
  void selectionAndFocusOverGraph();
  void focusValues_data();
  void focusValues();
  void focusValuesStyle();
  void activityFill();
  void activityLine();
  void legendRow();
  void smokeAllParts();
};

void test_CPlotRenderer::styles() {
  const QFont font("Sans", 9);

  const CPlotStyle normal = CPlotStyle::normal(font);
  QCOMPARE(normal.font, font);
  QCOMPARE(normal.lineWidth, 3.0);
  QVERIFY(normal.showScales && normal.showLegend && normal.showMarkers && normal.showActivities);
  QVERIFY(normal.showFocusValues);
  QCOMPARE(normal.frame, CPlotStyle::Frame::eNone);

  const CPlotStyle icon = CPlotStyle::icon(font);
  QCOMPARE(icon.lineWidth, 2.0);
  QVERIFY(!icon.showAxisLabels && icon.showTitle);
  QVERIFY(!icon.showScales && !icon.showLegend && !icon.showMarkers && !icon.showActivities);
  QVERIFY(!icon.showFocusValues);
  QCOMPARE(icon.frame, CPlotStyle::Frame::eRounded);

  const CPlotStyle simple = CPlotStyle::simple(font);
  QCOMPARE(simple.lineWidth, 2.0);
  QVERIFY(!simple.showMargins && !simple.showAxisLabels && !simple.showScales && !simple.showLegend);
  QVERIFY(simple.showActivities && !simple.showMarkers && !simple.showFocusValues);
}

// B14: any number of series gets a colour
void test_CPlotRenderer::seriesColorRepeats() {
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    QSet<QRgb> first;
    for (qsizetype idx = 0; idx < 8; idx++) {
      first << CPlotRenderer::seriesColor(idx, palette).rgba();
    }
    QCOMPARE(first.size(), 8);

    for (qsizetype idx = 0; idx < 100; idx++) {
      const QColor color = CPlotRenderer::seriesColor(idx, palette);
      QVERIFY(color.isValid());
      QCOMPARE(color, CPlotRenderer::seriesColor(idx % 8, palette));
    }
  }
  QVERIFY(CPlotRenderer::seriesColor(0, lightPalette()) != CPlotRenderer::seriesColor(0, darkPalette()));
}

void test_CPlotRenderer::visibleRuns_data() {
  QTest::addColumn<QPolygonF>("points");
  QTest::addColumn<qreal>("x1");
  QTest::addColumn<qreal>("x2");
  QTest::addColumn<QList<QPolygonF>>("runs");

  QTest::newRow("inside") << QPolygonF{{0, 0}, {10, 10}} << 0.0 << 10.0 << QList<QPolygonF>{{{0, 0}, {10, 10}}};
  // B8: both ends interpolated on the line
  QTest::newRow("cut both ends") << QPolygonF{{0, 0}, {10, 100}, {20, 0}} << 5.0 << 15.0
                                 << QList<QPolygonF>{{{5, 50}, {10, 100}, {15, 50}}};
  // B9: the first point is right of the view's start
  QTest::newRow("starts inside") << QPolygonF{{5, 1}, {10, 2}} << 0.0 << 20.0 << QList<QPolygonF>{{{5, 1}, {10, 2}}};
  QTest::newRow("spans the view") << QPolygonF{{0, 0}, {100, 100}} << 40.0 << 60.0
                                  << QList<QPolygonF>{{{40, 40}, {60, 60}}};
  QTest::newRow("all left") << QPolygonF{{0, 0}, {1, 1}} << 5.0 << 10.0 << QList<QPolygonF>{};
  QTest::newRow("all right") << QPolygonF{{20, 0}, {30, 1}} << 5.0 << 10.0 << QList<QPolygonF>{};
  QTest::newRow("gap") << QPolygonF{{0, 0}, {1, 1}, {2, NOFLOAT}, {3, 3}, {4, 4}} << 0.0 << 4.0
                       << QList<QPolygonF>{{{0, 0}, {1, 1}}, {{3, 3}, {4, 4}}};
  QTest::newRow("lone point") << QPolygonF{{0, NOFLOAT}, {1, 5}, {2, NOFLOAT}} << 0.0 << 2.0
                              << QList<QPolygonF>{{{1, 5}}};
  QTest::newRow("out and back") << QPolygonF{{0, 0}, {20, 20}, {5, 5}} << 0.0 << 10.0
                                << QList<QPolygonF>{{{0, 0}, {10, 10}, {5, 5}}};
  QTest::newRow("empty") << QPolygonF() << 0.0 << 1.0 << QList<QPolygonF>{};
}

void test_CPlotRenderer::visibleRuns() {
  QFETCH(QPolygonF, points);
  QFETCH(qreal, x1);
  QFETCH(qreal, x2);
  QFETCH(QList<QPolygonF>, runs);

  QCOMPARE(CPlotRenderer::visibleRuns(points, x1, x2), runs);
}

void test_CPlotRenderer::pixelMapping() {
  CPlotRenderer renderer(lineData({{0, 0}, {100, 10}}), CPlotStyle::normal(QFont()));
  const QRectF area = renderer.layout(kRect);
  QVERIFY(area.isValid());
  QVERIFY(QRectF(kRect).contains(area));

  QCOMPARE(renderer.pxOf(0), area.left());
  QCOMPARE(renderer.pxOf(100), area.right());
  QVERIFY(qAbs(renderer.xAt(renderer.pxOf(37.5)) - 37.5) < 1e-9);

  QCOMPARE(renderer.pxOf(-1), NOFLOAT);
  QCOMPARE(renderer.pxOf(101), NOFLOAT);
  QCOMPARE(renderer.pxOf(NOFLOAT), NOFLOAT);
  QCOMPARE(renderer.xAt(area.left() - 1), NOFLOAT);
  QCOMPARE(renderer.xAt(area.right() + 1), NOFLOAT);
}

void test_CPlotRenderer::zoomedView() {
  CPlotRenderer renderer(lineData({{0, 0}, {100, 10}}), CPlotStyle::normal(QFont()));
  renderer.setXView(25, 75);
  const QRectF area = renderer.layout(kRect);
  QCOMPARE(renderer.pxOf(25), area.left());
  QCOMPARE(renderer.pxOf(75), area.right());
  QCOMPARE(renderer.pxOf(10), NOFLOAT);

  renderer.resetView();
  QCOMPARE(renderer.xView().min, 0.0);
  QCOMPARE(renderer.xView().max, 100.0);
  QCOMPARE(renderer.yView(YSide::eLeft).max, 10.0);
  QVERIFY(!renderer.yView(YSide::eRight).isValid());
}

void test_CPlotRenderer::noData_data() {
  QTest::addColumn<QPolygonF>("points");

  QTest::newRow("no x") << QPolygonF{{NOFLOAT, 1}};
  QTest::newRow("empty series") << QPolygonF();
  QTest::newRow("only gaps") << QPolygonF{{0, NOFLOAT}, {1, NOFLOAT}};
}

void test_CPlotRenderer::noData() {
  QFETCH(QPolygonF, points);

  CPlotRenderer renderer(lineData(points), CPlotStyle::normal(QFont()));
  QVERIFY(!renderer.hasData());
  const QImage image = render(renderer);
  QVERIFY(!isUniform(image));  // the message
  QCOMPARE(renderer.pxOf(0), NOFLOAT);
  QCOMPARE(renderer.xAt(200), NOFLOAT);

  CPlotData dataHint = lineData(points);
  dataHint.hint = "Hint";
  CPlotRenderer rendererHint(dataHint, CPlotStyle::normal(QFont()));
  QVERIFY(image != render(rendererHint));
}

void test_CPlotRenderer::onePoint() {
  CPlotRenderer renderer(lineData({{50, 7}}), CPlotStyle::normal(QFont()));
  QVERIFY(renderer.hasData());
  const QRectF area = renderer.layout(kRect);
  QVERIFY(qAbs(renderer.pxOf(50) - area.center().x()) < 1e-9);
  QVERIFY(!isUniform(render(renderer)));
}

// a flat line sits in the middle of its widened y range
void test_CPlotRenderer::flatData() {
  CPlotRenderer renderer(lineData({{0, 7}, {10, 7}, {20, 7}}), CPlotStyle::normal(QFont()));
  QVERIFY(renderer.hasData());
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);
  const QColor line = CPlotRenderer::seriesColor(0, lightPalette());
  const qint32 px = qRound(renderer.pxOf(5));
  bool found = false;
  for (qint32 y = qRound(area.center().y()) - 1; y <= qRound(area.center().y()) + 1; y++) {
    // a dot of the grid can cover every other pixel
    found |= QColor(image.pixel(px, y)) == line || QColor(image.pixel(px + 1, y)) == line;
  }
  QVERIFY(found);
}

// a series drawn in the colour chosen for it, in either scheme
void test_CPlotRenderer::chosenColor() {
  CPlotData data;
  CPlotData::series_t series;
  series.points = {{0, 7}, {10, 7}, {20, 7}};
  series.colorIdx = 3;
  data.addSeries(series);
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
    const QImage image = render(renderer, palette);
    const QRectF area = renderer.layout(kRect);
    const QColor line = CPlotRenderer::seriesColor(3, palette);
    QVERIFY(line != CPlotRenderer::seriesColor(0, palette));
    const qint32 px = qRound(renderer.pxOf(5));
    bool found = false;
    for (qint32 y = qRound(area.center().y()) - 1; y <= qRound(area.center().y()) + 1; y++) {
      found |= QColor(image.pixel(px, y)) == line || QColor(image.pixel(px + 1, y)) == line;
    }
    QVERIFY(found);
  }

  // the fill takes the colour of its line
  CPlotData filled;
  series.points = {{0, 10}, {100, 10}};
  series.colorIdx = 1;
  filled.addSeries(series);
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer = halfFilled(filled);
    const QImage image = render(renderer, palette);
    const QRectF area = renderer.layout(kRect);
    QCOMPARE(image.pixel(qRound(renderer.pxOf(25)), qRound(area.bottom() - 30)),
             CPlotRenderer::fillColor(CPlotRenderer::seriesColor(1, palette), palette).rgb());
  }
}

// with only a right y axis the left margin still holds half the first x label
void test_CPlotRenderer::rightAxisOnly() {
  CPlotData data;
  data.addSeries({"Speed", YSide::eRight, {{0, 0}, {100, 10}}});
  data.markers << CPlotData::marker_t{50, 5, QIcon(), "W", YSide::eRight};
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  const QFontMetrics fm(QFont{});
  QVERIFY(renderer.requiredMargins(kRect).left() >= fm.horizontalAdvance("100") / 2);

  // the marker's y is on the right axis: it gets a stem
  CPlotData noStem = data;
  noStem.markers.first().y = NOFLOAT;
  CPlotRenderer without(noStem, CPlotStyle::normal(QFont()));
  QVERIFY(render(renderer) != render(without));
}

void test_CPlotRenderer::ticMarks_data() {
  QTest::addColumn<bool>("hasLeft");
  QTest::addColumn<bool>("hasRight");
  QTest::addColumn<qint32>("marksLeft");
  QTest::addColumn<qint32>("marksRight");

  // without the marks at the ends of the axes: 2 to 18 on the left, 4 to 9 on the right
  QTest::newRow("left axis") << true << false << 9 << 9;
  QTest::newRow("right axis") << false << true << 6 << 6;
  QTest::newRow("both axes") << true << true << 9 << 6;
}

// each edge has the tic marks of its own axis; with one axis both edges have its marks
void test_CPlotRenderer::ticMarks() {
  QFETCH(bool, hasLeft);
  QFETCH(bool, hasRight);
  QFETCH(qint32, marksLeft);
  QFETCH(qint32, marksRight);

  CPlotData data;
  if (hasLeft) {
    data.addSeries({"Left", YSide::eLeft, {{0, 5}, {100, 5}}});
  }
  if (hasRight) {
    data.addSeries({"Right", YSide::eRight, {{0, 5}, {100, 5}}});
  }
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  // the lines stay off the edges
  renderer.setXView(-20, 120);
  if (hasLeft) {
    renderer.setYView(YSide::eLeft, 0, 20);
  }
  if (hasRight) {
    renderer.setYView(YSide::eRight, 3, 10);
  }
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);

  auto marksAt = [&](qreal x) {
    qint32 marks = 0;
    bool wasDark = false;
    for (qint32 row = qRound(area.top()) + 4; row < qRound(area.bottom()) - 4; row++) {
      const bool isDark = QColor(image.pixel(qRound(x), row)).lightness() < 80;
      marks += (isDark && !wasDark) ? 1 : 0;
      wasDark = isDark;
    }
    return marks;
  };
  QCOMPARE(marksAt(area.left() + 3), marksLeft);
  QCOMPARE(marksAt(area.right() - 3), marksRight);
}

// the grid stands out from the background in either scheme
void test_CPlotRenderer::gridVisible() {
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer(lineData({{0, 1}, {100, 1}}), CPlotStyle::normal(QFont()));
    renderer.setYView(YSide::eLeft, 0, 20);
    const QImage image = render(renderer, palette);
    const QRectF area = renderer.layout(kRect);

    // the upper half holds only the grid, away from the tic marks at the edges
    const qint32 base = palette.color(QPalette::Base).lightness();
    qint32 contrast = 0;
    for (qint32 y = qRound(area.top()) + 6; y < qRound(area.center().y()); y++) {
      for (qint32 x = qRound(area.left()) + 6; x < qRound(area.right()) - 6; x++) {
        contrast = qMax(contrast, qAbs(QColor(image.pixel(x, y)).lightness() - base));
      }
    }
    QVERIFY2(contrast > 40, qPrintable(QString::number(contrast)));
  }
}

// a marker's stem ends at its y on the marker's own axis, whatever the axis of the first series
void test_CPlotRenderer::markerSide() {
  auto withMarker = [](qreal y, YSide side) {
    CPlotData data = lineData({{0, 1}, {100, 1}});
    data.addSeries({"Right", YSide::eRight, {{0, 1}, {100, 1}}});
    data.markers << CPlotData::marker_t{50, y, QIcon(), "", side};
    CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
    renderer.setYView(YSide::eLeft, 0, 20);
    renderer.setYView(YSide::eRight, 0, 10);
    return render(renderer);
  };

  // 5 of 0 to 10 is as high as 10 of 0 to 20
  QCOMPARE(withMarker(5, YSide::eRight), withMarker(10, YSide::eLeft));
  QVERIFY(withMarker(5, YSide::eRight) != withMarker(5, YSide::eLeft));
}

// the scale has every tic label, wherever the minimum and maximum of the data are
void test_CPlotRenderer::scaleKeepsTics() {
  auto scale = [](qreal min, qreal max) {
    CPlotRenderer renderer(lineData({{0, min}, {100, max}}), CPlotStyle::normal(QFont()));
    renderer.setYView(YSide::eLeft, 0, 3);
    const QImage image = render(renderer);
    return image.copy(0, 0, qFloor(renderer.layout(kRect).left()) - 1, image.height());
  };

  QVERIFY(!isUniform(scale(0.7, 2.9)));
  QCOMPARE(scale(0.7, 2.9), scale(1.25, 1.75));
}

void test_CPlotRenderer::scaleWithoutOverlap_data() {
  QTest::addColumn<qreal>("min");
  QTest::addColumn<qreal>("max");
  QTest::addColumn<qreal>("lines");
  QTest::addColumn<qint32>("labels");

  QTest::newRow("every 5th tic") << 1000.0 << 2000.0 << 3.0 << 3;
  QTest::newRow("no round tic in view: both ends") << 610.0 << 690.0 << 1.5 << 2;
}

// in a low graph the labels of the scale stay apart
void test_CPlotRenderer::scaleWithoutOverlap() {
  QFETCH(qreal, min);
  QFETCH(qreal, max);
  QFETCH(qreal, lines);
  QFETCH(qint32, labels);

  const QFontMetrics fm{QFont()};
  CPlotRenderer renderer(lineData({{0, min}, {100, max}}), CPlotStyle::normal(QFont()));
  // a graph as high as some lines of text
  const qint32 margins = kRect.height() - qRound(renderer.layout(kRect).height());
  const QRect rect(0, 0, 400, margins + qRound(lines * fm.height()));
  QImage image(rect.size(), QImage::Format_ARGB32);
  image.fill(Qt::white);
  QPainter p(&image);
  renderer.render(p, rect, lightPalette());
  p.end();

  // without the first x label
  const QRectF area = renderer.layout(rect);
  const qint32 right = qFloor(area.left()) - fm.horizontalAdvance("0");
  qint32 found = 0;
  bool hadText = false;
  for (qint32 row = 0; row < image.height(); row++) {
    bool hasText = false;
    for (qint32 col = 0; col < right; col++) {
      hasText = hasText || QColor(image.pixel(col, row)).lightness() < 128;
    }
    found += (hasText && !hadText) ? 1 : 0;
    hadText = hasText;
  }
  QCOMPARE(found, labels);
}

void test_CPlotRenderer::extentNumbers_data() {
  QTest::addColumn<YSide>("side");
  QTest::addColumn<qreal>("viewMin");
  QTest::addColumn<qreal>("viewMax");
  QTest::addColumn<bool>("isOutside");

  QTest::newRow("left, room outside the data") << YSide::eLeft << 0.0 << 30.0 << true;
  QTest::newRow("right, room outside the data") << YSide::eRight << 0.0 << 30.0 << true;
  QTest::newRow("left, view of the data") << YSide::eLeft << 10.0 << 20.0 << false;
  QTest::newRow("left, view of the data but for rounding") << YSide::eLeft << 10.000000001 << 19.999999999 << false;
}

// the minimum and maximum are numbers inside the graph, beside their height
void test_CPlotRenderer::extentNumbers() {
  QFETCH(YSide, side);
  QFETCH(qreal, viewMin);
  QFETCH(qreal, viewMax);
  QFETCH(bool, isOutside);

  // the line stays off both edges
  CPlotData data;
  data.addSeries({"", side, {{45, 10}, {55, 20}}});
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  renderer.setXView(0, 100);
  renderer.setYView(side, viewMin, viewMax);
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);
  const qint32 height = QFontMetrics(QFont()).height();

  auto hasText = [&](qreal y, bool isAbove) {
    const qreal line = area.bottom() - (y - viewMin) * area.height() / (viewMax - viewMin);
    const qint32 top = qRound(isAbove ? line - height : line + 3);
    const qint32 left = qRound(side == YSide::eLeft ? area.left() + 10 : area.right() - 30);
    for (qint32 row = top; row < top + height - 3; row++) {
      for (qint32 col = left; col < left + 20; col++) {
        if (QColor(image.pixel(col, row)).lightness() < 80) {
          return true;
        }
      }
    }
    return false;
  };
  QVERIFY(hasText(20, isOutside));
  QVERIFY(hasText(10, !isOutside));
}

// a graph lower than a line of text has no numbers inside
void test_CPlotRenderer::extentNumbersNeedRoom() {
  CPlotRenderer renderer(lineData({{45, 10}, {55, 20}}), CPlotStyle::normal(QFont()));
  renderer.setXView(0, 100);
  const qint32 margins = kRect.height() - qRound(renderer.layout(kRect).height());
  const QRect rect(0, 0, 400, margins + QFontMetrics(QFont()).height());
  QImage image(rect.size(), QImage::Format_ARGB32);
  image.fill(Qt::white);
  QPainter p(&image);
  renderer.render(p, rect, lightPalette());
  p.end();

  const QRect inside = renderer.layout(rect).toRect().adjusted(10, 3, 0, -3);
  for (qint32 row = inside.top(); row <= inside.bottom(); row++) {
    for (qint32 col = inside.left(); col < inside.left() + 20; col++) {
      QVERIFY(QColor(image.pixel(col, row)).lightness() >= 80);
    }
  }
}

// a rect smaller than the margins shows nothing, not the message for bad data
void test_CPlotRenderer::tooSmall() {
  CPlotRenderer renderer(lineData({{0, 0}, {100, 10}}), CPlotStyle::normal(QFont()));
  QImage image(10, 10, QImage::Format_ARGB32);
  QPainter p(&image);
  renderer.render(p, image.rect(), lightPalette());
  p.end();
  QVERIFY(!renderer.layout(image.rect()).isValid());
  QVERIFY(isUniform(image));
}

// B10: a marker without a value draws no stem
void test_CPlotRenderer::markerWithoutValue() {
  auto withMarker = [](qreal x, qreal y) {
    CPlotData data = lineData({{0, 0}, {100, 10}});
    data.markers << CPlotData::marker_t{x, y, QIcon(), "W"};
    CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
    return render(renderer);
  };

  const QImage outside = withMarker(1000, 5);
  QCOMPARE(withMarker(50, NOFLOAT), outside);
  QCOMPARE(withMarker(NOFLOAT, NOFLOAT), outside);
  QVERIFY(withMarker(50, 5) != outside);
}

// the icon row sits one gap below the top and at least one gap above the graph
void test_CPlotRenderer::markerIconPosition() {
  QPixmap pixmap(32, 32);
  pixmap.fill(Qt::red);
  CPlotData data = lineData({{0, 0}, {100, 10}});
  data.markers << CPlotData::marker_t{50, NOFLOAT, QIcon(pixmap), "W"};
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);
  const qint32 px = qRound(renderer.pxOf(50));

  auto isRed = [&image, px](qint32 y) { return QColor(image.pixel(px, y)) == QColor(Qt::red); };
  qint32 first = -1;
  qint32 last = -1;
  for (qint32 y = 0; y < qint32(area.top()); y++) {
    if (isRed(y)) {
      first = first < 0 ? y : first;
      last = y;
    }
  }
  QVERIFY(first >= 0);
  QCOMPARE(first, gap(QFont()));
  QVERIFY(last < area.top() - gap(QFont()));
}

// the graph without selection and focus plus renderSelectionAndFocus() gives the whole graph
void test_CPlotRenderer::selectionAndFocusOverGraph() {
  CPlotData data = lineData({{0, 0}, {100, 10}});
  data.markers = {{52, 5, QIcon(), "B"}};
  data.focusX = 52;
  data.selectionX1 = 20;
  data.selectionX2 = 40;
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  const QImage whole = render(renderer);

  QImage parts(kRect.size(), QImage::Format_ARGB32);
  parts.fill(Qt::transparent);
  QPainter p(&parts);
  renderer.render(p, kRect, lightPalette(), false, false);
  const QImage withoutSelectionAndFocus = parts.copy();
  renderer.renderSelectionAndFocus(p, kRect, lightPalette());
  p.end();

  QVERIFY(withoutSelectionAndFocus != whole);
  QCOMPARE(parts, whole);
}

namespace {
/** @return the bounding rectangle of the pixels that differ */
QRect changedRect(const QImage& a, const QImage& b) {
  QRect rect;
  for (qint32 y = 0; y < a.height(); y++) {
    for (qint32 x = 0; x < a.width(); x++) {
      if (a.pixel(x, y) != b.pixel(x, y)) {
        rect |= QRect(x, y, 1, 1);
      }
    }
  }
  return rect;
}

/** Two flat lines on the left and the right axis with points at x 0 to 100 */
CPlotData focusData(qint32 focus) {
  CPlotData data;
  data.yAxisLeft = {"Elevation", "m", 1.0};
  data.yAxisRight = {"Speed", "km/h", 3.6};
  CPlotData::series_t ele{"Elevation", YSide::eLeft, {}};
  CPlotData::series_t speed{"Speed", YSide::eRight, {}};
  for (qint32 i = 0; i <= 100; i++) {
    ele.points << QPointF(i, 100 + i);
    ele.ids << i;
    speed.points << QPointF(i, 2 - i / 100.0);
    speed.ids << i;
  }
  data.addSeries(ele);
  data.addSeries(speed);
  data.focusX = focus;
  data.focusId = focus;
  return data;
}
}  // namespace

void test_CPlotRenderer::focusValues_data() {
  QTest::addColumn<qint32>("focus");
  QTest::addColumn<bool>("isRight");
  QTest::newRow("start") << 0 << true;
  QTest::newRow("middle") << 50 << true;
  QTest::newRow("end") << 100 << false;
}

// the box is right of the focus line, at the right end left of it, and stays inside the image
void test_CPlotRenderer::focusValues() {
  QFETCH(qint32, focus);
  QFETCH(bool, isRight);

  CPlotRenderer renderer(focusData(focus), CPlotStyle::normal(QFont()));
  const QImage with = render(renderer);
  renderer.setFocus(focus, NOIDX);
  const QRect changed = changedRect(with, render(renderer));
  QVERIFY(changed.isValid());

  // the dots reach a few pixels to both sides
  const qreal px = renderer.pxOf(focus);
  constexpr qreal kDot = 6;
  QVERIFY(isRight ? changed.right() > px + 2 * kDot : changed.left() < px - 2 * kDot);
  QVERIFY(isRight ? changed.left() > px - kDot : changed.right() < px + kDot);
  // at the ends of the data a dot sits on the graph's edge
  QVERIFY(changed.top() > renderer.layout(kRect).top() - kDot);
}

void test_CPlotRenderer::focusValuesStyle() {
  CPlotStyle style = CPlotStyle::normal(QFont());
  style.showFocusValues = false;
  CPlotRenderer renderer(focusData(50), style);
  const QImage with = render(renderer);
  renderer.setFocus(50, NOIDX);
  QCOMPARE(with, render(renderer));
}

// with marker labels off, the label of the marker nearest the focus shows above the graph
void test_CPlotRenderer::focusLabel() {
  // the part of the image above the graph area, without the cap of the focus line
  auto above = [](const QList<CPlotData::marker_t>& markers, qreal focus, bool labels) {
    CPlotData data = lineData({{0, 0}, {100, 10}});
    data.markers = markers;
    data.focusX = focus;
    CPlotStyle style = CPlotStyle::normal(QFont());
    style.showMarkerLabels = labels;
    CPlotRenderer renderer(data, style);
    const QImage image = render(renderer);
    return image.copy(0, 0, image.width(), qFloor(renderer.layout(kRect).top()) - 3);
  };
  const CPlotData::marker_t a{48, 5, QIcon(), "A"};
  const CPlotData::marker_t b{52, 5, QIcon(), "B"};
  const CPlotData::marker_t bNoLabel{52, 5, QIcon(), ""};

  QVERIFY(above({b}, 52, false) != above({b}, NOFLOAT, false));
  QCOMPARE(above({bNoLabel}, 52, false), above({bNoLabel}, NOFLOAT, false));
  // too far from the focus
  QCOMPARE(above({b}, 90, false), above({b}, NOFLOAT, false));
  // all labels shown: none extra
  QCOMPARE(above({b}, 52, true), above({b}, NOFLOAT, true));
  // the nearest of two
  QCOMPARE(above({a, b}, 52.5, false), above({CPlotData::marker_t{48, 5, QIcon(), ""}, b}, 52.5, false));
}

// the fill below the first series: per activity its hue at a fixed lightness, else the text colour faintly
void test_CPlotRenderer::activityFill() {
  CPlotData data = lineData({{0, 10}, {100, 10}});

  {
    CPlotRenderer renderer = halfFilled(data);
    const QImage image = render(renderer);
    const QRectF area = renderer.layout(kRect);
    QCOMPARE(image.pixel(qRound(renderer.pxOf(25)), qRound(area.bottom() - 5)),
             CPlotRenderer::fillColor(CPlotRenderer::seriesColor(0, lightPalette()), lightPalette()).rgb());
  }

  // two colours of one hue, as the default activities have
  data.xranges << CPlotData::xrange_t{0, 30, Qt::darkRed, "Bike"} << CPlotData::xrange_t{30, 60, Qt::red, "Train"}
               << CPlotData::xrange_t{60, 100, QColor(), "None"};
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer = halfFilled(data);
    const QImage image = render(renderer, palette);
    const QRectF area = renderer.layout(kRect);
    const qint32 y = qRound(area.bottom() - 5);
    const QColor base = palette.color(QPalette::Base);

    const QColor bike(image.pixel(qRound(renderer.pxOf(15)), y));
    const QColor train(image.pixel(qRound(renderer.pxOf(45)), y));
    QVERIFY(bike != base);
    QVERIFY(train != base);
    QVERIFY(qAbs(bike.lightness() - train.lightness()) >= 16);
    QVERIFY(bike.red() > bike.green());

    const QColor none(image.pixel(qRound(renderer.pxOf(85)), y));
    QVERIFY(none != base);
    QCOMPARE(none.red(), none.green());
    QCOMPARE(none.green(), none.blue());
    QVERIFY(qAbs(none.red() - base.red()) < 64);  // faint
  }
}

// the activities as a line on the x axis in their own colour; the fill keeps the colour of its line
void test_CPlotRenderer::activityLine() {
  CPlotData data = lineData({{0, 10}, {100, 10}});
  data.xranges << CPlotData::xrange_t{0, 50, Qt::darkRed, "Bike"} << CPlotData::xrange_t{50, 100, Qt::darkCyan, "Foot"};
  data.isXRangeLine = true;
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer = halfFilled(data);
    const QImage image = render(renderer, palette);
    const QRectF area = renderer.layout(kRect);
    const qint32 x = qRound(renderer.pxOf(15));

    const bool isDark = palette.color(QPalette::Base).lightness() < 128;
    const QColor line(image.pixel(x, qRound(area.bottom() - 3)));
    if (isDark) {
      // lifted toward white to show on the dark background
      QVERIFY(line.lightness() > QColor(Qt::darkRed).lightness());
      QVERIFY(line.red() > line.green());
    } else {
      QCOMPARE(line, QColor(Qt::darkRed));
    }

    // a line up to the series where the next activity starts, none in the fill elsewhere
    const qint32 xStart = qRound(renderer.pxOf(50) - 0.5);
    const QColor start(image.pixel(xStart, qRound(area.bottom() - 30)));
    QVERIFY(start.blue() > start.red() + 40 || start.green() > start.red() + 40);
    QVERIFY(start != QColor(image.pixel(x, qRound(area.bottom() - 30))));

    const QColor fill(image.pixel(x, qRound(area.bottom() - 30)));
    QCOMPARE(fill.rgb(), CPlotRenderer::fillColor(CPlotRenderer::seriesColor(0, palette), palette).rgb());
  }
}

// the legend is one row above the graph, for two or more series or any activity
void test_CPlotRenderer::legendRow() {
  const qint32 row = gap(QFont()) + QFontMetrics(QFont()).height();
  auto top = [](const CPlotData& data, bool showLegend = true) {
    CPlotStyle style = CPlotStyle::normal(QFont());
    style.showLegend = showLegend;
    return CPlotRenderer(data, style).requiredMargins(kRect).top();
  };

  const CPlotData one = lineData({{0, 0}, {100, 10}});
  CPlotData two = one;
  two.addSeries({"DEM", YSide::eLeft, {{0, 1}, {100, 11}}});
  CPlotData activity = one;
  activity.xranges << CPlotData::xrange_t{0, 50, Qt::darkRed, "Bike"};
  CPlotData noColor = one;
  noColor.xranges << CPlotData::xrange_t{0, 50, QColor(), "None"};

  QCOMPARE(top(two), top(one) + row);
  QCOMPARE(top(activity), top(one) + row);
  QCOMPARE(top(noColor), top(one));
  QCOMPARE(top(two, false), top(one));
}

// at a device pixel ratio of 3 everything grows with it, so no label is cut off at the edge, whatever the dpi
void test_CPlotRenderer::highResolution() {
  CPlotData data = lineData({{0, 0}, {10000, 500}});
  data.xAxis = {"Distance", "km", 0.001};
  data.yAxisLeft = {"Elevation", "m", 1.0};
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));

  constexpr qint32 kRatio = 3;
  QImage image(kRect.size() * kRatio, QImage::Format_ARGB32);
  image.setDevicePixelRatio(kRatio);
  // 72 dpi as on macOS: only the ratio scales
  image.setDotsPerMeterX(qRound(72 / 0.0254));
  image.setDotsPerMeterY(qRound(72 / 0.0254));
  image.fill(Qt::white);
  const QRectF area = renderer.layout(kRect, &image);
  QPainter p(&image);
  renderer.render(p, kRect, lightPalette());
  p.end();

  for (qint32 y = 0; y < image.height(); y++) {
    QCOMPARE(QColor(image.pixel(0, y)), QColor(Qt::white));
  }
  for (qint32 x = 0; x < image.width(); x++) {
    QCOMPARE(QColor(image.pixel(x, image.height() - 1)), QColor(Qt::white));
  }

  // the 2 px frame of the graph area is 2 px at the ratio
  const qint32 y = qRound(area.center().y() * kRatio);
  qint32 black = 0;
  for (qint32 x = qRound(area.left() * kRatio) - 10; x <= qRound(area.left() * kRatio) + 10; x++) {
    black += QColor(image.pixel(x, y)) == QColor(Qt::black) ? 1 : 0;
  }
  QVERIFY(black >= 5);

  // the rounded frame's inset is in logical pixels as well
  CPlotStyle frameOnly = CPlotStyle::icon(QFont());
  frameOnly.showTitle = false;
  frameOnly.showMargins = false;
  const CPlotRenderer framed(data, frameOnly);
  QCOMPARE(framed.requiredMargins(kRect, &image), framed.requiredMargins(kRect));
}

void test_CPlotRenderer::linesThroughSelection_data() {
  QTest::addColumn<qint32>("side");
  QTest::newRow("left axis") << qint32(YSide::eLeft);
  QTest::newRow("right axis") << qint32(YSide::eRight);
}

// the selection is drawn over the graph, half transparent: a second line inside it shows through
void test_CPlotRenderer::linesThroughSelection() {
  QFETCH(qint32, side);

  CPlotData data = lineData({{0, 10}, {100, 10}});
  data.addSeries({"Second", YSide(side), {{0, 5}, {100, 5}}});
  data.selectionX1 = 20;
  data.selectionX2 = 80;
  CPlotRenderer renderer(data, CPlotStyle::normal(QFont()));
  renderer.setYView(YSide::eLeft, 0, 20);
  renderer.setYView(YSide::eRight, 0, 20);
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);

  // y 5 of 0 to 20 on either axis is a quarter up from the bottom; the second line is red, the selection green
  QCOMPARE(CPlotRenderer::seriesColor(1, lightPalette()), QColor(0xc0, 0, 0));
  const qint32 px = qRound(renderer.pxOf(50));
  const qint32 py = qRound(area.bottom() - area.height() / 4);
  bool found = false;
  for (qint32 y = py - 2; y <= py + 2; y++) {
    const QColor color(image.pixel(px, y));
    found |= color.red() > color.green() + 30 && color.red() > color.blue() + 30;
  }
  QVERIFY(found);
}

// a series that crosses itself is filled without holes (odd-even filling leaves one at x 110, y 60)
void test_CPlotRenderer::crossingFill() {
  CPlotRenderer renderer(lineData({{165, 56}, {72, 90}, {114, 86}, {33, 51}, {129, 54}, {93, 67}}),
                         CPlotStyle::normal(QFont()));
  renderer.setXView(0, 200);
  renderer.setYView(YSide::eLeft, 0, 120);
  const QImage image = render(renderer);
  const QRectF area = renderer.layout(kRect);

  const qint32 px = qRound(renderer.pxOf(110));
  // off the grid line at 60
  const qint32 py = qRound(area.bottom() - area.height() * 60 / 120) + 3;
  QCOMPARE(image.pixel(px, py),
           CPlotRenderer::fillColor(CPlotRenderer::seriesColor(0, lightPalette()), lightPalette()).rgb());
}

// every part at once, light and dark, zoomed and in each style: paints without a crash
void test_CPlotRenderer::smokeAllParts() {
  CPlotData data(CPlotAxis::Kind::eTime);
  data.timeZone = QTimeZone("Europe/Berlin");
  data.xAxis = {"Time", "", 1.0};
  data.yAxisLeft = {"Elevation", "m", 1.0};
  data.yAxisRight = {"Speed", "km/h", 3.6};

  QPolygonF ele;
  QPolygonF speed;
  for (qint32 i = 0; i <= 100; i++) {
    ele << QPointF(1.7e9 + i * 60, 500 + 100 * std::sin(i / 10.0));
    speed << QPointF(1.7e9 + i * 60, i % 10 == 5 ? NOFLOAT : 3 + std::cos(i / 7.0));
  }
  data.addSeries({"Elevation", YSide::eLeft, ele});
  data.addSeries({"Speed", YSide::eRight, speed});
  for (qint32 i = 0; i < 20; i++) {
    data.addSeries({QString::number(i), YSide::eLeft, ele});
  }
  data.markers << CPlotData::marker_t{1.7e9 + 600, 550, QIcon(), "A"}
               << CPlotData::marker_t{1.7e9 + 3000, NOFLOAT, QIcon(), "B"};
  data.xranges << CPlotData::xrange_t{1.7e9, 1.7e9 + 3000, Qt::red, "Hike"};
  data.selectionX1 = 1.7e9 + 1200;
  data.selectionX2 = 1.7e9 + 2400;
  data.focusX = 1.7e9 + 1800;

  CPlotStyle style = CPlotStyle::normal(QFont());
  style.showMarkerLabels = true;
  for (const QPalette& palette : {lightPalette(), darkPalette()}) {
    CPlotRenderer renderer(data, style);
    QVERIFY(renderer.hasData());
    QVERIFY(!isUniform(render(renderer, palette)));

    renderer.setXView(1.7e9 + 1000, 1.7e9 + 2000);
    renderer.setYView(YSide::eLeft, 520, 560);
    QVERIFY(!isUniform(render(renderer, palette)));
  }

  for (const CPlotStyle& other : {CPlotStyle::icon(QFont()), CPlotStyle::simple(QFont())}) {
    CPlotRenderer renderer(data, other);
    QVERIFY(!isUniform(render(renderer)));
  }
}

QTEST_MAIN(test_CPlotRenderer)
#include "test_CPlotRenderer.moc"

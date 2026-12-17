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

#include <QTextDocument>
#include <QTextTable>
#include <QtTest>

#include "gis/trk/CTrkReadout.h"

static QList<CTrkReadout::column_t> columns() {
  return {
      {CTrkReadout::eDropNever, "Distance", "Distance"}, {CTrkReadout::eDropNever, "Ascent", "Ascent"},
      {CTrkReadout::eDropDuration, "Time", "Time"},      {CTrkReadout::eDropDuration, "Moving", "Time moving"},
      {CTrkReadout::eDropClock, "Clock", "Clock time"},  {CTrkReadout::eDropSpeed, "Speed", "Speed"},
      {CTrkReadout::eDropSlope, "Slope", "Slope"},       {CTrkReadout::eDropSurface, "Surface", "Surface"},
      {CTrkReadout::eDropSensor, "A", "Sensor A"},       {CTrkReadout::eDropSensor, "B", "Sensor B"},
  };
}

static CTrkReadout::row_t pointRow() {
  return {"Point 1",
          {{"5 km", "50%", ""},
           {"100 m", "", ""},
           {"1 h"},
           {"0.9 h"},
           {"12:00"},
           {"4 km/h"},
           {"1 °"},
           {"gravel"},
           {"1"},
           {"<b>2</b>"}},
          {{"Way type", "path"}}};
}
static CTrkReadout::row_t rangeRow() {
  return {"Range", {{"2 km", "20%", ""}, {"30 m", "30%", "60 m/h"}}, {{"From", "1 km"}}};
}

class test_CTrkReadout : public QObject {
  Q_OBJECT
 private slots:
  void dropOrder();
  void steadyWidth();
  void newColumns();
  void height();
  void paint();
  void toolTip();
  void toolTipStripes();

 private:
  /** @return the least width that shows everything */
  static qint32 fullWidth(const CTrkReadout& readout);
};

qint32 test_CTrkReadout::fullWidth(const CTrkReadout& readout) {
  for (qint32 width = 0; width < 5000; width++) {
    const CTrkReadout::fit_t& fit = readout.fit(width);
    if (fit.percent && fit.rate && fit.columns.size() == columns().size()) {
      return width;
    }
  }
  return 5000;
}

void test_CTrkReadout::dropOrder() {
  const QList<CTrkReadout::column_t>& all = columns();
  CTrkReadout readout(nullptr);
  readout.setColumns(all);
  readout.setPoint(pointRow());
  readout.setRange(rangeRow());

  QStringList gone;
  for (qint32 width = fullWidth(readout); width >= 0; width--) {
    const CTrkReadout::fit_t& fit = readout.fit(width);
    if (!fit.percent && !gone.contains("%")) {
      gone << "%";
    }
    if (!fit.rate && !gone.contains("rate")) {
      gone << "rate";
    }
    for (qsizetype i = all.size() - 1; i >= 0; i--) {
      if (!fit.columns.contains(i) && !gone.contains(all[i].name)) {
        gone << all[i].name;
      }
    }
  }
  QCOMPARE(gone, QStringList({"%", "rate", "Surface", "B", "A", "Clock", "Moving", "Time", "Slope", "Speed", "Ascent",
                              "Distance"}));
}

// moving the focus to shorter values or away moves no column
void test_CTrkReadout::steadyWidth() {
  CTrkReadout readout(nullptr);
  readout.setColumns(columns());
  const qint32 widthEmpty = fullWidth(readout);
  readout.setPoint(pointRow());
  const qint32 width = fullWidth(readout);
  QVERIFY(width > widthEmpty);
  readout.setPoint({"P", {{"1"}}, {}});
  QCOMPARE(fullWidth(readout), width);
  readout.setPoint({});
  QCOMPARE(fullWidth(readout), width);
}

void test_CTrkReadout::newColumns() {
  CTrkReadout readout(nullptr);
  readout.setColumns(columns());
  readout.setPoint(pointRow());
  readout.setColumns(columns());
  QVERIFY(!readout.toToolTip().isEmpty());

  readout.setColumns(columns().mid(0, 1));
  QVERIFY(readout.toToolTip().isEmpty());
  QCOMPARE(readout.fit(5000).columns.size(), 1);
}

void test_CTrkReadout::height() {
  CTrkReadout readout(nullptr);
  const QSize hint = readout.sizeHint();
  const QSize minimum = readout.minimumSizeHint();
  readout.setColumns(columns());
  readout.setPoint(pointRow());
  readout.setRange(rangeRow());
  QCOMPARE(readout.sizeHint(), hint);
  QCOMPARE(readout.minimumSizeHint(), minimum);
}

// no values, fewer cells than columns, no room
void test_CTrkReadout::paint() {
  CTrkReadout readout(nullptr);
  for (const qint32 width : {1, 50, 300, 1500}) {
    readout.resize(width, readout.sizeHint().height());
    readout.setColumns({});
    readout.grab();
    readout.setColumns(columns());
    const QImage empty = readout.grab().toImage();
    readout.setPoint(pointRow());
    readout.setRange(rangeRow());
    const QImage filled = readout.grab().toImage();
    if (width > 100) {
      QVERIFY(empty != filled);
    }
  }
}

void test_CTrkReadout::toolTip() {
  CTrkReadout readout(nullptr);
  readout.setColumns(columns());
  QVERIFY(readout.toToolTip().isEmpty());

  readout.setPoint(pointRow());
  QVERIFY(readout.toToolTip().contains("Time moving"));
  QVERIFY(readout.toToolTip().contains("5 km, 50%"));
  QVERIFY(readout.toToolTip().contains("&lt;b&gt;2&lt;/b&gt;"));
  QVERIFY(readout.toToolTip().contains("path"));
  QVERIFY(!readout.toToolTip().contains("From"));

  readout.setRange(rangeRow());
  QVERIFY(readout.toToolTip().contains("30 m, 30%, 60 m/h"));
  QVERIFY(readout.toToolTip().contains("From"));

  readout.setPoint({});
  readout.setRange({});
  QVERIFY(readout.toToolTip().isEmpty());
}

// every other row of values has a background, whatever cells it has
void test_CTrkReadout::toolTipStripes() {
  CTrkReadout readout(nullptr);
  readout.setColumns(columns());
  readout.setPoint(pointRow());
  readout.setRange(rangeRow());

  QTextDocument doc;
  doc.setHtml(readout.toToolTip());
  const QTextTable* table = qobject_cast<QTextTable*>(doc.rootFrame()->childFrames().value(0));
  QVERIFY(table != nullptr);
  // title, 10 columns, the point's way type, the range's start
  QCOMPARE(table->rows(), 13);
  for (qint32 row = 0; row < table->rows(); row++) {
    const bool isStriped = table->cellAt(row, 0).format().background().style() != Qt::NoBrush;
    QCOMPARE(isStriped, row % 2 == 1);
  }
}

QTEST_MAIN(test_CTrkReadout)
#include "test_CTrkReadout.moc"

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

#include <QtTest>

#include "gis/trk/CTrkScenario.h"

using Part = CTrkScenario::Part;

class test_CTrkScenario : public QObject {
  Q_OBJECT

 private slots:
  void defaultLayout();
  void addRowsAndColumns();
  void removeIsBlockedByPart();
  void countOutOfRange();
  void newRowHasAverageSize();
  void placeNeedsEmptyCells_data();
  void placeNeedsEmptyCells();
  void partOnlyOnce();
  void newGraphIsEmpty();
  void removeGraph();
  void removePart();
  void move();
  void merge_data();
  void merge();
  void split();
  void graphSetup();

 private:
  static CPlotSetup setupOf(const QString& key) { return CPlotSetup{{{key}}}; }
  static CTrkScenario standard() {
    return CTrkScenario::defaultScenario({setupOf("ele"), setupOf("speed"), setupOf("progress")});
  }
  /** 4 rows and 4 columns, the map on rows 1 and 2, columns 1 and 2 */
  static CTrkScenario mapInTheMiddle() {
    CTrkScenario scenario;
    scenario.setRows(4);
    scenario.setColumns(4);
    scenario.place(Part::eMap, {1, 1, 2, 2});
    return scenario;
  }
};

void test_CTrkScenario::defaultLayout() {
  const CTrkScenario& scenario = standard();
  QCOMPARE(scenario.rows(), 8);
  QCOMPARE(scenario.columns(), 10);
  QCOMPARE(scenario.parts().size(), 7);
  QVERIFY(scenario.unusedParts().isEmpty());
  QVERIFY(scenario.isReadoutShown());

  // no gap: every cell is covered
  for (qint32 row = 0; row < scenario.rows(); row++) {
    for (qint32 column = 0; column < scenario.columns(); column++) {
      QVERIFY2(scenario.partAt(row, column) != nullptr, qPrintable(QString("row %1 column %2").arg(row).arg(column)));
    }
  }
  QCOMPARE(scenario.partAt(2, 0)->setup, setupOf("speed"));
  QCOMPARE(scenario.partAt(2, 0)->graphId, 2);
  QCOMPARE(scenario.partAt(7, 6)->type, Part::ePoints);
  QCOMPARE(scenario.partAt(3, 9)->type, Part::eMap);
  QCOMPARE(scenario.partAt(4, 7)->type, Part::eInfo);
  QCOMPARE(scenario.partAt(6, 7)->type, Part::ePointInfo);
}

void test_CTrkScenario::addRowsAndColumns() {
  CTrkScenario scenario = standard();
  const QList<CTrkScenario::part_t> before = scenario.parts();
  QVERIFY(scenario.setRows(20));
  QVERIFY(scenario.setColumns(20));
  QCOMPARE(scenario.rows(), 20);
  QCOMPARE(scenario.columns(), 20);
  QCOMPARE(scenario.parts(), before);
  QVERIFY(scenario.partAt(8, 0) == nullptr);
  QVERIFY(scenario.partAt(0, 10) == nullptr);
  QVERIFY(scenario.setRows(8));
  QVERIFY(scenario.setColumns(10));
  QCOMPARE(scenario, standard());
}

void test_CTrkScenario::removeIsBlockedByPart() {
  CTrkScenario scenario = mapInTheMiddle();
  QCOMPARE(scenario.minRows(), 3);
  QCOMPARE(scenario.minColumns(), 3);
  QVERIFY(scenario.setRows(3));
  QVERIFY(scenario.setColumns(3));

  const CTrkScenario before = scenario;
  QVERIFY(!scenario.setRows(2));
  QVERIFY(!scenario.setColumns(2));
  QCOMPARE(scenario, before);

  scenario.remove(1, 1);
  QVERIFY(scenario.setRows(1));
  QVERIFY(scenario.setColumns(1));
}

void test_CTrkScenario::countOutOfRange() {
  CTrkScenario scenario;
  QVERIFY(!scenario.setRows(0));
  QVERIFY(!scenario.setColumns(-1));
  QVERIFY(!scenario.setRows(CTrkScenario::kMaxCount + 1));
  QVERIFY(scenario.setRows(CTrkScenario::kMaxCount));
  QCOMPARE(scenario.columns(), 1);
}

void test_CTrkScenario::newRowHasAverageSize() {
  CTrkScenario scenario;
  scenario.setRows(2);
  scenario.setRowStretch(0, 300);
  scenario.setRowStretch(1, 100);
  scenario.setRowStretch(2, 1);
  scenario.setRows(3);
  QCOMPARE(scenario.rowStretch(), QList<qint32>({300, 100, 200}));
  scenario.setColumnStretch(0, 0);
  QCOMPARE(scenario.columnStretch(), QList<qint32>({1}));
}

void test_CTrkScenario::placeNeedsEmptyCells_data() {
  QTest::addColumn<QRect>("cells");
  QTest::addColumn<bool>("expected");
  QTest::newRow("empty cell") << QRect(0, 0, 1, 1) << true;
  QTest::newRow("empty row above") << QRect(0, 0, 4, 1) << true;
  QTest::newRow("on the part") << QRect(1, 1, 1, 1) << false;
  QTest::newRow("overlaps a corner") << QRect(2, 2, 2, 2) << false;
  QTest::newRow("around the part") << QRect(0, 0, 4, 4) << false;
  QTest::newRow("out of the grid") << QRect(3, 3, 2, 1) << false;
  QTest::newRow("before the grid") << QRect(-1, 0, 1, 1) << false;
  QTest::newRow("no cell") << QRect() << false;
}

void test_CTrkScenario::placeNeedsEmptyCells() {
  QFETCH(QRect, cells);
  QFETCH(bool, expected);
  CTrkScenario scenario = mapInTheMiddle();
  QCOMPARE(scenario.place(Part::eGraph, cells), expected);
  QCOMPARE(scenario.parts().size(), expected ? 2 : 1);
}

void test_CTrkScenario::partOnlyOnce() {
  CTrkScenario scenario = mapInTheMiddle();
  QVERIFY(!scenario.place(Part::eMap, {0, 0, 1, 1}));
  QCOMPARE(scenario.unusedParts(), QList<Part>({Part::eInfo, Part::ePointInfo, Part::ePoints}));
  QVERIFY(scenario.place(Part::eGraph, {0, 0, 1, 1}));
  QVERIFY(scenario.place(Part::eGraph, {1, 0, 1, 1}));
}

void test_CTrkScenario::newGraphIsEmpty() {
  CTrkScenario scenario = standard();
  scenario.setRows(9);
  QVERIFY(scenario.place(Part::eGraph, {0, 8, 1, 1}));
  QVERIFY(scenario.partAt(8, 0)->setup.values.isEmpty());
  QCOMPARE(scenario.partAt(8, 0)->graphId, 4);
}

void test_CTrkScenario::removeGraph() {
  CTrkScenario scenario = standard();
  scenario.remove(1, 6);
  QVERIFY(scenario.partAt(0, 0) == nullptr);
  QCOMPARE(scenario.parts().size(), 6);
  QVERIFY(scenario.unusedParts().isEmpty());
  // the id of a graph in the grid is not given again
  QVERIFY(scenario.place(Part::eGraph, {0, 0, 7, 2}));
  QCOMPARE(scenario.partAt(0, 0)->graphId, 4);
  QVERIFY(scenario.partAt(0, 0)->setup.values.isEmpty());
}

void test_CTrkScenario::removePart() {
  CTrkScenario scenario = mapInTheMiddle();
  scenario.remove(0, 0);
  QCOMPARE(scenario, mapInTheMiddle());
  scenario.remove(2, 2);
  QVERIFY(scenario.parts().isEmpty());
  QVERIFY(scenario.unusedParts().contains(Part::eMap));
}

void test_CTrkScenario::move() {
  CTrkScenario scenario = mapInTheMiddle();
  scenario.place(Part::eGraph, {0, 0, 1, 1});
  scenario.setGraphSetup(1, setupOf("ele"));

  // over its own cells
  QVERIFY(scenario.move(1, 1, {2, 1, 2, 2}));
  QCOMPARE(scenario.partAt(1, 3)->type, Part::eMap);
  QVERIFY(scenario.partAt(1, 1) == nullptr);

  QVERIFY(!scenario.move(1, 2, {0, 0, 2, 2}));
  QVERIFY(!scenario.move(3, 0, {1, 3, 1, 1}));

  QVERIFY(scenario.move(0, 0, {0, 3, 1, 1}));
  QCOMPARE(scenario.partAt(3, 0)->graphId, 1);
  QCOMPARE(scenario.partAt(3, 0)->setup, setupOf("ele"));
}

void test_CTrkScenario::merge_data() {
  QTest::addColumn<QRect>("cells");
  QTest::addColumn<bool>("expected");
  QTest::newRow("part and empty cells") << QRect(0, 1, 4, 3) << true;
  QTest::newRow("empty cells") << QRect(0, 3, 4, 1) << false;
  QTest::newRow("cuts the part") << QRect(2, 1, 2, 2) << false;
  QTest::newRow("two parts") << QRect(0, 0, 4, 4) << false;
  QTest::newRow("out of the grid") << QRect(1, 1, 4, 2) << false;
}

void test_CTrkScenario::merge() {
  QFETCH(QRect, cells);
  QFETCH(bool, expected);
  CTrkScenario scenario = mapInTheMiddle();
  scenario.place(Part::eGraph, {0, 0, 1, 1});
  const CTrkScenario before = scenario;
  QCOMPARE(scenario.merge(cells), expected);
  if (expected) {
    QCOMPARE(scenario.partAt(1, 1)->cells, cells);
  } else {
    QCOMPARE(scenario, before);
  }
}

void test_CTrkScenario::split() {
  CTrkScenario scenario = mapInTheMiddle();
  scenario.split(2, 2);
  QCOMPARE(scenario.partAt(1, 1)->cells, QRect(1, 1, 1, 1));
  QVERIFY(scenario.partAt(2, 2) == nullptr);
}

void test_CTrkScenario::graphSetup() {
  CTrkScenario scenario = standard();
  QVERIFY(scenario.setGraphSetup(2, setupOf("heart rate")));
  QCOMPARE(scenario.partAt(2, 0)->setup, setupOf("heart rate"));
  QVERIFY(scenario != standard());
  // 0 is the id of the parts that are no graphs
  QVERIFY(!scenario.setGraphSetup(0, setupOf("ele")));
  QVERIFY(!scenario.setGraphSetup(9, setupOf("ele")));
}

QTEST_GUILESS_MAIN(test_CTrkScenario)
#include "test_CTrkScenario.moc"

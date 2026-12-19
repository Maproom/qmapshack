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

#include <QJsonDocument>
#include <QtTest>

#include "gis/trk/CTrkScenario.h"

using Part = CTrkScenario::Part;

class test_CTrkScenario : public QObject {
  Q_OBJECT

 private slots:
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
  void swap();
  void resize_data();
  void resize();
  void graphSetup();
  void jsonForm();
  void jsonFormUnknownPart();
  void jsonFormInvalid_data();
  void jsonFormInvalid();
  void limits();
  void pointColumnsAndLabels();

 private:
  static CPlotSetup setupOf(const QString& key) { return CPlotSetup{{{key}}}; }
  /** Every cell is covered: three graphs and the point table on the left, the map and the texts on the right */
  static CTrkScenario standard() {
    CTrkScenario scenario;
    scenario.setRows(8);
    scenario.setColumns(10);
    qint32 id = 0;
    for (const char* key : {"ele", "speed", "progress"}) {
      scenario.place(Part::eGraph, {0, id * 2, 7, 2});
      scenario.setGraphSetup(++id, setupOf(key));
    }
    scenario.place(Part::ePoints, {0, 6, 7, 2});
    scenario.place(Part::eMap, {7, 0, 3, 4});
    scenario.place(Part::eSummary, {7, 4, 2, 1});
    scenario.place(Part::eActivities, {9, 4, 1, 1});
    scenario.place(Part::eComment, {7, 5, 2, 1});
    scenario.place(Part::eSurface, {9, 5, 1, 1});
    scenario.place(Part::ePointInfo, {7, 6, 3, 2});
    return scenario;
  }
  static std::optional<CTrkScenario> read(const QString& json) {
    return CTrkScenario::fromJson(QJsonDocument::fromJson(json.toUtf8()).object());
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

  scenario.remove(scenario.indexAt(1, 1));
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
  QCOMPARE(scenario.unusedParts(),
           QList<Part>({Part::eSummary, Part::eActivities, Part::eComment, Part::eSummaryComment, Part::eSurface,
                        Part::ePointInfo, Part::ePoints}));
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
  scenario.remove(scenario.indexAt(1, 6));
  QVERIFY(scenario.partAt(0, 0) == nullptr);
  QCOMPARE(scenario.parts().size(), 9);
  QCOMPARE(scenario.unusedParts(), QList<Part>({Part::eSummaryComment}));
  // the id of a graph in the grid is not given again
  QVERIFY(scenario.place(Part::eGraph, {0, 0, 7, 2}));
  QCOMPARE(scenario.partAt(0, 0)->graphId, 4);
  QVERIFY(scenario.partAt(0, 0)->setup.values.isEmpty());
}

void test_CTrkScenario::removePart() {
  CTrkScenario scenario = mapInTheMiddle();
  QCOMPARE(scenario.indexAt(0, 0), -1);
  scenario.remove(scenario.indexAt(2, 2));
  QVERIFY(scenario.parts().isEmpty());
  QVERIFY(scenario.unusedParts().contains(Part::eMap));
}

void test_CTrkScenario::move() {
  CTrkScenario scenario = mapInTheMiddle();
  scenario.place(Part::eGraph, {0, 0, 1, 1});
  scenario.setGraphSetup(1, setupOf("ele"));

  // over its own cells
  QVERIFY(scenario.move(scenario.indexAt(1, 1), {2, 1, 2, 2}));
  QCOMPARE(scenario.partAt(1, 3)->type, Part::eMap);
  QVERIFY(scenario.partAt(1, 1) == nullptr);

  QVERIFY(!scenario.move(scenario.indexAt(1, 2), {0, 0, 2, 2}));
  QVERIFY(!scenario.move(scenario.indexAt(1, 2), {3, 1, 2, 2}));

  QVERIFY(scenario.move(scenario.indexAt(0, 0), {0, 3, 1, 1}));
  QCOMPARE(scenario.partAt(3, 0)->graphId, 1);
  QCOMPARE(scenario.partAt(3, 0)->setup, setupOf("ele"));
}

void test_CTrkScenario::swap() {
  CTrkScenario scenario = standard();
  const CPlotSetup setup = scenario.partAt(0, 0)->setup;
  // graph 1 and the map, which have different sizes
  scenario.swap(scenario.indexAt(1, 6), scenario.indexAt(3, 9));
  QCOMPARE(scenario.partAt(0, 0)->type, Part::eMap);
  QCOMPARE(scenario.partAt(0, 0)->cells, QRect(0, 0, 7, 2));
  QCOMPARE(scenario.partAt(0, 7)->graphId, 1);
  QCOMPARE(scenario.partAt(0, 7)->cells, QRect(7, 0, 3, 4));
  QCOMPARE(scenario.partAt(0, 7)->setup, setup);
}

void test_CTrkScenario::resize_data() {
  QTest::addColumn<QRect>("cells");
  QTest::addColumn<QRect>("expected");
  // 7 x 2 cells at column 0, row 2; row 4 and the columns from 7 on are empty down to row 5
  QTest::newRow("smaller") << QRect(1, 3, 3, 1) << QRect(1, 3, 3, 1);
  QTest::newRow("larger") << QRect(0, 2, 9, 3) << QRect(0, 2, 9, 3);
  QTest::newRow("smaller and larger") << QRect(2, 3, 7, 2) << QRect(2, 3, 7, 2);
  QTest::newRow("stops at a part above") << QRect(0, 0, 7, 4) << QRect(0, 2, 7, 2);
  QTest::newRow("stops at a part below") << QRect(0, 2, 7, 6) << QRect(0, 2, 7, 3);
  QTest::newRow("stops at the end of the grid") << QRect(-3, 2, 50, 2) << QRect(0, 2, 10, 2);
  QTest::newRow("beyond the opposite edge") << QRect(QPoint(20, 2), QPoint(6, 3)) << QRect(6, 2, 1, 2);
}

void test_CTrkScenario::resize() {
  QFETCH(QRect, cells);
  QFETCH(QRect, expected);
  CTrkScenario scenario;
  scenario.setRows(8);
  scenario.setColumns(10);
  QVERIFY(scenario.place(Part::eGraph, {0, 0, 10, 2}));
  QVERIFY(scenario.place(Part::eMap, {0, 2, 7, 2}));
  QVERIFY(scenario.place(Part::ePoints, {0, 5, 10, 3}));
  scenario.resize(scenario.indexAt(3, 6), cells);
  QCOMPARE(scenario.parts()[1].cells, expected);
  QCOMPARE(scenario.parts()[0].cells, QRect(0, 0, 10, 2));
  QCOMPARE(scenario.parts()[2].cells, QRect(0, 5, 10, 3));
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

void test_CTrkScenario::jsonForm() {
  CTrkScenario scenario = standard();
  QCOMPARE(CTrkScenario::fromJson(scenario.toJson()), scenario);

  // gaps in the ids of the graphs, another order of the parts, a graph without values, other sizes
  scenario.remove(scenario.indexAt(0, 0));
  scenario.swap(scenario.indexAt(2, 0), scenario.indexAt(0, 7));
  scenario.setRows(12);
  QVERIFY(scenario.place(Part::eGraph, {0, 9, 3, 2}));
  scenario.setRowStretch(3, 250);
  scenario.setColumnStretch(9, 1);
  scenario.setReadoutShown(false);
  CPlotSetup setup{{{"ele"}, {"ns:a,b;\"c\" \u00e4", CPlotData::YSide::eRight}}, CPlotAxis::Kind::eTime};
  setup.activities = CPlotSetup::Activities::eNone;
  QVERIFY(scenario.setGraphSetup(3, setup));
  QCOMPARE(CTrkScenario::fromJson(scenario.toJson()), scenario);

  // an empty grid
  QCOMPARE(CTrkScenario::fromJson(CTrkScenario().toJson()), CTrkScenario());
}

void test_CTrkScenario::jsonFormUnknownPart() {
  const std::optional<CTrkScenario>& scenario = read(
      R"({"rows":[1],"columns":[1,2],"parts":[{"type":"foo","cells":[0,0,1,1]},{"type":"map","cells":[1,0,1,1]}]})");
  QVERIFY(scenario.has_value());
  QCOMPARE(scenario->parts().size(), 1);
  QCOMPARE(scenario->partAt(0, 1)->type, Part::eMap);
  QVERIFY(scenario->isReadoutShown());
}

void test_CTrkScenario::jsonFormInvalid_data() {
  QTest::addColumn<QString>("json");
  const auto grid = [](const QString& parts) {
    return QString(R"({"rows":[100,100],"columns":[100,100],"parts":[%1]})").arg(parts);
  };
  const QString map = R"({"type":"map","cells":[0,0,1,1]})";
  const QString graph = R"({"type":"graph","id":1,"cells":[1,0,1,1],"setup":["time","activities"]})";
  // the base of the rows below is valid
  QVERIFY(read(grid(map + "," + graph)).has_value());

  QStringList tooMany;
  for (qint32 i = 0; i <= CTrkScenario::kMaxCount; i++) {
    tooMany << "1";
  }

  QTest::newRow("empty") << "";
  QTest::newRow("no JSON") << "foo";
  QTest::newRow("cut off") << grid(map).chopped(1);
  QTest::newRow("no rows") << R"({"rows":[],"columns":[1]})";
  QTest::newRow("no columns") << R"({"rows":[1]})";
  QTest::newRow("too many rows") << QString(R"({"rows":[%1],"columns":[1]})").arg(tooMany.join(","));
  QTest::newRow("size 0") << R"({"rows":[0],"columns":[1]})";
  QTest::newRow("huge size") << R"({"rows":[2147483647,2147483647],"columns":[1]})";
  QTest::newRow("size is text") << R"({"rows":["a"],"columns":[1]})";
  QTest::newRow("out of the grid") << grid(R"({"type":"map","cells":[1,1,2,1]})");
  QTest::newRow("huge part") << grid(R"({"type":"map","cells":[1,1,2147483647,1]})");
  QTest::newRow("three numbers") << grid(R"({"type":"map","cells":[0,0,1]})");
  QTest::newRow("no size") << grid(R"({"type":"map","cells":[0,0,0,1]})");
  QTest::newRow("overlap") << grid(map + R"(,{"type":"summary","cells":[0,0,1,1]})");
  QTest::newRow("part twice") << grid(map + R"(,{"type":"map","cells":[1,1,1,1]})");
  QTest::newRow("graph without id") << grid(R"({"type":"graph","cells":[0,0,1,1],"setup":["time","activities"]})");
  QTest::newRow("graph without setup") << grid(R"({"type":"graph","id":1,"cells":[0,0,1,1]})");
  QTest::newRow("id twice") << grid(graph +
                                    R"(,{"type":"graph","id":1,"cells":[0,0,1,1],"setup":["time","activities"]})");
}

void test_CTrkScenario::jsonFormInvalid() {
  QFETCH(QString, json);
  QVERIFY(!read(json).has_value());
}

void test_CTrkScenario::limits() {
  CTrkScenario scenario;
  QCOMPARE(scenario.limit("ql:ele"), CTrkScenario::limit_t());

  scenario.setLimit("ql:ele", {100.1, 2000});
  scenario.setLimit("ql:speeddist", {NOFLOAT, 10 / 3.6});
  QVERIFY(scenario != CTrkScenario());
  QCOMPARE(scenario.limits().size(), 2);

  // as in a file
  const QByteArray& text = QJsonDocument(scenario.toJson()).toJson();
  const std::optional<CTrkScenario>& read = CTrkScenario::fromJson(QJsonDocument::fromJson(text).object());
  QCOMPARE(read, scenario);
  QCOMPARE(read->limit("ql:speeddist").min, NOFLOAT);

  scenario.setLimit("ql:ele", {});
  scenario.setLimit("ql:speeddist", {});
  QCOMPARE(scenario, CTrkScenario());
}

void test_CTrkScenario::pointColumnsAndLabels() {
  CTrkScenario scenario;
  QCOMPARE(scenario.pointColumns(), CTrkScenario::defaultPointColumns());
  QVERIFY(!scenario.areLabelsShown());

  scenario.setPointColumns({"#num", "gpxtpx:hr", "#ele"});
  scenario.setLabelsShown(true);
  QVERIFY(scenario != CTrkScenario());
  QCOMPARE(CTrkScenario::fromJson(scenario.toJson()), scenario);

  // stored without columns
  QJsonObject json = scenario.toJson();
  json.remove("point columns");
  QCOMPARE(CTrkScenario::fromJson(json)->pointColumns(), CTrkScenario::defaultPointColumns());
}

QTEST_GUILESS_MAIN(test_CTrkScenario)
#include "test_CTrkScenario.moc"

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

#include "gis/trk/CTrkScenarioStore.h"
#include "helpers/CSettings.h"
#include "setup/CAppOpts.h"

// CSettings reads the config file from here.
CAppOpts* qlOpts = nullptr;

using Part = CTrkScenario::Part;

class test_CTrkScenarioStore : public QObject {
  Q_OBJECT

 private slots:
  void init();
  void cleanup();
  void standardIsBuiltIn();
  void folderOfMainPath();
  void otherMainPath();
  void folderSetByUser();
  void saveNeedsFolder();
  void missingMainPathIsNotCreated();
  void saveAs();
  void fileNames_data();
  void fileNames();
  void filesOfSimilarNames();
  void renameRenamesFile();
  void folderWithUmlauts();
  void idIsInTheFile();
  void copiedFileIsIgnored();
  void nameOnlyOnce();
  void save();
  void saveUnknownId();
  void rename();
  void remove();
  void changeAndResetStandard();
  void standardHasNoOtherName();
  void sortedByName();
  void invalidFilesAreIgnored_data();
  void invalidFilesAreIgnored();
  void writeFails();

 private:
  static CTrkScenario mapOnly() {
    CTrkScenario scenario;
    scenario.place(Part::eMap, {0, 0, 1, 1});
    return scenario;
  }
  static void setMainPath(const QString& path) {
    SETTINGS;
    cfg.setValue("Paths/homePath", path);
  }
  void writeFile(const QString& name, const QByteArray& content) {
    const QDir main(dir->path());
    QVERIFY(main.mkpath("Scenarios"));
    QFile file(main.filePath("Scenarios/" + name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
  }
  QStringList files() const { return QDir(dir->filePath("Scenarios")).entryList(QDir::Files); }
  static QStringList names(const CTrkScenarioStore& scenarios) {
    QStringList list;
    for (const CTrkScenarioStore::entry_t& entry : scenarios.list()) {
      list << entry.name;
    }
    return list;
  }

  std::unique_ptr<QTemporaryDir> dir; /**< the main path */
  std::unique_ptr<QTemporaryDir> dirConfig;
};

void test_CTrkScenarioStore::init() {
  dir = std::make_unique<QTemporaryDir>();
  dirConfig = std::make_unique<QTemporaryDir>();
  QVERIFY(dir->isValid() && dirConfig->isValid());
  qlOpts =
      new CAppOpts(false, false, false, dirConfig->filePath("test.conf"), "", "", "", "", CShotOptions::opts_t(), {});
  setMainPath(dir->path());
}

void test_CTrkScenarioStore::cleanup() {
  delete qlOpts;
  qlOpts = nullptr;
}

void test_CTrkScenarioStore::standardIsBuiltIn() {
  const CTrkScenarioStore scenarios;
  QCOMPARE(scenarios.list().size(), 1);
  QCOMPARE(scenarios.get("unknown").id, CTrkScenarioStore::kStandard);
  QCOMPARE(scenarios.get("").id, CTrkScenarioStore::kStandard);
  QVERIFY(!scenarios.isStandardChanged());
  // nothing is written as long as the user saves nothing
  QVERIFY(!QFileInfo::exists(dir->filePath("Scenarios")));

  const CTrkScenario& standard = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  QCOMPARE(standard.rows(), 11);
  QCOMPARE(standard.columns(), 12);
  QVERIFY(standard.isReadoutShown());
  QCOMPARE(standard.unusedParts(), QList<Part>({Part::eSummaryComment, Part::eSurface}));
  QCOMPARE(standard.parts().size(), 9);
  // no gap: every cell is covered
  for (qint32 row = 0; row < standard.rows(); row++) {
    for (qint32 column = 0; column < standard.columns(); column++) {
      QVERIFY2(standard.partAt(row, column) != nullptr, qPrintable(QString("row %1 column %2").arg(row).arg(column)));
    }
  }
  QCOMPARE(standard.partAt(0, 0)->setup, CPlotSetup({{{"ql:ele"}, {"ql:dem"}}}));
  QCOMPARE(standard.partAt(3, 0)->setup, CPlotSetup({{{"ql:speeddist"}}}));
  QCOMPARE(standard.partAt(6, 0)->setup, CPlotSetup({{{"ql:progress"}}, CPlotAxis::Kind::eTime}));
  QCOMPARE(standard.partAt(10, 4)->type, Part::ePoints);
  QCOMPARE(standard.partAt(10, 8)->type, Part::eActivities);
  QCOMPARE(standard.partAt(3, 11)->type, Part::eMap);
  QCOMPARE(standard.partAt(4, 9)->type, Part::eSummary);
  QCOMPARE(standard.partAt(6, 9)->type, Part::eComment);
  QCOMPARE(standard.partAt(9, 9)->type, Part::ePointInfo);
}

void test_CTrkScenarioStore::folderOfMainPath() {
  QCOMPARE(CTrkScenarioStore::folder(), dir->filePath("Scenarios"));
  setMainPath("");
  QCOMPARE(CTrkScenarioStore::folder(), QString());
}

void test_CTrkScenarioStore::otherMainPath() {
  CTrkScenarioStore scenarios;
  scenarios.saveAs("Mine", mapOnly());
  const QTemporaryDir other;
  setMainPath(other.path());
  scenarios.reload();
  QCOMPARE(names(scenarios), QStringList{"Standard"});
  // the files stay in the old folder
  QCOMPARE(files(), QStringList{"Mine.json"});
}

void test_CTrkScenarioStore::folderSetByUser() {
  setMainPath("");
  const QTemporaryDir other;
  CTrkScenarioStore scenarios;
  scenarios.setFolder(other.path());
  QVERIFY(!scenarios.saveAs("Mine", mapOnly()).isEmpty());
  // is used before the one of the main path
  setMainPath(dir->path());
  QCOMPARE(CTrkScenarioStore::folder(), other.path());
  scenarios.reload();
  QCOMPARE(names(scenarios), QStringList({"Standard", "Mine"}));
  QVERIFY(files().isEmpty());
}

void test_CTrkScenarioStore::saveNeedsFolder() {
  setMainPath("");
  CTrkScenarioStore scenarios;
  const QSignalSpy spy(&scenarios, &CTrkScenarioStore::sigChanged);
  QVERIFY(scenarios.saveAs("Mine", mapOnly()).isEmpty());
  QVERIFY(!scenarios.save(CTrkScenarioStore::kStandard, mapOnly()));
  QCOMPARE(scenarios.list().size(), 1);
  QVERIFY(!scenarios.isStandardChanged());
  QCOMPARE(spy.count(), 0);
}

void test_CTrkScenarioStore::missingMainPathIsNotCreated() {
  const QString& missing = dir->filePath("not mounted");
  setMainPath(missing);
  CTrkScenarioStore scenarios;
  QVERIFY(scenarios.saveAs("Mine", mapOnly()).isEmpty());
  QVERIFY(!QFileInfo::exists(missing));
}

void test_CTrkScenarioStore::saveAs() {
  CTrkScenarioStore scenarios;
  const QSignalSpy spy(&scenarios, &CTrkScenarioStore::sigChanged);
  const QString& id = scenarios.saveAs(" Müller/\"x\" ", mapOnly());
  QVERIFY(!id.isEmpty());
  QCOMPARE(spy.count(), 1);
  QCOMPARE(files(), QStringList{"Müller__x_.json"});

  const CTrkScenarioStore read;
  QCOMPARE(read.list().size(), 2);
  QCOMPARE(read.get(id).name, "Müller/\"x\"");
  QCOMPARE(read.get(id).scenario, mapOnly());
}

void test_CTrkScenarioStore::fileNames_data() {
  QTest::addColumn<QString>("name");
  QTest::addColumn<QString>("file");
  QTest::newRow("spaces") << "Two graphs" << "Two graphs.json";
  QTest::newRow("umlauts") << "Höhe & Tempo" << "Höhe & Tempo.json";
  // "Höhe" with the dots as a combining character
  QTest::newRow("decomposed") << QString("Ho") + QChar(0x0308) + "he" << "Höhe.json";
  QTest::newRow("chinese") << "北京" << "北京.json";
  QTest::newRow("forbidden on Windows") << "a<b>c:d\"e/f\\g|h?i*j\tk" << "a_b_c_d_e_f_g_h_i_j_k.json";
  QTest::newRow("path") << "../x" << "_.._x.json";
  QTest::newRow("device of Windows") << "nul" << "_nul.json";
  QTest::newRow("device with suffix") << "COM1.x" << "_COM1.x.json";
  QTest::newRow("no device") << "Console" << "Console.json";
  QTest::newRow("dot at the end") << "Mine." << "Mine..json";
  QTest::newRow("long") << QString(300, 'x') << QString(60, 'x') + ".json";
}

void test_CTrkScenarioStore::fileNames() {
  QFETCH(QString, name);
  QFETCH(QString, file);
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs(name, mapOnly());
  QVERIFY(!id.isEmpty());
  QCOMPARE(files(), QStringList{file});
  QCOMPARE(CTrkScenarioStore().get(id).name, name);
}

void test_CTrkScenarioStore::filesOfSimilarNames() {
  CTrkScenarioStore scenarios;
  const QString& id1 = scenarios.saveAs("a/b", mapOnly());
  const QString& id2 = scenarios.saveAs("A:B", CTrkScenario());
  // one file on Windows
  QCOMPARE(files().size(), 2);
  QVERIFY(files().contains("a_b.json") && files().contains("A_B (2).json"));
  const CTrkScenarioStore read;
  QCOMPARE(read.get(id1).scenario, mapOnly());
  QCOMPARE(read.get(id2).name, "A:B");
}

void test_CTrkScenarioStore::renameRenamesFile() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("mine", mapOnly());
  QVERIFY(scenarios.rename(id, "Höhe"));
  QCOMPARE(files(), QStringList{"Höhe.json"});

  // the same file on Windows: it must not be removed as the old one
  QVERIFY(scenarios.rename(id, "höhe"));
  QCOMPARE(files(), QStringList{"Höhe.json"});

  const CTrkScenarioStore read;
  QCOMPARE(read.get(id).name, "höhe");
  QCOMPARE(read.get(id).scenario, mapOnly());
}

void test_CTrkScenarioStore::folderWithUmlauts() {
  const QString& path = dir->filePath("Wolfgang Thämelt 北京");
  QVERIFY(QDir().mkdir(path));
  CTrkScenarioStore scenarios;
  scenarios.setFolder(path);
  const QString& id = scenarios.saveAs("Höhe", CTrkScenario());
  QVERIFY(scenarios.save(id, mapOnly()));
  QCOMPARE(QDir(path).entryList(QDir::Files), QStringList{"Höhe.json"});
  QCOMPARE(CTrkScenarioStore().get(id).scenario, mapOnly());
  QVERIFY(scenarios.remove(id));
  QVERIFY(QDir(path).isEmpty());
}

void test_CTrkScenarioStore::idIsInTheFile() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", mapOnly());
  QVERIFY(QFile::rename(dir->filePath("Scenarios/Mine.json"), dir->filePath("Scenarios/by hand.json")));
  scenarios.reload();
  QCOMPARE(scenarios.get(id).name, "Mine");
  QVERIFY(scenarios.save(id, CTrkScenario()));
  QCOMPARE(files(), QStringList{"by hand.json"});
}

void test_CTrkScenarioStore::copiedFileIsIgnored() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", CTrkScenario());
  // one is read before the original, the other one after it
  const QStringList copies = {"Mine - Copy.json", "Nine.json"};
  for (const QString& name : copies) {
    QVERIFY(QFile::copy(dir->filePath("Scenarios/Mine.json"), dir->filePath("Scenarios/" + name)));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("copy of another scenario.*" + name));
  }
  scenarios.save(id, mapOnly());
  scenarios.reload();
  QCOMPARE(scenarios.get(id).scenario, mapOnly());
  QCOMPARE(scenarios.get(id).fileName, "Mine.json");
  QCOMPARE(names(scenarios), QStringList({"Standard", "Mine"}));
  QCOMPARE(files().size(), 3);
}

void test_CTrkScenarioStore::nameOnlyOnce() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", mapOnly());
  QVERIFY(scenarios.saveAs("Mine ", mapOnly()).isEmpty());
  QVERIFY(scenarios.saveAs("mine", mapOnly()).isEmpty());
  QVERIFY(scenarios.saveAs("Standard", mapOnly()).isEmpty());
  QVERIFY(scenarios.saveAs("standard", mapOnly()).isEmpty());
  QCOMPARE(scenarios.idOf("MINE"), id);
  QVERIFY(scenarios.saveAs("  ", mapOnly()).isEmpty());
  QCOMPARE(scenarios.idOf("Mine"), id);
  QCOMPARE(scenarios.idOf("foo"), QString());
  QCOMPARE(files().size(), 1);
}

void test_CTrkScenarioStore::save() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", CTrkScenario());
  QVERIFY(scenarios.save(id, mapOnly()));
  QCOMPARE(scenarios.get(id).scenario, mapOnly());
  QCOMPARE(CTrkScenarioStore().get(id).scenario, mapOnly());
  QCOMPARE(CTrkScenarioStore().get(id).name, "Mine");
  QCOMPARE(files().size(), 1);
}

void test_CTrkScenarioStore::saveUnknownId() {
  CTrkScenarioStore scenarios;
  QVERIFY(!scenarios.save("foo", mapOnly()));
  QVERIFY(files().isEmpty());
}

void test_CTrkScenarioStore::rename() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", mapOnly());
  const QString& other = scenarios.saveAs("Other", mapOnly());
  QVERIFY(scenarios.rename(id, " New "));
  QCOMPARE(scenarios.get(id).name, "New");
  QCOMPARE(CTrkScenarioStore().get(id).name, "New");
  QVERIFY(!scenarios.rename(other, "New"));
  QVERIFY(!scenarios.rename(other, "new"));
  QVERIFY(!scenarios.rename(other, ""));
  QCOMPARE(scenarios.get(other).name, "Other");
  QCOMPARE(files().size(), 2);
}

void test_CTrkScenarioStore::remove() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", mapOnly());
  QVERIFY(scenarios.remove(id));
  QCOMPARE(scenarios.get(id).id, CTrkScenarioStore::kStandard);
  QVERIFY(files().isEmpty());
  QVERIFY(!scenarios.remove(id));
}

void test_CTrkScenarioStore::changeAndResetStandard() {
  CTrkScenarioStore scenarios;
  const CTrkScenario before = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  QVERIFY(scenarios.save(CTrkScenarioStore::kStandard, mapOnly()));
  QVERIFY(scenarios.isStandardChanged());
  QCOMPARE(files(), QStringList{"standard.json"});
  QCOMPARE(CTrkScenarioStore().get(CTrkScenarioStore::kStandard).scenario, mapOnly());

  QVERIFY(scenarios.resetStandard());
  QVERIFY(!scenarios.isStandardChanged());
  QCOMPARE(scenarios.get(CTrkScenarioStore::kStandard).scenario, before);
  QVERIFY(files().isEmpty());
  QVERIFY(scenarios.resetStandard());
}

void test_CTrkScenarioStore::standardHasNoOtherName() {
  CTrkScenarioStore scenarios;
  QVERIFY(!scenarios.hasFile(CTrkScenarioStore::kStandard));
  QVERIFY(scenarios.save(CTrkScenarioStore::kStandard, mapOnly()));
  QVERIFY(scenarios.hasFile(CTrkScenarioStore::kStandard));
  QVERIFY(!scenarios.rename(CTrkScenarioStore::kStandard, "Mine"));
  QVERIFY(!scenarios.remove(CTrkScenarioStore::kStandard));
  QCOMPARE(files(), QStringList{"standard.json"});
}

void test_CTrkScenarioStore::sortedByName() {
  CTrkScenarioStore scenarios;
  for (const char* name : {"b", "c", "a"}) {
    QVERIFY(!scenarios.saveAs(name, mapOnly()).isEmpty());
  }
  const QStringList expected = {"Standard", "a", "b", "c"};
  QCOMPARE(names(scenarios), expected);
  QCOMPARE(names(CTrkScenarioStore()), expected);
}

void test_CTrkScenarioStore::invalidFilesAreIgnored_data() {
  QTest::addColumn<QString>("name");
  QTest::addColumn<QByteArray>("content");
  QTest::newRow("empty") << "a.json" << QByteArray();
  QTest::newRow("no JSON") << "a.json" << QByteArray("foo");
  QTest::newRow("no scenario") << "a.json" << QByteArray(R"({"name":"a"})");
  QTest::newRow("no name") << "a.json" << QByteArray(R"({"scenario":{"rows":[1],"columns":[1]}})");
  QTest::newRow("changed standard") << "standard.json" << QByteArray("foo");
}

void test_CTrkScenarioStore::invalidFilesAreIgnored() {
  QFETCH(QString, name);
  QFETCH(QByteArray, content);
  writeFile("good.json", R"({"name":"Good","scenario":{"rows":[1],"columns":[1]}})");
  writeFile("other.txt", "foo");
  writeFile(name, content);
  QTest::ignoreMessage(QtWarningMsg, QRegularExpression("no valid scenario.*" + QRegularExpression::escape(name)));
  const CTrkScenarioStore scenarios;
  QCOMPARE(names(scenarios), QStringList({"Standard", "Good"}));
  QVERIFY(!scenarios.isStandardChanged());
  // it may be repaired by hand
  QCOMPARE(files().size(), 3);
}

void test_CTrkScenarioStore::writeFails() {
  CTrkScenarioStore scenarios;
  const QString& id = scenarios.saveAs("Mine", mapOnly());
  // a file in place of the folder
  QVERIFY(QDir(dir->filePath("Scenarios")).removeRecursively());
  QFile file(dir->filePath("Scenarios"));
  QVERIFY(file.open(QIODevice::WriteOnly));
  QVERIFY(!scenarios.save(id, CTrkScenario()));
  QVERIFY(!scenarios.rename(id, "New"));
  QCOMPARE(scenarios.get(id).scenario, mapOnly());
  QCOMPARE(scenarios.get(id).name, "Mine");
}

QTEST_GUILESS_MAIN(test_CTrkScenarioStore)
#include "test_CTrkScenarioStore.moc"

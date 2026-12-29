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

#include "shoot/CShotSelfTest.h"

#include <qpa/qwindowsysteminterface.h>

#include <QAbstractItemView>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QCursor>
#include <QDateTimeEdit>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHeaderView>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QStyleHints>
#include <QStyleOptionGroupBox>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QTabBar>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <tuple>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "dem/CDemList.h"
#include "gis/CDBItemDelegate.h"
#include "gis/CGisListDB.h"
#include "gis/CGisListWks.h"
#include "gis/CGisWorkspace.h"
#include "gis/CWksItemDelegate.h"
#include "gis/GeoMath.h"
#include "gis/IDBItem.h"
#include "gis/IWksItem.h"
#include "gis/prj/CDiaryTiles.h"
#include "gis/proj_x.h"
#include "gis/search/CGeoSearch.h"
#include "gis/trk/CCombineTrk.h"
#include "gis/trk/CDetailsTrk.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CTableTrk.h"
#include "gis/trk/CTrkReadout.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "gis/trk/surface/CSurface.h"
#include "help/CHelp.h"
#include "help/CHelpBrowser.h"
#include "helpers/CLimit.h"
#include "helpers/CSettings.h"
#include "helpers/CWptIconManager.h"
#include "map/CMapDraw.h"
#include "map/CMapItemDelegate.h"
#include "map/CMapList.h"
#include "map/IMapItem.h"
#include "mouse/CMouseNormal.h"
#include "plot/CPlotController.h"
#include "plot/CPlotLimitsDialog.h"
#include "plot/CPlotTrack.h"
#include "plot/CPlotWidget.h"
#include "poi/CPoiCategory.h"
#include "poi/CPoiFileItem.h"
#include "poi/CPoiList.h"
#include "poi/CPoiPropSetup.h"
#include "poi/IPoiFile.h"
#include "poi/IPoiItem.h"
#include "shoot/CShotAddress.h"
#include "shoot/CShotApplication.h"
#include "shoot/CShotContext.h"
#include "shoot/CShotHandlers.h"
#include "shoot/CShotMarker.h"
#include "shoot/CShotMarks.h"
#include "shoot/CShotPage.h"
#include "shoot/CShotRecorder.h"
#include "shoot/CShotReplay.h"
#include "shoot/CShotStep.h"
#include "shoot/CShotSynth.h"
#include "shoot/CShotWait.h"
#include "shoot/CShotWarnings.h"
#include "shoot/CShotWriter.h"
#include "units/IUnit.h"
#include "widgets/CColorLegend.h"
#include "widgets/CIconGrid.h"

namespace {
qint32 failures = 0;
qint32 cases = 0;

QString compact(const QJsonObject& step) {
  return QString::fromUtf8(QJsonDocument(step).toJson(QJsonDocument::Compact));
}

/** @return @p step without the values that depend on the window */
QString signatureOf(QJsonObject step) {
  for (const char* volatile_ : {"at", "lat", "lon", "x", "held", "icon", "state"}) {
    step.remove(QString::fromLatin1(volatile_));
  }
  // Splitter shares follow the layout, a date step follows the cursor's section.
  if ("scroll" == step.value("do").toString()) {
    step.remove("row");
  }
  const QString& property = step.value("property").toString();
  if ("sizes" == property || "dateTime" == property) {
    step.remove("value");
  }
  return compact(step);
}

void verdict(const QString& name, bool ok, const QString& detail = QString()) {
  cases++;
  failures += ok ? 0 : 1;
  qWarning().noquote() << (ok ? "shoot: PASS" : "shoot: FAIL") << name << (detail.isEmpty() ? "" : "| " + detail);
}

void settle(qint32 ms = 60) { QTest::qWait(ms); }

/** @return the tabs with the maps and the details */
QTabWidget* tabsOf(const CCanvas* canvas) {
  QTabWidget* tabs = nullptr;
  for (QWidget* w = canvas->parentWidget(); nullptr != w && nullptr == tabs; w = w->parentWidget()) {
    tabs = qobject_cast<QTabWidget*>(w);
  }
  return tabs;
}

void closeDetails(const CCanvas* canvas) {
  QTabWidget* tabs = tabsOf(canvas);
  while (nullptr != tabs && tabs->count() > 1) {
    emit tabs->tabCloseRequested(tabs->count() - 1);
    settle(100);
  }
}

/** Counts the menus shown. */
class CMenuCounter : public QObject {
 public:
  qint32 shown = 0;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    if (QEvent::Show == event->type() && nullptr != qobject_cast<QMenu*>(watched)) {
      shown++;
    }
    return QObject::eventFilter(watched, event);
  }
};

/** One case: reset, record the input, compare the steps, reset, replay, compare the state. */
struct case_t {
  QString name;
  QStringList wanted;                    /**< the steps, as signatureOf() spells them */
  std::function<void()> reset = []() {}; /**< restores the starting state */
  std::function<void()> perform;         /**< the input */
  std::function<QString()> state = []() { return QString(); };
  bool replays = true;      /**< false where replaying needs the scenario queue */
  bool closesMenus = false; /**< close exec()'d menus, or the case blocks */
  QString warns;            /**< a warning the recording must give; without one, any `shoot:` warning fails */
  QString expect;           /**< the state the input must give; empty when only the replay's must equal it */
};

struct panel_t {
  QWidget* window = nullptr;
  QDoubleSpinBox* doubleSpin = nullptr;
  QComboBox* editable = nullptr;
  QToolButton* menuButton = nullptr;
  QToolButton* actionMenuButton = nullptr;
  QToolButton* delayedButton = nullptr;
  QMenuBar* bar = nullptr;
  QAction* menuEntry = nullptr;
  QPushButton* button = nullptr;
  QCheckBox* check = nullptr;
  QLineEdit* edit = nullptr;
  QSpinBox* spin = nullptr;
  QComboBox* combo = nullptr;
  QToolButton* tool = nullptr;
  QAction* toolAction = nullptr;
  QPushButton* viaSlot = nullptr;
  QAction* slotAction = nullptr;
  QToolButton* shared1 = nullptr;
  QToolButton* shared2 = nullptr;
  QAction* sharedAction1 = nullptr;
  QAction* sharedAction2 = nullptr;
  QToolButton* lonely = nullptr;
  std::unique_ptr<QAction> lonelyAction; /**< parentless: only the widget it is added to finds it */
  QAction* shortcut = nullptr;
  QPushButton* modal = nullptr;
  QLabel* label = nullptr;
  QLabel* link = nullptr;
  QLabel* menuLabel = nullptr;
  QPushButton* execMenu = nullptr;
  QLineEdit* completed = nullptr;
  QListWidget* longList = nullptr;
  QTabWidget* tabs = nullptr;
  QLineEdit* tabEdit = nullptr;
  QTreeWidget* tree = nullptr;
  QSlider* slider = nullptr;
  QSplitter* splitter = nullptr;
  QDateTimeEdit* date = nullptr;
  QGroupBox* group = nullptr;
  QPlainTextEdit* text = nullptr;
  QDialog* dialog = nullptr;
  QLineEdit* dialogEdit = nullptr;
  QCheckBox* dialogCheck = nullptr;
  QWidget* surfaces = nullptr;
  CPlotWidget* plot = nullptr;
  CPlotController* plotController = nullptr;
  CIconGrid* grid = nullptr;
  QHash<QString, qint32> counts;
};

void fillTabs(panel_t& p) {
  while (p.tabs->count() > 0) {
    QWidget* page = p.tabs->widget(0);
    p.tabs->removeTab(0);
    if (page != p.tabEdit) {
      delete page;
    }
  }
  p.tabs->addTab(p.tabEdit, "one");
  p.tabs->addTab(new QLabel("two"), "two");
  p.tabs->addTab(new QLabel("three"), "three");
  p.tabs->setCurrentIndex(0);
}

void buildPanel(panel_t& p, QWidget* main, CGisItemTrk* trk) {
  p.window = new QWidget(main, Qt::Window);
  p.window->setObjectName("probePanel");
  QGridLayout* grid = new QGridLayout(p.window);
  qint32 row = 0;
  auto add = [&grid, &row](QWidget* w, const QString& name) {
    w->setObjectName(name);
    grid->addWidget(w, row / 2, row % 2);
    row++;
    return w;
  };

  p.button = static_cast<QPushButton*>(add(new QPushButton("button"), "probeButton"));
  QObject::connect(p.button, &QPushButton::clicked, p.window, [&p]() { p.counts["button"]++; });
  p.check = static_cast<QCheckBox*>(add(new QCheckBox("check"), "probeCheck"));
  p.edit = static_cast<QLineEdit*>(add(new QLineEdit, "probeEdit"));
  QObject::connect(p.edit, &QLineEdit::returnPressed, p.window, [&p]() { p.counts["return"]++; });
  QObject::connect(p.edit, &QLineEdit::editingFinished, p.window, [&p]() { p.counts["editFinished"]++; });
  p.spin = static_cast<QSpinBox*>(add(new QSpinBox, "probeSpin"));
  QObject::connect(p.spin, &QSpinBox::editingFinished, p.window, [&p]() { p.counts["spinFinished"]++; });
  p.combo = static_cast<QComboBox*>(add(new QComboBox, "probeCombo"));
  p.combo->addItems({"one", "two", "three"});
  QObject::connect(p.combo, &QComboBox::activated, p.window, [&p]() { p.counts["activated"]++; });
  QObject::connect(p.combo, &QComboBox::textActivated, p.window, [&p]() { p.counts["textActivated"]++; });

  p.tool = static_cast<QToolButton*>(add(new QToolButton, "probeTool"));
  p.toolAction = new QAction("tool", p.tool);
  p.toolAction->setObjectName("probeToolAction");
  p.toolAction->setCheckable(true);
  p.tool->setDefaultAction(p.toolAction);
  QObject::connect(p.toolAction, &QAction::triggered, p.window, [&p]() { p.counts["toolAction"]++; });

  p.viaSlot = static_cast<QPushButton*>(add(new QPushButton("via slot"), "probeViaSlot"));
  p.slotAction = new QAction("slot", p.window);
  p.slotAction->setObjectName("probeSlotAction");
  QObject::connect(p.slotAction, &QAction::triggered, p.window, [&p]() { p.counts["slotAction"]++; });
  QObject::connect(p.viaSlot, &QPushButton::clicked, p.slotAction, &QAction::trigger);

  p.shared1 = static_cast<QToolButton*>(add(new QToolButton, "probeShared1"));
  p.shared2 = static_cast<QToolButton*>(add(new QToolButton, "probeShared2"));
  p.sharedAction1 = new QAction("shared", p.shared1);
  p.sharedAction2 = new QAction("shared", p.shared2);
  for (QAction* action : {p.sharedAction1, p.sharedAction2}) {
    action->setObjectName("probeShared");
  }
  p.shared1->setDefaultAction(p.sharedAction1);
  p.shared2->setDefaultAction(p.sharedAction2);
  QObject::connect(p.sharedAction1, &QAction::triggered, p.window, [&p]() { p.counts["shared1"]++; });
  QObject::connect(p.sharedAction2, &QAction::triggered, p.window, [&p]() { p.counts["shared2"]++; });

  p.lonely = static_cast<QToolButton*>(add(new QToolButton, "probeLonelyButton"));
  p.lonelyAction = std::make_unique<QAction>("lonely");
  p.lonelyAction->setObjectName("probeLonely");
  p.lonely->setDefaultAction(p.lonelyAction.get());
  QObject::connect(p.lonelyAction.get(), &QAction::triggered, p.window, [&p]() { p.counts["lonely"]++; });

  p.shortcut = new QAction("shortcut", p.window);
  p.shortcut->setObjectName("probeShortcut");
  p.shortcut->setShortcut(QKeySequence("Ctrl+J"));
  p.window->addAction(p.shortcut);
  QObject::connect(p.shortcut, &QAction::triggered, p.window, [&p]() { p.counts["shortcut"]++; });

  // Steps inside a modal dialog are recorded before the click that opened it; frame numbers restore the order.
  p.modal = static_cast<QPushButton*>(add(new QPushButton("modal"), "probeModal"));
  QObject::connect(p.modal, &QPushButton::clicked, p.window, [&p]() {
    QDialog dialog(p.window);
    dialog.setObjectName("probeModalDialog");
    QPushButton* ok = new QPushButton("ok", &dialog);
    ok->setObjectName("probeOk");
    QObject::connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    QTimer::singleShot(100, ok, [ok]() {
      CShotSynth::mouse(QTest::MouseClick, ok, Qt::LeftButton, Qt::NoModifier, ok->rect().center());
    });
    dialog.exec();
  });

  p.label = static_cast<QLabel*>(add(new QLabel("label"), "probeLabel"));
  // A link in a label, as the details dialogs and the map's item popups have them.
  p.link = static_cast<QLabel*>(add(new QLabel("<a href='probe'>link</a>"), "probeLink"));
  p.link->setAlignment(Qt::AlignCenter);
  QObject::connect(p.link, &QLabel::linkActivated, p.window, [&p]() { p.counts["link"]++; });
  p.menuLabel = static_cast<QLabel*>(add(new QLabel("context menu"), "probeMenuLabel"));
  p.menuLabel->setContextMenuPolicy(Qt::ActionsContextMenu);
  QAction* contextEntry = new QAction("context entry", p.menuLabel);
  contextEntry->setObjectName("probeContextEntry");
  p.menuLabel->addAction(contextEntry);

  // A menu decided by exec()'s return value, with no slot on the entry, like the waypoint icon and colour menus.
  p.execMenu = static_cast<QPushButton*>(add(new QPushButton("exec menu"), "probeExecMenu"));
  QMenu* execMenu = new QMenu(p.window);
  execMenu->setObjectName("probeExecMenuMenu");
  execMenu->addAction("one")->setObjectName("probeExecOne");
  execMenu->addAction("two")->setObjectName("probeExecTwo");
  QObject::connect(p.execMenu, &QPushButton::clicked, p.window, [&p, execMenu]() {
    if (const QAction* chosen = execMenu->exec(p.execMenu->mapToGlobal(QPoint(0, p.execMenu->height())));
        nullptr != chosen) {
      p.counts["exec:" + chosen->objectName()]++;
    }
  });

  p.completed = static_cast<QLineEdit*>(add(new QLineEdit, "probeCompleted"));
  QCompleter* completer = new QCompleter(QStringList{"alpha", "apple", "avocado"}, p.completed);
  completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
  completer->setFilterMode(Qt::MatchContains);
  p.completed->setCompleter(completer);
  QObject::connect(p.completed, &QLineEdit::returnPressed, p.completed,
                   [edit = p.completed]() { edit->setProperty("returns", edit->property("returns").toInt() + 1); });

  p.longList = static_cast<QListWidget*>(add(new QListWidget, "probeLong"));
  for (qint32 i = 0; i < 200; i++) {
    p.longList->addItem(QString("line %1").arg(i));
  }
  p.longList->setFixedHeight(120);
  p.longList->setSelectionMode(QAbstractItemView::ExtendedSelection);

  p.doubleSpin = static_cast<QDoubleSpinBox*>(add(new QDoubleSpinBox, "probeDoubleSpin"));
  p.doubleSpin->setDecimals(1);
  p.editable = static_cast<QComboBox*>(add(new QComboBox, "probeEditable"));
  p.editable->setEditable(true);
  p.editable->addItems({"alpha", "beta"});
  // Picking an entry closes the menu before the action runs.
  p.menuButton = static_cast<QToolButton*>(add(new QToolButton, "probeMenuButton"));
  p.menuButton->setPopupMode(QToolButton::InstantPopup);
  QMenu* menu = new QMenu(p.menuButton);
  p.menuEntry = menu->addAction("entry");
  p.menuEntry->setObjectName("probeMenuEntry");
  p.menuButton->setMenu(menu);
  QObject::connect(p.menuEntry, &QAction::triggered, p.window, [&p]() { p.counts["menuEntry"]++; });
  // As a toolbar shows an action with a menu, e.g. actionTrackInfo.
  p.actionMenuButton = static_cast<QToolButton*>(add(new QToolButton, "probeActionMenuButton"));
  p.actionMenuButton->setPopupMode(QToolButton::MenuButtonPopup);
  QAction* menuAction = new QAction("action with menu", p.window);
  menuAction->setObjectName("probeMenuAction");
  QMenu* actionMenu = new QMenu(p.window);
  actionMenu->setObjectName("probeActionMenu");
  actionMenu->addAction("entry");
  menuAction->setMenu(actionMenu);
  p.actionMenuButton->setDefaultAction(menuAction);
  p.delayedButton = static_cast<QToolButton*>(add(new QToolButton, "probeDelayedButton"));
  p.delayedButton->setPopupMode(QToolButton::DelayedPopup);
  QMenu* delayedMenu = new QMenu(p.delayedButton);
  delayedMenu->addAction("entry");
  p.delayedButton->setMenu(delayedMenu);

  p.bar = new QMenuBar(p.window);
  p.bar->setObjectName("probeBar");
  grid->setMenuBar(p.bar);
  QMenu* barMenu = p.bar->addMenu("bar menu");
  barMenu->setObjectName("probeBarMenu");
  QMenu* subMenu = barMenu->addMenu("submenu");
  subMenu->setObjectName("probeSubMenu");
  QAction* subEntry = subMenu->addAction("sub entry");
  subEntry->setObjectName("probeSubEntry");
  QObject::connect(subEntry, &QAction::triggered, p.window, [&p]() { p.counts["subEntry"]++; });

  p.tabs = static_cast<QTabWidget*>(add(new QTabWidget, "probeTabs"));
  p.tabs->setTabsClosable(true);
  p.tabEdit = new QLineEdit;
  p.tabEdit->setObjectName("probeTabEdit");
  QObject::connect(p.tabs, &QTabWidget::tabCloseRequested, p.window, [&p](int index) {
    QWidget* page = p.tabs->widget(index);
    p.tabs->removeTab(index);
    if (page != p.tabEdit) {
      page->deleteLater();
    }
  });
  fillTabs(p);

  p.tree = static_cast<QTreeWidget*>(add(new QTreeWidget, "probeTree"));
  p.tree->setHeaderLabels({"name"});
  QTreeWidgetItem* root = new QTreeWidgetItem(p.tree, {"root"});
  new QTreeWidgetItem(root, {"b child"});
  new QTreeWidgetItem(root, {"a child"});
  new QTreeWidgetItem(p.tree, {"zeta"});
  p.tree->setSortingEnabled(true);
  QObject::connect(p.tree, &QTreeWidget::itemClicked, p.window, [&p]() { p.counts["treeClicked"]++; });
  QObject::connect(p.tree, &QTreeWidget::itemDoubleClicked, p.window, [&p]() { p.counts["treeDouble"]++; });

  p.slider = static_cast<QSlider*>(add(new QSlider(Qt::Horizontal), "probeSlider"));
  p.slider->setRange(0, 20);

  p.splitter = static_cast<QSplitter*>(add(new QSplitter(Qt::Horizontal), "probeSplitter"));
  p.splitter->addWidget(new QLabel("left"));
  p.splitter->addWidget(new QLabel("right"));
  p.splitter->setMinimumWidth(200);

  p.date = static_cast<QDateTimeEdit*>(add(new QDateTimeEdit, "probeDate"));
  p.date->setDisplayFormat("yyyy-MM-dd");
  QObject::connect(p.date, &QDateTimeEdit::editingFinished, p.window, [&p]() { p.counts["dateFinished"]++; });

  p.group = static_cast<QGroupBox*>(add(new QGroupBox("group"), "probeGroup"));
  p.group->setCheckable(true);
  p.group->setMinimumHeight(40);

  p.text = static_cast<QPlainTextEdit*>(add(new QPlainTextEdit, "probeText"));
  p.text->setMaximumHeight(50);

  // No overlap: a context menu goes to the topmost window at its position, and offscreen every window is topmost.
  p.window->move(main->geometry().right() + 50, 0);
  p.window->resize(640, 1300);
  p.window->show();
  if (!QTest::qWaitForWindowExposed(p.window)) {
    qWarning() << "shoot: the self test's panel never came up";
  }

  p.dialog = new QDialog(main);
  p.dialog->setObjectName("probeDialog");
  QVBoxLayout* dialogLayout = new QVBoxLayout(p.dialog);
  p.dialogEdit = new QLineEdit;
  p.dialogEdit->setObjectName("probeDialogEdit");
  p.dialogCheck = new QCheckBox("check");
  p.dialogCheck->setObjectName("probeDialogCheck");
  QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  dialogLayout->addWidget(p.dialogEdit);
  dialogLayout->addWidget(p.dialogCheck);
  dialogLayout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, p.dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, p.dialog, &QDialog::reject);
  QObject::connect(p.dialog, &QDialog::accepted, p.window, [&p]() { p.counts["accepted"]++; });
  QObject::connect(p.dialog, &QDialog::rejected, p.window, [&p]() { p.counts["rejected"]++; });

  // The plot and the icon grid need a window of their own for room.
  p.surfaces = new QWidget(main, Qt::Window);
  p.surfaces->setObjectName("probeSurfaces");
  QVBoxLayout* surfaces = new QVBoxLayout(p.surfaces);
  // as the profile window of the map
  p.plot = new CPlotWidget(p.surfaces);
  p.plot->setObjectName("probePlot");
  p.plot->setStyle(CPlotStyle::normal(CMainWindow::self().getMapFont()));
  p.plotController = new CPlotController(*trk, p.plot, "probePlot", p.plot);
  p.plotController->setClickMode(CPlotController::ClickMode::eRange);
  p.plotController->setSetup(CPlotController::profileSetup(), true);
  p.plotController->addTrackActions(true);
  p.plot->setMinimumSize(500, 220);
  surfaces->addWidget(p.plot);
  // As CWptIconSelectWidget: the area's width gives the grid its columns.
  QScrollArea* area = new QScrollArea(p.surfaces);
  area->setObjectName("probeIconArea");
  area->setWidgetResizable(true);
  area->setMinimumHeight(CIconGrid::kVisibleRows * CIconGrid::kTileSize);
  area->setMinimumWidth(CIconGrid::kVisibleCols * CIconGrid::kTileSize);
  p.grid = new CIconGrid(area);
  p.grid->setObjectName("probeIconGrid");
  p.grid->updateIconList(CWptIconManager::self().getWptIcons());
  area->setWidget(p.grid);
  surfaces->addWidget(area);
  QObject::connect(p.grid, &CIconGrid::sigSelectedIcon, p.surfaces,
                   [&p](const QString& name) { p.counts["icon:" + name]++; });
  p.surfaces->move(p.window->geometry().right() + 50, 0);
  p.surfaces->resize(620, 620);
  p.surfaces->show();
  if (!QTest::qWaitForWindowExposed(p.surfaces)) {
    qWarning() << "shoot: the self test's surface window never came up";
  }
  settle(300);
}

QString countsOf(const panel_t& p, const QStringList& names) {
  QStringList values;
  for (const QString& name : names) {
    values << QString("%1=%2").arg(name).arg(p.counts.value(name));
  }
  return values.join(' ');
}

void zeroCounts(panel_t& p) {
  for (auto it = p.counts.begin(); it != p.counts.end(); ++it) {
    it.value() = 0;
  }
}

QRect groupCheckRect(QGroupBox* group) {
  QStyleOptionGroupBox option;
  option.initFrom(group);
  option.text = group->title();
  option.lineWidth = 1;
  option.textAlignment = group->alignment();
  option.subControls = QStyle::SC_GroupBoxFrame | QStyle::SC_GroupBoxCheckBox | QStyle::SC_GroupBoxLabel;
  option.state |= group->isChecked() ? QStyle::State_On : QStyle::State_Off;
  return group->style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxCheckBox, group);
}

QString viewState(CCanvas* canvas) {
  const QJsonObject& view = CShotPage::viewOf(canvas);
  return QString("%1 %2 %3")
      .arg(view["lat"].toDouble(), 0, 'f', 6)
      .arg(view["lon"].toDouble(), 0, 'f', 6)
      .arg(view["zoom"].toInt());
}

/** @return a point on @p canvas with no item near it, off the track's line */
QPoint emptyPlace(CCanvas* canvas) {
  for (qint32 y = canvas->height() - 30; y > 30; y -= 20) {
    for (qint32 x = 20; x < canvas->width() - 20; x += 20) {
      QList<IGisItem*> items;
      CGisWorkspace::self().getItemsByPos(QPointF(x, y), items);
      if (items.isEmpty()) {
        return QPoint(x, y);
      }
    }
  }
  return QPoint(canvas->width() / 2, canvas->height() - 30);
}

/** Click @p w at @p at, warning when another widget is there. */
void click(QWidget* w, const QPoint& at, Qt::MouseButton button = Qt::LeftButton) {
  // A case that clicks where its widget is not would test another widget.
  if (const QString& other = CShotSynth::missed(w, at); !other.isEmpty()) {
    qWarning().noquote() << "shoot: the case clicks" << w->metaObject()->className() << "where" << other << "is";
  }
  CShotSynth::mouse(QTest::MouseClick, w, button, Qt::NoModifier, at);
}

QPoint center(QWidget* w) { return w->rect().center(); }

/** What every group of cases works with; the destructor puts the application back. */
class CHarness {
 public:
  CHarness(CShotContext& ctx, CMainWindow* main, CGisListWks* wks, CCanvas* canvas, CGisItemTrk* trk);
  ~CHarness();

  /** Record @p c, compare its steps, replay them and compare the state; one verdict. */
  void check(const case_t& c);
  /** The map centered between the track points a third and two thirds along, nothing selected. */
  void resetMap() const;
  void resetPlot() const;
  void hover(const QPoint& at) const;

  CShotContext& ctx;
  CMainWindow* const main;
  CGisListWks* const wks;
  CCanvas* const canvas;
  CGisItemTrk* const trk;
  const CTrackData::trkpt_t* first = nullptr;  /**< a third along the track */
  const CTrackData::trkpt_t* second = nullptr; /**< two thirds along the track */
  QPointF middle;                              /**< between them, in radians */
  panel_t p;
  CShotRecorder recorder;
  CMenuCounter menus;
  QTimer menuCloser;
  QTreeWidgetItem* const project;
  const QString projectPath;
  /** Placeholders in the wanted steps, resolved for this run. */
  QHash<QString, QString> names;
};

CHarness::CHarness(CShotContext& ctx, CMainWindow* main, CGisListWks* wks, CCanvas* canvas, CGisItemTrk* trk)
    : ctx(ctx),
      main(main),
      wks(wks),
      canvas(canvas),
      trk(trk),
      p([main, trk]() {
        panel_t built;
        buildPanel(built, main, trk);
        return built;
      }()),
      recorder(ctx, main),
      project(wks->topLevelItem(0)),
      projectPath(CShotAddress::itemPathOf(project)),
      names{{"%TRK%", CShotAddress::itemPathOf(trk)},
            {"%MAP%", CShotAddress::addressOf(main, canvas).value_or(QString())}} {
  const QVector<CTrackData::trkpt_t>& pts = trk->getTrackData().segs.first().pts;
  first = &pts[pts.size() / 3];
  second = &pts[2 * pts.size() / 3];
  middle = QPointF((first->lon + second->lon) / 2, (first->lat + second->lat) / 2) * DEG_TO_RAD;

  qApp->installEventFilter(&menus);
  menuCloser.setInterval(50);
  QObject::connect(&menuCloser, &QTimer::timeout, &menuCloser, []() {
    if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()); nullptr != menu) {
      menu->close();
    }
  });
}

CHarness::~CHarness() {
  qApp->removeEventFilter(&menus);
  resetPlot();
  canvas->resetMouse();
  p.dialog->hide();
  p.surfaces->close();
  p.window->close();
  delete p.surfaces;
  delete p.dialog;
  delete p.window;
}

void CHarness::check(const case_t& c) {
  // Leftover focus would end an edit in the next case.
  while (QWidget* popup = QApplication::activePopupWidget()) {
    popup->close();
  }
  if (QWidget* focus = QApplication::focusWidget(); nullptr != focus) {
    focus->clearFocus();
  }
  c.reset();
  menus.shown = 0;
  settle();
  if (c.closesMenus) {
    menuCloser.start();
  }
  std::optional<CShotWarnings> warnings;
  warnings.emplace();
  recorder.start();
  c.perform();
  settle(120);
  const QJsonArray& actions = recorder.stop();
  const QString warning = warnings->first();
  const bool warned = c.warns.isEmpty() ? warning.isEmpty() : warnings->contains(c.warns);
  warnings.reset();
  menuCloser.stop();
  const QString recorded = c.state();

  QList<QJsonObject> steps;
  QJsonObject view;
  for (const QJsonValue& value : actions) {
    const QJsonObject& step = value.toObject();
    const QString& verb = step["do"].toString();
    if ("view" == verb) {
      view = step;
    } else if ("layout" != verb) {
      steps << step;
    }
  }
  QStringList got;
  QStringList full;
  for (const QJsonObject& step : std::as_const(steps)) {
    got << signatureOf(step);
    full << compact(step);
  }
  qDebug().noquote() << "shoot: case" << c.name << "recorded" << full.join(" ");
  QStringList wanted = c.wanted;
  for (QString& spelled : wanted) {
    for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
      spelled.replace(it.key(), it.value());
    }
  }
  if (got != wanted) {
    verdict(c.name, false,
            QString("wanted: %1 | got: %2")
                .arg(wanted.isEmpty() ? "(nothing)" : wanted.join(" "), got.isEmpty() ? "(nothing)" : got.join(" ")));
    return;
  }
  if (!warned) {
    verdict(c.name, false, c.warns.isEmpty() ? "it warned: " + warning : "no warning says: " + c.warns);
    return;
  }
  if (!c.expect.isEmpty() && recorded != c.expect) {
    verdict(c.name, false, QString("the input gave '%1', wanted '%2'").arg(recorded, c.expect));
    return;
  }
  if (!c.replays) {
    verdict(c.name, true);
    return;
  }

  if (QWidget* focus = QApplication::focusWidget(); nullptr != focus) {
    focus->clearFocus();
  }
  c.reset();
  menus.shown = 0;
  settle();
  if (!view.isEmpty() && !CShotPage::applyView(canvas, view)) {
    verdict(c.name, false, "the recording's start view could not be applied");
    return;
  }
  if (c.closesMenus) {
    menuCloser.start();
  }
  const qint32 replayFailures = CShotReplay::perform(main, steps);
  settle(120);
  menuCloser.stop();
  const QString replayed = c.state();
  verdict(
      c.name, 0 == replayFailures && replayed == recorded,
      (0 == replayFailures && replayed == recorded)
          ? QString()
          : QString("recorded '%1', replayed '%2', %3 replay failure(s)").arg(recorded, replayed).arg(replayFailures));
}

void CHarness::resetMap() const {
  CGisWorkspace::self().slotWksItemSelectionReset();
  canvas->resetMouse();
  QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  canvas->moveTo(middle);
  QTest::qWait(300);
}

void CHarness::resetPlot() const {
  canvas->resetMouse();
  QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  p.plotController->slotStopRange();
  p.plot->resetZoom();
  QTest::qWait(200);
}

void CHarness::hover(const QPoint& at) const {
  CShotSynth::move(canvas, at);
  // A hover focuses an item at the next paint, not at the move.
  QTest::qWait(250);
}

/** Qt's controls. */
void checkQtControls(CHarness& h) {
  CShotContext& ctx = h.ctx;
  CMainWindow* main = h.main;
  panel_t& p = h.p;
  CShotRecorder& recorder = h.recorder;
  CMenuCounter& menus = h.menus;
  const auto check = [&h](const case_t& c) { h.check(c); };

  check({"a button is a click",
         {R"({"do":"click","widget":"probeButton"})"},
         [&p]() { zeroCounts(p); },
         [&]() { click(p.button, center(p.button)); },
         [&p]() { return countsOf(p, {"button"}); }});

  check({"a check box is a click that says the state it left",
         {R"({"checked":true,"do":"click","widget":"probeCheck"})"},
         [&p]() { p.check->setChecked(false); },
         // A check box is clickable only on its box and text.
         [&]() { click(p.check, QPoint(8, p.check->height() / 2)); },
         [&p]() { return QString::number(p.check->isChecked()); }});

  check({"typing is one step with the final text",
         {R"({"do":"key","text":"hello","widget":"probeEdit"})"},
         [&p]() { p.edit->clear(); },
         [&p]() { CShotSynth::type(p.edit, "hello"); },
         [&p]() { return p.edit->text(); }});

  check({"Enter ends typing and is part of it",
         {R"({"do":"key","enter":true,"text":"world","widget":"probeEdit"})"},
         [&p]() {
           p.edit->clear();
           zeroCounts(p);
         },
         [&p]() {
           CShotSynth::type(p.edit, "world");
           CShotSynth::key(p.edit, Qt::Key_Return);
         },
         [&p]() { return p.edit->text() + " " + countsOf(p, {"return", "editFinished"}); }});

  check({"typing ended by a click elsewhere ends it there",
         {R"({"do":"key","text":"abc","widget":"probeEdit"})", R"({"do":"endedit","widget":"probeEdit"})",
          R"({"do":"click","widget":"probeButton"})"},
         [&p]() {
           p.edit->clear();
           zeroCounts(p);
         },
         [&]() {
           CShotSynth::type(p.edit, "abc");
           click(p.button, center(p.button));
         },
         [&p]() { return p.edit->text() + " " + countsOf(p, {"editFinished", "button"}); }});

  check({"a spin box typed into is its text",
         {R"({"do":"key","text":"7","widget":"probeSpin"})"},
         [&p]() { p.spin->clear(); },
         [&p]() { CShotSynth::type(p.spin, "7"); },
         [&p]() { return QString::number(p.spin->value()); }});

  check({"a spin box stepped with the up key is its text",
         {R"({"do":"key","text":"1","widget":"probeSpin"})"},
         [&p]() { p.spin->setValue(0); },
         [&p]() { CShotSynth::key(p.spin, Qt::Key_Up); },
         [&p]() { return QString::number(p.spin->value()); }});

  check({"a spin box stepped with its up button is its text",
         {R"({"do":"key","text":"1","widget":"probeSpin"})"},
         [&p]() { p.spin->setValue(0); },
         [&]() { click(p.spin, QPoint(p.spin->width() - 6, 4)); },
         [&p]() { return QString::number(p.spin->value()); }});

  check({"a spin box left with Tab ends its editing",
         {R"({"do":"key","text":"5","widget":"probeSpin"})", R"({"do":"endedit","widget":"probeSpin"})"},
         [&p]() {
           p.spin->clear();
           zeroCounts(p);
         },
         [&p]() {
           CShotSynth::type(p.spin, "5");
           CShotSynth::key(p.spin, Qt::Key_Tab);
         },
         [&p]() { return QString::number(p.spin->value()) + " " + countsOf(p, {"spinFinished"}); }});

  check({"a combo box chosen with the keyboard",
         {R"({"do":"set","property":"currentIndex","text":"two","value":1,"widget":"probeCombo"})"},
         [&p]() {
           p.combo->setCurrentIndex(0);
           zeroCounts(p);
         },
         [&p]() { CShotSynth::key(p.combo, Qt::Key_Down); },
         [&p]() {
           return QString::number(p.combo->currentIndex()) + " " + countsOf(p, {"activated", "textActivated"});
         }});

  check({"a combo box chosen in its popup",
         {R"({"do":"set","property":"currentIndex","text":"three","value":2,"widget":"probeCombo"})"},
         [&p]() {
           p.combo->setCurrentIndex(0);
           zeroCounts(p);
         },
         [&]() {
           click(p.combo, center(p.combo));
           // The popup ignores a release within its block timer.
           settle(500);
           QWidget* popup = QApplication::activePopupWidget();
           QAbstractItemView* view = (nullptr == popup) ? nullptr : popup->findChild<QAbstractItemView*>();
           if (nullptr != view) {
             click(view->viewport(), view->visualRect(view->model()->index(2, 0)).center());
           }
         },
         [&p]() {
           return QString::number(p.combo->currentIndex()) + " " + countsOf(p, {"activated", "textActivated"});
         }});

  check({"a checkable action from its tool button says the state it left",
         {R"({"action":"probeToolAction","checked":true,"do":"trigger"})"},
         [&p]() {
           p.toolAction->setChecked(false);
           zeroCounts(p);
         },
         [&]() { click(p.tool, center(p.tool)); },
         [&p]() { return QString::number(p.toolAction->isChecked()) + " " + countsOf(p, {"toolAction"}); }});

  check({"an action a slot triggers is the click that ran the slot",
         {R"({"do":"click","widget":"probeViaSlot"})"},
         [&p]() { zeroCounts(p); },
         [&]() { click(p.viaSlot, center(p.viaSlot)); },
         [&p]() { return countsOf(p, {"slotAction"}); }});

  check({"an action whose name is not unique names the widget it is in",
         {R"({"action":"probeShared","do":"trigger","widget":"probeShared2"})"},
         [&p]() { zeroCounts(p); },
         [&]() { click(p.shared2, center(p.shared2)); },
         [&p]() { return countsOf(p, {"shared1", "shared2"}); }});

  check({"an action with no parent is found through the widget it was added to",
         {R"({"action":"probeLonely","do":"trigger","widget":"probeLonelyButton"})"},
         [&p]() { zeroCounts(p); },
         [&]() { click(p.lonely, center(p.lonely)); },
         [&p]() { return countsOf(p, {"lonely"}); }});

  check({"a shortcut is its action, not its key",
         {R"({"action":"probeShortcut","do":"trigger"})"},
         [&p]() { zeroCounts(p); },
         [&p]() { CShotSynth::key(p.edit, Qt::Key_J, Qt::ControlModifier); },
         [&p]() { return countsOf(p, {"shortcut"}); }});

  check({.name = "a modal dialog: the click that opened it comes before what was done in it",
         .wanted = {R"({"do":"click","widget":"probeModal"})", R"({"do":"click","widget":"probeOk"})"},
         .perform = [&]() { click(p.modal, center(p.modal)); },
         .replays = false});

  check({.name = "a click on a label no handler covers is a click there",
         .wanted = {R"({"button":"left","do":"mouseclick","widget":"probeLabel"})"},
         .perform = [&]() { click(p.label, center(p.label)); }});

  check({.name = "a click on a label's link opens it",
         .wanted = {R"({"button":"left","do":"mouseclick","widget":"probeLink"})"},
         .reset = [&p]() { zeroCounts(p); },
         .perform = [&]() { click(p.link, center(p.link)); },
         .state = [&p]() { return countsOf(p, {"link"}); },
         .expect = "link=1"});

  check({.name = "a double click on a label is one step",
         .wanted = {R"({"button":"left","do":"mousedclick","widget":"probeLabel"})"},
         .perform = [&]() {
           CShotSynth::mouse(QTest::MouseDClick, p.label, Qt::LeftButton, Qt::NoModifier, center(p.label));
         }});

  check({.name = "a drag on a label is no step and says so",
         .perform =
             [&]() {
               const QPoint& from = center(p.label) - QPoint(20, 0);
               CShotSynth::mouse(QTest::MousePress, p.label, Qt::LeftButton, Qt::NoModifier, from);
               CShotSynth::move(p.label, from + QPoint(20, 0));
               CShotSynth::move(p.label, from + QPoint(40, 0));
               CShotSynth::mouse(QTest::MouseRelease, p.label, Qt::LeftButton, Qt::NoModifier, from + QPoint(40, 0));
             },
         .replays = false,
         .warns = "dragging on a QLabel is not recorded"});

  check({.name = "Ctrl adds a row to the selection",
         .wanted = {R"({"do":"select","row":"1:0","widget":"probeLong"})",
                    R"({"do":"select","mods":["ctrl"],"row":"3:0","widget":"probeLong"})"},
         .reset =
             [&p]() {
               p.longList->scrollToTop();
               p.longList->clearSelection();
               p.longList->setCurrentRow(0, QItemSelectionModel::NoUpdate);
             },
         .perform =
             [&]() {
               click(p.longList->viewport(), p.longList->visualItemRect(p.longList->item(1)).center());
               CShotSynth::mouse(QTest::MouseClick, p.longList->viewport(), Qt::LeftButton, Qt::ControlModifier,
                                 p.longList->visualItemRect(p.longList->item(3)).center());
             },
         .state =
             [&p]() {
               QStringList rows;
               for (const QListWidgetItem* item : p.longList->selectedItems()) {
                 rows << QString::number(p.longList->row(item));
               }
               rows.sort();
               return rows.join(' ');
             },
         .expect = "1 3"});

  check({"a context menu request no menu answers is no step",
         {},
         []() {},
         [&]() { click(p.label, center(p.label), Qt::RightButton); },
         [&menus]() { return QString::number(menus.shown); }});

  check({"a right click on a tab switches nothing",
         {},
         [&p]() { fillTabs(p); },
         [&]() { click(p.tabs->tabBar(), p.tabs->tabBar()->tabRect(2).center(), Qt::RightButton); },
         [&p]() { return QString::number(p.tabs->currentIndex()); }});

  check({"Ctrl+Tab in a tab's page switches the tab",
         {R"({"do":"set","property":"currentIndex","value":1,"widget":"probeTabs/QTabBar#0"})"},
         [&p]() { fillTabs(p); },
         [&p]() { CShotSynth::key(p.tabEdit, Qt::Key_Tab, Qt::ControlModifier); },
         [&p]() { return QString::number(p.tabs->currentIndex()); }});

  // In a page, like a link in a project's details that opens a track's tab.
  check({"a tab the application switches to after a click in a page is no step",
         {R"({"do":"click","widget":"probeTabOpener"})"},
         [&p]() {
           fillTabs(p);
           QPushButton* opener = new QPushButton("open three", p.tabs->widget(1));
           opener->setObjectName("probeTabOpener");
           QObject::connect(opener, &QPushButton::clicked, p.tabs, [&p]() { p.tabs->setCurrentIndex(2); });
           p.tabs->setCurrentIndex(1);
           opener->show();
         },
         [&]() {
           QPushButton* opener = p.tabs->findChild<QPushButton*>("probeTabOpener");
           click(opener, center(opener));
         },
         [&p]() { return QString::number(p.tabs->currentIndex()); }});

  check({"closing a tab is one step, the switch it causes is none",
         {R"({"do":"close","index":0,"widget":"probeTabs/QTabBar#0"})"},
         [&p]() {
           fillTabs(p);
           p.tabs->setCurrentIndex(1);
         },
         [&]() {
           QTabBar* bar = p.tabs->tabBar();
           QWidget* close = bar->tabButton(0, QTabBar::RightSide);
           if (nullptr == close) {
             close = bar->tabButton(0, QTabBar::LeftSide);
           }
           if (nullptr != close) {
             click(close, center(close));
           }
         },
         [&p]() { return QString("%1 %2").arg(p.tabs->count()).arg(p.tabs->tabText(p.tabs->currentIndex())); }});

  check({.name = "a header click sorts",
         .wanted = {R"({"do":"click","section":0,"widget":"probeTree/QHeaderView#0"})"},
         .reset = [&p]() { p.tree->sortByColumn(0, Qt::AscendingOrder); },
         .perform =
             [&]() {
               QHeaderView* header = p.tree->header();
               click(header->viewport(), QPoint(header->sectionViewportPosition(0) + 10, header->height() / 2));
             },
         .state = [&p]() { return QString::number(int(p.tree->header()->sortIndicatorOrder())); },
         .expect = QString::number(int(Qt::DescendingOrder))});

  check({"a double click on a row is one step, and expands it",
         {R"({"do":"dclick","row":"0:0","widget":"probeTree"})", R"({"do":"expand","row":"0:0","widget":"probeTree"})"},
         [&p]() {
           p.tree->collapseAll();
           p.tree->sortByColumn(0, Qt::AscendingOrder);
           zeroCounts(p);
         },
         [&]() {
           const QRect& rect = p.tree->visualItemRect(p.tree->topLevelItem(0));
           CShotSynth::mouse(QTest::MouseDClick, p.tree->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
         },
         [&p]() {
           return QString::number(p.tree->topLevelItem(0)->isExpanded()) + " " +
                  countsOf(p, {"treeClicked", "treeDouble"});
         }});

  check({"a slider moved with the keys is one value",
         {R"({"do":"set","property":"value","value":3,"widget":"probeSlider"})"},
         [&p]() { p.slider->setValue(0); },
         [&p]() {
           for (qint32 i = 0; i < 3; i++) {
             CShotSynth::key(p.slider, Qt::Key_Right);
           }
         },
         [&p]() { return QString::number(p.slider->value()); }});

  check({"a splitter dragged is the shares it was left at",
         {R"({"do":"set","property":"sizes","widget":"probeSplitter"})"},
         [&p]() {
           const qint32 half = p.splitter->width() / 2;
           p.splitter->setSizes({half, half});
         },
         [&]() {
           QWidget* handle = p.splitter->handle(1);
           const QPoint& at = center(handle);
           CShotSynth::mouse(QTest::MousePress, handle, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::move(handle, at + QPoint(20, 0));
           CShotSynth::move(handle, at + QPoint(40, 0));
           CShotSynth::mouse(QTest::MouseRelease, handle, Qt::LeftButton, Qt::NoModifier, at + QPoint(40, 0));
         },
         [&p]() {
           const QList<int>& sizes = p.splitter->sizes();
           return QString("%1 %2").arg(sizes.value(0)).arg(sizes.value(1));
         }});

  check({"a date stepped with a key is its value, and ends with the click that leaves it",
         {R"({"do":"set","property":"dateTime","widget":"probeDate"})", R"({"do":"endedit","widget":"probeDate"})",
          R"({"do":"click","widget":"probeButton"})"},
         [&p]() {
           p.date->setDateTime(QDateTime(QDate(2026, 1, 1), QTime(0, 0)));
           zeroCounts(p);
         },
         [&]() {
           CShotSynth::key(p.date, Qt::Key_Up);
           click(p.button, center(p.button));
         },
         [&p]() { return p.date->dateTime().toString(Qt::ISODate) + " " + countsOf(p, {"dateFinished", "button"}); }});

  check({"a checkable group box clicked on its check box",
         {R"({"checked":false,"do":"click","widget":"probeGroup"})"},
         [&p]() { p.group->setChecked(true); },
         [&]() { click(p.group, groupCheckRect(p.group).center()); },
         [&p]() { return QString::number(p.group->isChecked()); }});

  check({"typing into a widget no handler covers is its key presses",
         {R"({"do":"keypress","key":"A","text":"a","widget":"probeText"})",
          R"({"do":"keypress","key":"B","text":"b","widget":"probeText"})"},
         [&p]() { p.text->clear(); },
         [&p]() { CShotSynth::type(p.text, "ab"); },
         [&p]() { return p.text->toPlainText(); }});

  auto showDialog = [&p]() {
    p.dialogEdit->clear();
    p.dialogCheck->setChecked(false);
    zeroCounts(p);
    p.dialog->move(p.window->geometry().left(), p.window->geometry().bottom() + 50);
    p.dialog->show();
    if (!QTest::qWaitForWindowExposed(p.dialog)) {
      qWarning() << "shoot: the self test's dialog never came up";
    }
  };

  check(
      {.name = "Enter in a dialog's line edit is one typing step, and accepts through the default button",
       .wanted = {R"({"do":"key","enter":true,"text":"x","widget":"probeDialogEdit"})"},
       .reset = showDialog,
       .perform =
           [&p]() {
             CShotSynth::type(p.dialogEdit, "x");
             CShotSynth::key(p.dialogEdit, Qt::Key_Return);
           },
       .state = [&p]() { return countsOf(p, {"accepted", "rejected"}) + " " + QString::number(p.dialog->isVisible()); },
       .expect = "accepted=1 rejected=0 0"});

  check({"Escape in a dialog is a key press",
         {R"({"do":"keypress","key":"Esc","widget":"probeDialogEdit"})"},
         showDialog,
         [&p]() { CShotSynth::key(p.dialogEdit, Qt::Key_Escape); },
         [&p]() { return countsOf(p, {"accepted", "rejected"}) + " " + QString::number(p.dialog->isVisible()); }});

  check({"Return on a dialog's check box is a key press",
         {R"({"do":"keypress","key":"Return","widget":"probeDialogCheck"})"},
         showDialog,
         [&p]() { CShotSynth::key(p.dialogCheck, Qt::Key_Return); },
         [&p]() { return countsOf(p, {"accepted", "rejected"}) + " " + QString::number(p.dialog->isVisible()); }});

  check({"a double spin box typed into is its text",
         {R"({"do":"key","text":"2.5","widget":"probeDoubleSpin"})"},
         [&p]() { p.doubleSpin->clear(); },
         [&p]() { CShotSynth::type(p.doubleSpin, "2.5"); },
         [&p]() { return QString::number(p.doubleSpin->value()); }});

  check({"typing into an editable combo box is its text",
         {R"({"do":"key","text":"gamma","widget":"probeEditable"})"},
         [&p]() { p.editable->setEditText(QString()); },
         [&p]() { CShotSynth::type(p.editable, "gamma"); },
         [&p]() { return p.editable->currentText(); }});

  check({"an entry picked in a tool button's menu is the menu opened and the action",
         {R"({"do":"openmenu","widget":"probeMenuButton"})", R"({"action":"probeMenuEntry","do":"trigger"})"},
         [&p]() { zeroCounts(p); },
         [&]() {
           // Qt < 6.12 exec()s an instant popup from the press, Qt 6.12 popup()s it: the timer fires in either loop.
           QTimer::singleShot(300, p.window, [&p]() {
             QMenu* menu = p.menuButton->menu();
             if (menu->isVisible()) {
               CShotSynth::mouse(QTest::MouseClick, menu, Qt::LeftButton, Qt::NoModifier,
                                 menu->actionGeometry(p.menuEntry).center());
             }
           });
           click(p.menuButton, center(p.menuButton));
           settle(400);
         },
         [&p]() { return countsOf(p, {"menuEntry"}) + " " + QString::number(p.menuButton->menu()->isVisible()); }});

  check({.name = "a context menu on a widget with no rows is a place in it",
         .wanted = {R"({"do":"menu","widget":"probeEdit"})"},
         .perform = [&]() { click(p.edit, center(p.edit), Qt::RightButton); },
         .state = [&menus]() { return QString::number(menus.shown); },
         .closesMenus = true});

  check({"a menu a tool button opens and Escape closes is opened again by the replay",
         {R"({"do":"openmenu","widget":"probeMenuButton"})",
          R"({"do":"keypress","key":"Esc","widget":"probeMenuButton/QMenu#0"})"},
         []() {},
         [&]() {
           QTimer::singleShot(300, p.window, [&p]() {
             if (QMenu* menu = p.menuButton->menu(); menu->isVisible()) {
               QTest::keyClick(menu->windowHandle(), Qt::Key_Escape);
             }
           });
           click(p.menuButton, center(p.menuButton));
           settle(200);
         },
         [&menus]() { return QString::number(menus.shown); }});

  // xcb and Wayland queue the context menu before the menu key itself (qxcbkeyboard.cpp).
  auto escapeMenu = [](QWidget* at, qint32 after = 300) {
    QTimer::singleShot(after, at, []() {
      if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()); nullptr != menu) {
        QTest::keyClick(menu->windowHandle(), Qt::Key_Escape);
      }
    });
  };

  check({"a menu an action's tool button opens on its arrow is the action's",
         {R"({"action":"probeMenuAction","do":"openmenu"})",
          R"({"do":"keypress","key":"Esc","widget":"probeActionMenu"})"},
         []() {},
         [&]() {
           QStyleOptionToolButton option;
           option.initFrom(p.actionMenuButton);
           option.subControls = QStyle::SC_All;
           option.features = QStyleOptionToolButton::MenuButtonPopup | QStyleOptionToolButton::HasMenu;
           const QRect& arrow = p.actionMenuButton->style()->subControlRect(
               QStyle::CC_ToolButton, &option, QStyle::SC_ToolButtonMenu, p.actionMenuButton);
           escapeMenu(p.window);
           click(p.actionMenuButton, arrow.center());
           settle(200);
         },
         [&menus]() { return QString::number(menus.shown); }});

  check({"a menu a tool button opens after the press is held is opened again by the replay",
         {R"({"do":"openmenu","widget":"probeDelayedButton"})",
          R"({"do":"keypress","key":"Esc","widget":"probeDelayedButton/QMenu#0"})"},
         []() {},
         [&]() {
           escapeMenu(p.window, p.delayedButton->style()->styleHint(QStyle::SH_ToolButton_PopupDelay) + 300);
           CShotSynth::mouse(QTest::MousePress, p.delayedButton, Qt::LeftButton, Qt::NoModifier,
                             center(p.delayedButton));
           QTest::qWait(p.delayedButton->style()->styleHint(QStyle::SH_ToolButton_PopupDelay) + 600);
           CShotSynth::mouse(QTest::MouseRelease, p.delayedButton, Qt::LeftButton, Qt::NoModifier,
                             center(p.delayedButton));
           settle(200);
         },
         [&menus]() { return QString::number(menus.shown); }});

  check({"a menu bar's menu, a submenu of it and an entry in that are each a step",
         {R"({"do":"openmenu","menu":"probeBarMenu","widget":"probeBar"})",
          R"({"do":"openmenu","menu":"probeSubMenu"})", R"({"action":"probeSubEntry","do":"trigger"})"},
         [&p]() { zeroCounts(p); },
         [&]() {
           QMenu* barMenu = p.window->findChild<QMenu*>("probeBarMenu");
           QMenu* subMenu = p.window->findChild<QMenu*>("probeSubMenu");
           click(p.bar, p.bar->actionGeometry(barMenu->menuAction()).center());
           settle(300);
           if (!barMenu->isVisible()) {
             return;
           }
           CShotSynth::arrive(barMenu, barMenu->actionGeometry(subMenu->menuAction()).center());
           QTest::qWait(barMenu->style()->styleHint(QStyle::SH_Menu_SubMenuPopupDelay, nullptr, barMenu) + 600);
           if (!subMenu->isVisible()) {
             return;
           }
           const QPoint& entry = subMenu->actionGeometry(subMenu->actions().first()).center();
           CShotSynth::arrive(subMenu, entry);
           CShotSynth::mouse(QTest::MouseClick, subMenu, Qt::LeftButton, Qt::NoModifier, entry);
           settle(300);
         },
         [&p]() {
           return countsOf(p, {"subEntry"}) + " " + QString::number(nullptr != QApplication::activePopupWidget());
         }});

  check({.name = "the menu key is the menu it opens",
         .wanted = {R"({"do":"menu","widget":"probeEdit"})"},
         .perform =
             [&]() {
               CShotSynth::focus(p.edit);
               QWindow* window = p.window->windowHandle();
               const QPoint& pos = p.edit->mapTo(p.window, center(p.edit));
               QWindowSystemInterface::handleContextMenuEvent(window, false, pos, window->mapToGlobal(pos),
                                                              Qt::NoModifier);
               QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyPress, Qt::Key_Menu, Qt::NoModifier);
               QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyRelease, Qt::Key_Menu, Qt::NoModifier);
               settle(200);
             },
         .state = [&menus]() { return QString::number(menus.shown); },
         .closesMenus = true});

  check({"a completion picked with the keys is the text it ends with",
         {R"({"do":"key","enter":true,"text":"alpha","widget":"probeCompleted"})"},
         [&p]() {
           p.completed->clear();
           p.completed->setProperty("returns", 0);
         },
         [&]() {
           CShotSynth::type(p.completed, "a");
           settle(200);
           if (QAbstractItemView* popup = p.completed->completer()->popup(); popup->isVisible()) {
             QTest::keyClick(popup->windowHandle(), Qt::Key_Down);
             QTest::keyClick(popup->windowHandle(), Qt::Key_Return);
           }
           settle(200);
         },
         [&p]() {
           return p.completed->text() + " " + QString::number(p.completed->completer()->popup()->isVisible()) +
                  " returns " + QString::number(p.completed->property("returns").toInt());
         }});

  {
    auto* doomed = new CShotRecorder(ctx);
    doomed->start();
    delete doomed;
    // A listener left behind calls into the deleted recorder.
    const bool left = CShotApplication::hasListener();
    if (!left) {
      click(p.button, center(p.button));
      settle();
    }
    verdict("a recorder destroyed while recording leaves nothing behind", !left);
  }

  // As CProjectFilterItem::showLineEdit(): created on the tree, then put into a row, replaced when shown again.
  auto showFilter = [&p]() {
    QTreeWidgetItem* row = nullptr;
    for (qint32 i = 0; i < p.tree->topLevelItemCount(); i++) {
      if ("zz filter" == p.tree->topLevelItem(i)->text(0)) {
        row = p.tree->topLevelItem(i);
      }
    }
    if (nullptr == row) {
      row = new QTreeWidgetItem(p.tree, {"zz filter"});
    }
    if (QWidget* old = p.tree->itemWidget(row, 0); nullptr != old) {
      old->setObjectName(QString());
      old->deleteLater();
    }
    QLineEdit* filter = new QLineEdit(p.tree);
    filter->setObjectName("probeFilter");
    p.tree->setItemWidget(row, 0, filter);
    return filter;
  };

  check({"typing into a filter box put into a row is typing, not a cell editor",
         {R"({"do":"key","text":"abc","widget":"probeFilter"})"},
         [&showFilter]() {
           showFilter();
           settle(100);
         },
         [&]() {
           QLineEdit* filter = showFilter();
           settle(100);
           CShotSynth::type(filter, "abc");
         },
         [&p]() {
           const QLineEdit* filter = p.tree->findChild<QLineEdit*>("probeFilter");
           return (nullptr == filter) ? QString("no filter") : filter->text();
         }});

  check({"an entry picked in a menu decided by exec()'s return value",
         {R"({"do":"click","widget":"probeExecMenu"})", R"({"action":"probeExecTwo","do":"trigger"})"},
         [&p]() { zeroCounts(p); },
         [&]() {
           QTimer::singleShot(200, p.window, [&p]() {
             QMenu* menu = p.window->findChild<QMenu*>("probeExecMenuMenu");
             const QAction* two = p.window->findChild<QAction*>("probeExecTwo");
             if (nullptr != menu && menu->isVisible()) {
               CShotSynth::mouse(QTest::MouseClick, menu, Qt::LeftButton, Qt::NoModifier,
                                 menu->actionGeometry(const_cast<QAction*>(two)).center());
             }
           });
           click(p.execMenu, center(p.execMenu));
           settle(300);
         },
         [&p]() { return countsOf(p, {"exec:probeExecOne", "exec:probeExecTwo"}); }});

  check({"a completion picked from a line edit's completer is its text",
         {R"({"do":"key","text":"apple","widget":"probeCompleted"})"},
         [&p]() { p.completed->clear(); },
         [&]() {
           CShotSynth::type(p.completed, "a");
           settle(200);
           QAbstractItemView* popup = p.completed->completer()->popup();
           if (popup->isVisible()) {
             for (qint32 i = 0; i < popup->model()->rowCount(); i++) {
               const QModelIndex& index = popup->model()->index(i, 0);
               if ("apple" == index.data().toString()) {
                 click(popup->viewport(), popup->visualRect(index).center());
               }
             }
           }
           settle(200);
         },
         [&p]() { return p.completed->text(); }});

  check({"a list scrolled with the wheel is the row it shows at the top",
         {R"({"do":"scroll","widget":"probeLong"})"},
         [&p]() { p.longList->scrollToTop(); },
         [&]() {
           const QPoint& at = center(p.longList->viewport());
           CShotSynth::move(p.longList->viewport(), at);
           CShotSynth::wheel(p.longList->viewport(), at, QPoint(0, -120), Qt::NoModifier);
           CShotSynth::wheel(p.longList->viewport(), at, QPoint(0, -120), Qt::NoModifier);
           settle(200);
         },
         [&p]() { return p.longList->indexAt(QPoint(1, 1)).data().toString(); }});

  {
    const std::optional<QString>& address = recorder.address(main);
    const bool named = address.has_value() && address->isEmpty() &&
                       CShotHandlers::resolve(main, QJsonObject{{"widget", *address}}) == main;
    verdict("the main window is named by the empty address, and found by it", named);
  }

  check({"Space on a check box is its click, not a key press as well",
         {R"({"checked":true,"do":"click","widget":"probeCheck"})"},
         [&p]() { p.check->setChecked(false); },
         [&p]() { CShotSynth::key(p.check, Qt::Key_Space); },
         [&p]() { return QString::number(p.check->isChecked()); }});

  check({"Space held on a button while the pointer moves is its click alone",
         {R"({"do":"click","widget":"probeButton"})"},
         [&p]() { zeroCounts(p); },
         [&]() {
           CShotSynth::focus(p.button);
           QWindow* window = p.button->window()->windowHandle();
           QTest::keyPress(window, Qt::Key_Space);
           CShotSynth::move(p.button, center(p.button) + QPoint(2, 0));
           QTest::keyRelease(window, Qt::Key_Space);
         },
         [&p]() { return countsOf(p, {"button"}); }});

  check({"after a completion, the next click goes where it was aimed",
         {R"({"do":"key","text":"apple","widget":"probeCompleted"})", R"({"do":"endedit","widget":"probeCompleted"})",
          R"({"do":"select","row":"2:0","widget":"probeLong"})"},
         [&p]() {
           p.completed->clear();
           p.longList->scrollToTop();
           p.longList->setCurrentRow(0);
         },
         [&]() {
           CShotSynth::type(p.completed, "a");
           settle(200);
           QAbstractItemView* popup = p.completed->completer()->popup();
           for (qint32 i = 0; popup->isVisible() && i < popup->model()->rowCount(); i++) {
             const QModelIndex& index = popup->model()->index(i, 0);
             if ("apple" == index.data().toString()) {
               click(popup->viewport(), popup->visualRect(index).center());
             }
           }
           settle(200);
           click(p.longList->viewport(), p.longList->visualItemRect(p.longList->item(2)).center());
         },
         [&p]() { return p.completed->text() + " " + QString::number(p.longList->currentRow()); }});

  check(
      {"arrow keys in a menu and Enter pick the entry they reach",
       {R"({"do":"click","widget":"probeExecMenu"})", R"({"do":"keypress","key":"Down","widget":"probeExecMenuMenu"})",
        R"({"action":"probeExecOne","do":"trigger"})"},
       [&p]() { zeroCounts(p); },
       [&]() {
         QTimer::singleShot(200, p.window, [&p]() {
           QMenu* menu = p.window->findChild<QMenu*>("probeExecMenuMenu");
           if (nullptr != menu && menu->isVisible()) {
             QTest::keyClick(menu->windowHandle(), Qt::Key_Down);
             QTest::keyClick(menu->windowHandle(), Qt::Key_Return);
           }
         });
         click(p.execMenu, center(p.execMenu));
         settle(300);
       },
       [&p]() { return countsOf(p, {"exec:probeExecOne", "exec:probeExecTwo"}); }});
}

/** The workspace. */
void checkWorkspace(CHarness& h) {
  CGisListWks* wks = h.wks;
  CMenuCounter& menus = h.menus;
  QTreeWidgetItem* project = h.project;
  const QString& projectPath = h.projectPath;
  const auto check = [&h](const case_t& c) { h.check(c); };

  check(
      {"a workspace row is its name path",
       {QString(R"({"do":"select","row":"%1","widget":"treeWks"})").arg(projectPath)},
       [wks]() { wks->setCurrentItem(nullptr); },
       [&]() { click(wks->viewport(), wks->visualItemRect(project).center()); },
       [wks]() { return (nullptr == wks->currentItem()) ? QString() : CShotAddress::itemPathOf(wks->currentItem()); }});

  check({"expanding a project by its branch",
         {QString(R"({"do":"expand","row":"%1","widget":"treeWks"})").arg(projectPath)},
         [project]() { project->setExpanded(false); },
         [&]() {
           const QRect& rect = wks->visualItemRect(project);
           click(wks->viewport(), QPoint(rect.left() - 8, rect.center().y()));
         },
         [project]() { return QString::number(project->isExpanded()); }});

  check({.name = "a context menu on a workspace row",
         .wanted = {QString(R"({"do":"menu","row":"%1","widget":"treeWks"})").arg(projectPath)},
         .perform = [&]() { click(wks->viewport(), wks->visualItemRect(project).center(), Qt::RightButton); },
         .state = [&menus]() { return QString::number(menus.shown); },
         .closesMenus = true});
}

/** The map. */
void checkMap(CHarness& h) {
  CMainWindow* main = h.main;
  CCanvas* canvas = h.canvas;
  CGisItemTrk* trk = h.trk;
  CMenuCounter& menus = h.menus;
  QHash<QString, QString>& names = h.names;
  const auto check = [&h](const case_t& c) { h.check(c); };
  const auto hover = [&h](const QPoint& at) { h.hover(at); };
  const auto resetMap = [&h]() { h.resetMap(); };
  const CTrackData::trkpt_t& first = *h.first;
  const CTrackData::trkpt_t& second = *h.second;

  auto pixelOf = [canvas](const CTrackData::trkpt_t& pt) {
    QPointF pos(pt.lon, pt.lat);
    pos *= DEG_TO_RAD;
    canvas->convertRad2Px(pos);
    return pos.toPoint();
  };

  {
    const QString& address = CShotAddress::addressOf(main, canvas).value_or(QString());
    verdict("the map's address is its place, not the key it names itself with",
            !address.isEmpty() && !address.contains("key_") && CShotAddress::resolve(main, address) == canvas, address);
  }

  check({"a click on the map is the hover before it and the click",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"click","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           click(canvas, at);
         },
         [canvas]() { return viewState(canvas); }});

  check({"the wheel zooms from the view the recording started in",
         {R"({"do":"move","widget":"%MAP%"})", R"({"angle":[0,120],"do":"wheel","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::wheel(canvas, at, QPoint(0, 120), Qt::NoModifier);
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"dragging the map is a drag, and pans as far again",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"drag","dx":40,"dy":-60,"widget":"%MAP%"})"},
         resetMap,
         [&]() {
           // emptyPlace() searches from the bottom edge up, so the drag goes up to stay on the map.
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::move(canvas, at + QPoint(20, -30));
           CShotSynth::move(canvas, at + QPoint(40, -60));
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at + QPoint(40, -60));
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"a wheel turned while the button is down on the map is between the press and the release",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"press","widget":"%MAP%"})",
          R"({"angle":[0,120],"do":"wheel","widget":"%MAP%"})",
          R"({"button":"left","do":"release","dx":0,"dy":0,"widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::wheel(canvas, at, QPoint(0, 120), Qt::NoModifier);
           settle(300);
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at);
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"a wheel turned during a drag on the map is where it was in the drag",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"press","widget":"%MAP%"})",
          R"({"do":"move","dx":20,"dy":-30,"widget":"%MAP%"})", R"({"angle":[0,120],"do":"wheel","widget":"%MAP%"})",
          R"({"do":"move","dx":40,"dy":-60,"widget":"%MAP%"})",
          R"({"button":"left","do":"release","dx":40,"dy":-60,"widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::move(canvas, at + QPoint(10, -15));
           CShotSynth::move(canvas, at + QPoint(20, -30));
           CShotSynth::wheel(canvas, at + QPoint(20, -30), QPoint(0, 120), Qt::NoModifier);
           settle(300);
           CShotSynth::move(canvas, at + QPoint(30, -45));
           CShotSynth::move(canvas, at + QPoint(40, -60));
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at + QPoint(40, -60));
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"an arrow key during a drag on the map is where it was in the drag",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"press","widget":"%MAP%"})",
          R"({"do":"move","dx":20,"dy":-30,"widget":"%MAP%"})", R"({"do":"keypress","key":"Up","widget":"%MAP%"})",
          R"({"do":"move","dx":40,"dy":-60,"widget":"%MAP%"})",
          R"({"button":"left","do":"release","dx":40,"dy":-60,"widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::move(canvas, at + QPoint(10, -15));
           CShotSynth::move(canvas, at + QPoint(20, -30));
           QTest::keyClick(canvas->window()->windowHandle(), Qt::Key_Up);
           settle(300);
           CShotSynth::move(canvas, at + QPoint(30, -45));
           CShotSynth::move(canvas, at + QPoint(40, -60));
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at + QPoint(40, -60));
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"the arrow keys pan the map, as key presses",
         {R"({"do":"keypress","key":"Up","widget":"%MAP%"})"},
         resetMap,
         [canvas]() {
           CShotSynth::key(canvas, Qt::Key_Up);
           QTest::qWait(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"a range selected on the track, from the hover to the second click",
         {R"({"do":"move","hit":"%TRK%","widget":"%MAP%"})",
          R"({"button":"left","do":"click","hit":"%TRK%","widget":"%MAP%"})", R"({"do":"click","widget":"%RANGE%"})",
          R"({"do":"move","hit":"%TRK%","widget":"%MAP%"})",
          R"({"button":"left","do":"click","hit":"%TRK%","widget":"%MAP%"})",
          R"({"do":"move","hit":"%TRK%","widget":"%MAP%"})",
          R"({"button":"left","do":"click","hit":"%TRK%","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& p1 = pixelOf(first);
           const QPoint& p2 = pixelOf(second);
           hover(p1);
           click(canvas, p1);
           QTest::qWait(250);
           if (QToolButton* range = canvas->findChild<QToolButton*>("toolRange"); nullptr != range) {
             names["%RANGE%"] = CShotAddress::addressOf(main, range).value_or(QString());
             click(range, center(range));
             QTest::qWait(250);
           }
           // Off the track and back: a move to the current position is no move.
           hover(p1 + QPoint(0, 40));
           hover(p1);
           click(canvas, p1);
           QTest::qWait(250);
           hover(p2);
           click(canvas, p2);
           QTest::qWait(250);
         },
         [trk]() { return QString::number(int(trk->getRangState())); }});

  check({"a wheel turned while the button is down on the track is no click on it",
         {R"({"do":"move","hit":"%TRK%","widget":"%MAP%"})",
          R"({"button":"left","do":"press","hit":"%TRK%","widget":"%MAP%"})",
          R"({"angle":[0,60],"do":"wheel","hit":"%TRK%","widget":"%MAP%"})",
          R"({"button":"left","do":"release","dx":0,"dy":0,"widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& p1 = pixelOf(first);
           hover(p1);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, p1);
           // Less than a zoom step: CMouseAdapter treats any wheel as "no click".
           CShotSynth::wheel(canvas, p1, QPoint(0, 60), Qt::NoModifier);
           settle(100);
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, p1);
           QTest::qWait(250);
         },
         [canvas]() {
           const QToolButton* range = canvas->findChild<QToolButton*>("toolRange");
           return QString("screen options shown: %1").arg(nullptr != range && range->isVisible());
         },
         true,
         false,
         QString(),
         "screen options shown: 0"});

  check({.name = "a press still held when the recording stops is no step",
         .wanted = {R"({"do":"move","widget":"%MAP%"})"},
         .reset = resetMap,
         .perform =
             [&]() {
               const QPoint& at = emptyPlace(canvas);
               hover(at + QPoint(0, -15));
               hover(at);
               CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
               // The recording stops with the button down; the timer releases it afterwards.
               QTimer::singleShot(400, canvas, [canvas, at]() {
                 CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at);
               });
             },
         .replays = false,
         .warns = "a button was still held when the recording stopped"});
  // The release must not land in the next case's recording.
  CShotWait::waitFor([]() { return Qt::NoButton == QGuiApplication::mouseButtons(); }, 2000, 20);

  check({"a hover goes on after a key press as a hover of its own",
         {R"({"do":"move","widget":"%MAP%"})", R"({"do":"keypress","key":"Up","widget":"%MAP%"})",
          R"({"do":"move","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::key(canvas, Qt::Key_Up);
           QTest::qWait(300);
           hover(at + QPoint(0, 15));
         },
         [canvas]() { return viewState(canvas); }});

  check({.name = "a pinch on the map is reported, as no step holds it",
         .wanted = {},
         .reset = resetMap,
         .perform =
             [&]() {
               static QPointingDevice* const touchscreen = QTest::createTouchDevice();
               const QPoint& at = emptyPlace(canvas);
               const QString before = viewState(canvas);
               // A child widget has no window handle, which the widget sequence requires.
               QTest::touchEvent(canvas->window(), touchscreen)
                   .press(0, at - QPoint(20, 0), canvas)
                   .press(1, at + QPoint(20, 0), canvas);
               for (qint32 i = 1; i <= 10; i++) {
                 QTest::touchEvent(canvas->window(), touchscreen)
                     .move(0, at - QPoint(20 + 8 * i, 0), canvas)
                     .move(1, at + QPoint(20 + 8 * i, 0), canvas);
                 settle(20);
               }
               QTest::touchEvent(canvas->window(), touchscreen)
                   .release(0, at - QPoint(100, 0), canvas)
                   .release(1, at + QPoint(100, 0), canvas);
               settle(300);
               qDebug().noquote() << "shoot: the pinch changed the view:" << (before != viewState(canvas));
             },
         .state = [canvas]() { return viewState(canvas); },
         .replays = false,
         .warns = "touch and touchpad gestures are not recorded"});

  check({"a double click on the map is one step",
         {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"dclick","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MouseDClick, canvas, Qt::LeftButton, Qt::NoModifier, at);
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({"a double click with a move between its clicks is one step",
         {R"({"do":"move","widget":"%MAP%"})", R"({"do":"move","widget":"%MAP%"})",
          R"({"button":"left","do":"dclick","widget":"%MAP%"})"},
         resetMap,
         [&]() {
           const QPoint& at = emptyPlace(canvas);
           hover(at + QPoint(0, -15));
           hover(at);
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at, 10);
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at, 10);
           CShotSynth::move(canvas, at + QPoint(1, 0));
           CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at + QPoint(1, 0), 10);
           CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at + QPoint(1, 0), 10);
           settle(300);
         },
         [canvas]() { return viewState(canvas); }});

  check({.name = "a press held on the map says how long",
         .wanted = {R"({"do":"move","widget":"%MAP%"})", R"({"button":"left","do":"click","widget":"%MAP%"})"},
         .reset = resetMap,
         .perform =
             [&]() {
               const QPoint& at = emptyPlace(canvas);
               hover(at + QPoint(0, -15));
               hover(at);
               CShotSynth::mouse(QTest::MousePress, canvas, Qt::LeftButton, Qt::NoModifier, at);
               QTest::qWait(900);
               CShotSynth::mouse(QTest::MouseRelease, canvas, Qt::LeftButton, Qt::NoModifier, at);
               settle(300);
             },
         // A press held past CMouseAdapter::longButtonPressTimeout opens the map's context menu.
         .state = [canvas, &menus]() { return viewState(canvas) + " menus=" + QString::number(menus.shown); },
         .closesMenus = true});

  {
    QDockWidget* dock = nullptr;
    const QList<QDockWidget*>& docks = main->findChildren<QDockWidget*>();
    for (QDockWidget* candidate : docks) {
      if (candidate->isVisible() && !candidate->isFloating()) {
        dock = candidate;
        break;
      }
    }
    if (nullptr == dock) {
      verdict("a dock made to float by its title is one step", false, "the main window has no dock");
    } else {
      const QString dockAddress = CShotAddress::addressOf(main, dock).value_or(QString());
      const Qt::DockWidgetArea area = main->dockWidgetArea(dock);
      check({"a dock made to float by its title is one step",
             {QString(R"({"area":%1,"do":"arrange","floating":true,"widget":"%2"})").arg(int(area)).arg(dockAddress)},
             [dock]() {
               dock->setFloating(false);
               QTest::qWait(200);
             },
             [&]() {
               // A title bar double click floats the dock; QMapShack's title bars are vertical, on the left.
               const bool vertical = dock->features().testFlag(QDockWidget::DockWidgetVerticalTitleBar);
               const QPoint at = vertical ? QPoint(6, dock->height() / 2) : QPoint(dock->width() / 2, 6);
               if (nullptr != dock->childAt(at)) {
                 qWarning() << "shoot: the case double clicks the dock's content, not its title bar";
               }
               CShotSynth::mouse(QTest::MouseDClick, dock, Qt::LeftButton, Qt::NoModifier, at);
               settle(300);
             },
             [dock, main]() { return QString("%1 %2").arg(dock->isFloating()).arg(int(main->dockWidgetArea(dock))); }});
      dock->setFloating(false);
    }
  }

  {
    // 5 km east of 179.99°E and west of 179.99°W, at 17°S: 0.047° of longitude, 0.037° beyond 180°
    const QPointF& east =
        GPS_Math_Wpt_Projection(QPointF(179.99, -17) * DEG_TO_RAD, 5000, 90 * DEG_TO_RAD) * RAD_TO_DEG;
    const QPointF& west =
        GPS_Math_Wpt_Projection(QPointF(-179.99, -17) * DEG_TO_RAD, 5000, -90 * DEG_TO_RAD) * RAD_TO_DEG;
    verdict("a point projected across 180° lies within ±180° on the other side",
            qAbs(east.x() + 179.963) < 0.001 && qAbs(west.x() - 179.963) < 0.001,
            QString("east %1°, west %2°").arg(east.x(), 0, 'f', 4).arg(west.x(), 0, 'f', 4));
  }
}

/** The plot and the icon grid. */
void checkPlotAndIconGrid(CHarness& h) {
  CGisItemTrk* trk = h.trk;
  panel_t& p = h.p;
  CMenuCounter& menus = h.menus;
  const auto check = [&h](const case_t& c) { h.check(c); };
  const auto resetPlot = [&h]() { h.resetPlot(); };

  auto plotState = [&p, trk]() {
    const CTrackData::trkpt_t* focus = trk->getMouseMoveFocusPoint();
    const QPoint middleOfPlot(p.plot->width() / 2, p.plot->height() / 2);
    return QString("%1 %2 %3")
        .arg(nullptr == focus ? -1 : focus->idxTotal)
        .arg(p.plot->xUnder(middleOfPlot), 0, 'f', 1)
        .arg(int(trk->getRangState()));
  };

  check({"a plot click is its x value",
         {R"({"do":"move","widget":"probePlot"})", R"({"button":"left","do":"click","widget":"probePlot"})"},
         resetPlot,
         [&]() {
           const QPoint& at = center(p.plot);
           CShotSynth::move(p.plot, at);
           click(p.plot, at);
         },
         plotState});

  check({"a plot click beside its graph area reads the edge",
         {R"({"do":"move","widget":"probePlot"})", R"({"button":"left","do":"click","widget":"probePlot"})"},
         resetPlot,
         [&]() {
           const QPoint at(2, p.plot->height() / 2);
           CShotSynth::move(p.plot, at);
           click(p.plot, at);
         },
         plotState});

  check({"dragging a zoomed plot is a drag, and pans as far again",
         {R"({"do":"move","widget":"probePlot"})", R"({"angle":[0,120],"do":"wheel","widget":"probePlot"})",
          R"({"button":"left","do":"drag","dx":60,"dy":0,"widget":"probePlot"})"},
         resetPlot,
         [&]() {
           const QPoint& at = center(p.plot);
           CShotSynth::move(p.plot, at);
           CShotSynth::wheel(p.plot, at, QPoint(0, 120), Qt::NoModifier);
           settle(150);
           CShotSynth::mouse(QTest::MousePress, p.plot, Qt::LeftButton, Qt::NoModifier, at);
           CShotSynth::move(p.plot, at + QPoint(30, 0));
           CShotSynth::move(p.plot, at + QPoint(60, 0));
           CShotSynth::mouse(QTest::MouseRelease, p.plot, Qt::LeftButton, Qt::NoModifier, at + QPoint(60, 0));
         },
         plotState});

  check({"after a right click opened the plot's menu, the plot is still recorded",
         {R"({"do":"move","widget":"probePlot"})", R"({"button":"right","do":"press","widget":"probePlot"})",
          R"({"do":"keypress","key":"Esc","widget":"probePlot/QMenu#0"})",
          R"({"button":"right","do":"release","dx":0,"dy":0,"widget":"probePlot"})",
          R"({"button":"left","do":"click","widget":"probePlot"})"},
         resetPlot,
         [&]() {
           const QPoint& at = center(p.plot);
           CShotSynth::move(p.plot, at + QPoint(-10, 0));
           CShotSynth::move(p.plot, at);
           // The menu opens on the press; the release comes while it is shown.
           QTimer::singleShot(150, p.plot, [&p, at]() {
             CShotSynth::mouse(QTest::MouseRelease, p.plot, Qt::RightButton, Qt::NoModifier, at);
             QTimer::singleShot(150, p.plot, []() {
               if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()); nullptr != menu) {
                 QTest::keyClick(menu->windowHandle(), Qt::Key_Escape);
               }
             });
           });
           CShotSynth::mouse(QTest::MousePress, p.plot, Qt::RightButton, Qt::NoModifier, at);
           settle(400);
           click(p.plot, at);
         },
         [&menus, plotState]() { return plotState() + " menus=" + QString::number(menus.shown); }});

  check({"a wheel on the plot with Alt held zooms one axis, and replays so",
         {R"({"do":"move","widget":"probePlot"})",
          R"({"angle":[120,0],"do":"wheel","mods":["alt"],"widget":"probePlot"})"},
         resetPlot,
         [&]() {
           const QPoint& at = center(p.plot);
           CShotSynth::move(p.plot, at + QPoint(-10, 0));
           CShotSynth::move(p.plot, at);
           CShotSynth::wheel(p.plot, at, QPoint(120, 0), Qt::AltModifier);
         },
         plotState});

  {
    // An empty grid place with another empty one beside it.
    QPoint empty(-1, -1);
    for (qint32 x = p.grid->width() - 3; x > 2 && empty.x() < 0; x--) {
      const QPoint at(x, CIconGrid::kTileSize / 2);
      if (p.grid->iconAt(at).isEmpty() && p.grid->iconAt(at - QPoint(2, 0)).isEmpty() &&
          CShotSynth::missed(p.grid, at).isEmpty()) {
        empty = at;
      }
    }
    if (empty.x() < 0) {
      verdict("a hover with Shift over the grid where no tile is records nothing", false,
              QString("the grid, %1 wide, has no place without a tile").arg(p.grid->width()));
    } else {
      check({"a hover with Shift over the grid where no tile is records nothing",
             {},
             []() {},
             [&p, empty]() {
               CShotSynth::move(p.grid, empty - QPoint(2, 0), Qt::ShiftModifier);
               CShotSynth::move(p.grid, empty, Qt::ShiftModifier);
             }});
    }
  }

  check({"an icon grid tile is its icon",
         {R"({"do":"move","widget":"probeIconGrid"})", R"({"button":"left","do":"click","widget":"probeIconGrid"})"},
         [&p]() { zeroCounts(p); },
         [&]() {
           const QPoint at(CIconGrid::kTileSize * 3 / 2, CIconGrid::kTileSize / 2);
           click(p.grid, at);
         },
         [&p]() {
           QStringList picked;
           for (auto it = p.counts.constBegin(); it != p.counts.constEnd(); ++it) {
             if (it.key().startsWith("icon:") && 0 != it.value()) {
               picked << QString("%1=%2").arg(it.key()).arg(it.value());
             }
           }
           return picked.join(' ');
         }});
}

/** The painted row buttons. */
void checkRowButtons(CHarness& h) {
  CMainWindow* main = h.main;
  CGisListWks* wks = h.wks;
  CMenuCounter& menus = h.menus;
  QTreeWidgetItem* project = h.project;
  const QString& projectPath = h.projectPath;
  QHash<QString, QString>& names = h.names;
  const auto check = [&h](const case_t& c) { h.check(c); };

  // The option is built as QAbstractItemViewPrivate::sendDelegateEvent() builds it (Qt 6.10.2); an independent copy, so
  // a recording that misses the button fails.
  auto buttonPoint = [](QTreeWidget* tree, QTreeWidgetItem* item,
                        const std::function<QRect(const QStyleOptionViewItem&, const QModelIndex&)>& rectOf) {
    tree->scrollToItem(item);
    const QRect& row = tree->visualItemRect(item);
    const QModelIndex& index = tree->indexAt(row.center());
    QStyleOptionViewItem opt;
    opt.initFrom(tree);
    opt.font = tree->font();
    opt.rect = row;
    opt.state &= ~QStyle::State_HasFocus;
    if (index == tree->currentIndex()) {
      opt.state |= QStyle::State_HasFocus;
    }
    const QRect& rect = rectOf(opt, index);
    if (!rect.isValid()) {
      qWarning() << "shoot: the case finds no button on the row";
    }
    return rect.center();
  };
  // Show the tree's tab page and dock; which one is visible is the layout's business.
  auto bringUp = [](QWidget* w) {
    for (QWidget* above = w->parentWidget(); nullptr != above; above = above->parentWidget()) {
      if (QTabWidget* tabs = qobject_cast<QTabWidget*>(above); nullptr != tabs) {
        for (QWidget* page = w; nullptr != page && page != tabs; page = page->parentWidget()) {
          if (tabs->indexOf(page) >= 0) {
            tabs->setCurrentWidget(page);
          }
        }
      } else if (QDockWidget* dock = qobject_cast<QDockWidget*>(above); nullptr != dock) {
        dock->show();
        dock->raise();
      }
    }
    QTest::qWait(100);
  };

  CWksItemDelegate* wksDelegate = qobject_cast<CWksItemDelegate*>(wks->itemDelegate());
  IWksItem* wksProject = dynamic_cast<IWksItem*>(project);
  if (nullptr == wksDelegate || nullptr == wksProject) {
    verdict("the workspace paints its row buttons with CWksItemDelegate", false);
  } else {
    auto visiblePoint = [&, wksDelegate]() {
      return buttonPoint(wks, project, [wksDelegate](const QStyleOptionViewItem& opt, const QModelIndex& index) {
        return wksDelegate->buttonRect(opt, index, CWksItemDelegate::button_e::eVisible);
      });
    };
    auto resetWks = [wks, wksProject]() {
      wks->setCurrentItem(nullptr);
      wksProject->setVisibility(true);
    };

    check({"a workspace row's button is the row and the button, not a select",
           {QString(R"({"button":"visible","do":"click","row":"%1","widget":"treeWks"})").arg(projectPath)},
           resetWks,
           [&, visiblePoint]() { click(wks->viewport(), visiblePoint()); },
           [wksProject]() { return QString::number(wksProject->isVisible()); }});

    check({"a click on the row after a click on its button is a select",
           {QString(R"({"button":"visible","do":"click","row":"%1","widget":"treeWks"})").arg(projectPath),
            QString(R"({"do":"select","row":"%1","widget":"treeWks"})").arg(projectPath)},
           resetWks,
           [&, visiblePoint]() {
             click(wks->viewport(), visiblePoint());
             settle(200);
             click(wks->viewport(), wks->visualItemRect(project).center());
           },
           [wks, wksProject]() {
             const QString& current =
                 (nullptr == wks->currentItem()) ? QString() : CShotAddress::itemPathOf(wks->currentItem());
             return QString("%1 %2").arg(wksProject->isVisible()).arg(current);
           }});
    check(
        {"a double click on a row button is one step, and collapses the row as any double click does",
         {QString(R"({"button":"visible","do":"dclick","row":"%1","widget":"treeWks"})").arg(projectPath),
          QString(R"({"do":"collapse","row":"%1","widget":"treeWks"})").arg(projectPath)},
         [resetWks, project]() {
           resetWks();
           project->setExpanded(true);
         },
         [&, visiblePoint]() {
           CShotSynth::mouse(QTest::MouseDClick, wks->viewport(), Qt::LeftButton, Qt::NoModifier, visiblePoint());
           settle(300);
         },
         [wksProject, project]() { return QString("%1 %2").arg(wksProject->isVisible()).arg(project->isExpanded()); }});

    check({.name = "a right button press on a row button is that button, and its menu no step of its own",
           .wanted = {QString(R"({"button":"visible","do":"click","mouse":"right","row":"%1","widget":"treeWks"})")
                          .arg(projectPath)},
           .reset = resetWks,
           .perform =
               [&, visiblePoint]() {
                 click(wks->viewport(), visiblePoint(), Qt::RightButton);
                 settle(300);
               },
           .state = [wksProject, &menus]() { return QString("%1 %2").arg(wksProject->isVisible()).arg(menus.shown); },
           .closesMenus = true});
    resetWks();
  }

  CGisListDB* db = main->findChild<CGisListDB*>();
  CDBItemDelegate* dbDelegate = (nullptr == db) ? nullptr : qobject_cast<CDBItemDelegate*>(db->itemDelegate());
  const QString dbPath = "Example";
  const QString groupPath = dbPath + "/Projects";
  const QString projectRowPath = groupPath + "/Einstein";
  if (nullptr == dbDelegate || nullptr == CShotAddress::resolveNamePath(*db, dbPath)) {
    verdict("the database tree lists the fixture's database Example", false);
  } else {
    names.insert("%DB%", CShotAddress::addressOf(main, db).value_or(QString()));
    auto dbRow = [db](const QString& path) { return dynamic_cast<IDBItem*>(CShotAddress::resolveNamePath(*db, path)); };
    // Unloaded as the button does it, which the database tree reacts to.
    auto uncheck = [db](IDBItem* item) {
      if (nullptr != item && Qt::Unchecked != item->getCheckState()) {
        item->setCheckState(Qt::Unchecked);
        emit db->itemChanged(item, IDBItem::eColumn);
      }
    };
    auto checkStatePoint = [&, dbDelegate](IDBItem* item) {
      return buttonPoint(db, item, [dbDelegate](const QStyleOptionViewItem& opt, const QModelIndex& index) {
        return dbDelegate->buttonRect(opt, index, CDBItemDelegate::button_e::eCheckState);
      });
    };
    auto resetDb = [&, db]() {
      bringUp(db);
      db->setCurrentItem(nullptr);
      if (IDBItem* top = dbRow(dbPath); nullptr != top) {
        top->setExpanded(true);
      }
      if (IDBItem* group = dbRow(groupPath); nullptr != group) {
        group->setExpanded(true);
        uncheck(dbRow(projectRowPath));
        group->setExpanded(false);
      }
      settle(300);
    };

    check({"a database folder expanded and a project's check state toggled",
           {QString(R"({"do":"expand","row":"%1","widget":"%DB%"})").arg(groupPath),
            QString(R"({"button":"checkState","do":"click","row":"%1","widget":"%DB%"})").arg(projectRowPath)},
           resetDb,
           [&, db]() {
             const QRect& rect = db->visualItemRect(dbRow(groupPath));
             click(db->viewport(), QPoint(rect.left() - 8, rect.center().y()));
             settle(500);
             click(db->viewport(), checkStatePoint(dbRow(projectRowPath)));
             settle(500);
           },
           [&]() {
             const IDBItem* group = dbRow(groupPath);
             const IDBItem* einstein = dbRow(projectRowPath);
             return QString("%1 %2")
                 .arg((nullptr == group) ? -1 : qint32(group->isExpanded()))
                 .arg((nullptr == einstein) ? -1 : qint32(einstein->getCheckState()));
           }});

    // The first item the database lists for the project.
    auto resetItem = [&, db]() {
      resetDb();
      if (IDBItem* group = dbRow(groupPath); nullptr != group) {
        group->setExpanded(true);
      }
      if (IDBItem* einstein = dbRow(projectRowPath); nullptr != einstein) {
        einstein->setExpanded(true);
        settle(300);
        if (einstein->childCount() > 0) {
          uncheck(dynamic_cast<IDBItem*>(einstein->child(0)));
          names.insert("%DBITEM%", CShotAddress::namePathOf(einstein->child(0)));
        }
      }
      settle(300);
    };
    auto itemRow = [&]() {
      IDBItem* einstein = dbRow(projectRowPath);
      return (nullptr == einstein || 0 == einstein->childCount()) ? nullptr
                                                                  : dynamic_cast<IDBItem*>(einstein->child(0));
    };
    check({"a double click on a database item is a double click, not its button",
           {R"({"do":"dclick","row":"%DBITEM%","widget":"%DB%"})"},
           resetItem,
           [&, db]() {
             IDBItem* item = itemRow();
             if (nullptr == item) {
               return;
             }
             db->scrollToItem(item);
             CShotSynth::mouse(QTest::MouseDClick, db->viewport(), Qt::LeftButton, Qt::NoModifier,
                               db->visualItemRect(item).center());
             settle(500);
           },
           [&]() {
             const IDBItem* item = itemRow();
             return (nullptr == item) ? QString() : QString::number(item->getCheckState());
           }});
    check({"a double click on a database item's button is one step",
           {R"({"button":"checkState","do":"dclick","row":"%DBITEM%","widget":"%DB%"})"},
           resetItem,
           [&, db]() {
             IDBItem* item = itemRow();
             if (nullptr == item) {
               return;
             }
             CShotSynth::mouse(QTest::MouseDClick, db->viewport(), Qt::LeftButton, Qt::NoModifier,
                               checkStatePoint(item));
             settle(500);
           },
           [&]() {
             const IDBItem* item = itemRow();
             return (nullptr == item) ? QString() : QString::number(item->getCheckState());
           }});
    // Expanded by no recorded step, so the replay finds the project under a collapsed folder.
    check({"a click on a project in a collapsed database folder reveals it",
           {QString(R"({"do":"select","row":"%1","widget":"%DB%"})").arg(projectRowPath)},
           resetDb,
           [&, db]() {
             if (IDBItem* group = dbRow(groupPath); nullptr != group) {
               group->setExpanded(true);
             }
             settle(300);
             if (IDBItem* einstein = dbRow(projectRowPath); nullptr != einstein) {
               click(db->viewport(), db->visualItemRect(einstein).center());
               settle(300);
             }
           },
           [db]() { return CShotAddress::namePathOf(db->currentItem()); }});
    resetItem();
    resetDb();
    if (IDBItem* einstein = dbRow(projectRowPath); nullptr != einstein) {
      einstein->setExpanded(false);
    }
  }

  CMapTreeWidget* maps = main->findChild<CMapTreeWidget*>();
  CMapItemDelegate* mapDelegate = (nullptr == maps) ? nullptr : qobject_cast<CMapItemDelegate*>(maps->itemDelegate());
  const QString mapName =
      (nullptr == maps || 0 == maps->topLevelItemCount()) ? QString() : CShotAddress::namePathOf(maps->topLevelItem(0));
  if (nullptr == mapDelegate || mapName.isEmpty()) {
    verdict("the map tree lists a map with a name of its own", false);
  } else {
    names.insert("%MAPROW%", mapName);
    auto mapRow = [maps, mapName]() { return CShotAddress::resolveNamePath(*maps, mapName); };
    auto resetMaps = [&, maps]() {
      bringUp(maps);
      // An objectName addresses only while unique, so it is read when the case runs.
      names.insert("%MAPS%", CShotAddress::addressOf(main, maps).value_or(QString()));
      maps->setCurrentItem(nullptr);
      if (IMapItem* map = dynamic_cast<IMapItem*>(mapRow());
          nullptr != map && IMapItem::eStatus::Active != map->getStatus()) {
        map->activate(true);
      }
      settle(300);
    };
    check({"a map row's activate button is the row and the button",
           {R"({"button":"activate","do":"click","row":"%MAPROW%","widget":"%MAPS%"})"},
           resetMaps,
           [&, maps, mapDelegate]() {
             const QPoint& at =
                 buttonPoint(maps, mapRow(), [mapDelegate](const QStyleOptionViewItem& opt, const QModelIndex& index) {
                   return mapDelegate->buttonRect(opt, index, CMapItemDelegate::button_e::eActivate);
                 });
             click(maps->viewport(), at);
             settle(300);
           },
           [&]() {
             const IMapItem* map = dynamic_cast<IMapItem*>(mapRow());
             return (nullptr == map) ? QString() : QString::number(qint32(map->getStatus()));
           }});
    resetMaps();
  }

  CDemTreeWidget* dems = main->findChild<CDemTreeWidget*>();
  CMapItemDelegate* demDelegate = (nullptr == dems) ? nullptr : qobject_cast<CMapItemDelegate*>(dems->itemDelegate());
  const QString demName =
      (nullptr == dems || 0 == dems->topLevelItemCount()) ? QString() : CShotAddress::namePathOf(dems->topLevelItem(0));
  if (nullptr == demDelegate || demName.isEmpty()) {
    verdict("the DEM tree lists a DEM with a name of its own", false);
  } else {
    names.insert("%DEMROW%", demName);
    auto demRow = [dems, demName]() { return CShotAddress::resolveNamePath(*dems, demName); };
    auto resetDems = [&, dems]() {
      bringUp(dems);
      names.insert("%DEMS%", CShotAddress::addressOf(main, dems).value_or(QString()));
      dems->setCurrentItem(nullptr);
      if (IMapItem* dem = dynamic_cast<IMapItem*>(demRow());
          nullptr != dem && IMapItem::eStatus::Active != dem->getStatus()) {
        dem->activate(true);
      }
      settle(300);
    };
    check({"a DEM row's activate button is the row and the button",
           {R"({"button":"activate","do":"click","row":"%DEMROW%","widget":"%DEMS%"})"},
           resetDems,
           [&, dems, demDelegate]() {
             const QPoint& at =
                 buttonPoint(dems, demRow(), [demDelegate](const QStyleOptionViewItem& opt, const QModelIndex& index) {
                   return demDelegate->buttonRect(opt, index, CMapItemDelegate::button_e::eActivate);
                 });
             click(dems->viewport(), at);
             settle(300);
           },
           [&]() {
             const IMapItem* dem = dynamic_cast<IMapItem*>(demRow());
             return (nullptr == dem) ? QString() : QString::number(qint32(dem->getStatus()));
           }});
    resetDems();
  }
}

/** Menus a row button opens. */
void checkGeoSearchMenus(CHarness& h) {
  CGisListWks* wks = h.wks;
  QTimer& menuCloser = h.menuCloser;

  {
    // A leftover menu shares action names with the next, which is then addressed by position.
    QMetaObject::invokeMethod(wks, "slotGeoSearch", Q_ARG(bool, true));
    CGeoSearch* search = nullptr;
    for (qint32 i = 0; i < wks->topLevelItemCount() && nullptr == search; i++) {
      search = dynamic_cast<CGeoSearch*>(wks->topLevelItem(i));
    }
    if (nullptr == search) {
      verdict("the geo search's menus are gone once they close", false, "no geo search in the workspace");
    } else {
      auto menusOfTree = [wks]() { return wks->findChildren<QMenu*>(Qt::FindDirectChildrenOnly).size(); };
      const qsizetype before = menusOfTree();
      const qint32 shownBefore = h.menus.shown;
      menuCloser.start();
      for (qint32 i = 0; i < 2; i++) {
        search->selectService(QRect());
        search->changeSymbol();
      }
      menuCloser.stop();
      const qsizetype after = menusOfTree();
      const qint32 shown = h.menus.shown - shownBefore;
      verdict("the geo search's menus are gone once they close", before == after && 4 == shown,
              QString("%1 menus shown, %2 below the workspace before, %3 after").arg(shown).arg(before).arg(after));
    }
    QMetaObject::invokeMethod(wks, "slotGeoSearch", Q_ARG(bool, false));
  }
}

/** POIs in the map's context menu. */
void checkMapPois(CHarness& h) {
  CMainWindow* main = h.main;

  {
    // The fixture has several routes called Memory within metres, two at one position, in category 321.
    CPoiList* poiList = main->findChild<CPoiList*>();
    IPoiFile* poiFile = (nullptr == poiList || 0 == poiList->count() || nullptr == poiList->item(0))
                            ? nullptr
                            : poiList->item(0)->getPoifile().data();
    if (nullptr == poiFile) {
      verdict("POIs close by with one name get menu entries of their own", false, "the fixture has no POI file");
    } else {
      QTreeWidget categories;
      CPoiCategory category("climbing", 321, &categories);
      category.setCheckState(CPoiPropSetup::eTreeColumnCheckbox, Qt::Checked);
      poiFile->slotCheckedStateChanged(&category);

      QSet<IPoiItem> pois;
      QList<QPointF> highlight;
      poiFile->findPoisIn(QRectF(QPointF(10.6190, 47.5005), QPointF(10.6210, 47.4985)), pois, highlight);

      // the same area one world east and one west, and a range across 180° reaching it from the other side
      QSet<IPoiItem> poisEast;
      QSet<IPoiItem> poisWest;
      QSet<IPoiItem> poisAcross;
      poiFile->findPoisIn(QRectF(QPointF(370.6190, 47.5005), QPointF(370.6210, 47.4985)), poisEast, highlight);
      poiFile->findPoisIn(QRectF(QPointF(-349.3810, 47.5005), QPointF(-349.3790, 47.4985)), poisWest, highlight);
      poiFile->findPoisIn(QRectF(QPointF(-189.3810, 47.5005), QPointF(10.6210, 47.4985)), poisAcross, highlight);
      verdict("POIs are found in a selection whose longitudes pass ±180°",
              !pois.isEmpty() && poisEast == pois && poisWest == pois && poisAcross.contains(pois),
              QString("%1 POIs, %2 one world east, %3 one world west, %4 from 170.6°E across 180°")
                  .arg(pois.size())
                  .arg(poisEast.size())
                  .arg(poisWest.size())
                  .arg(poisAcross.size()));

      QSet<QString> actionNames;
      qint32 memories = 0;
      for (const IPoiItem& poi : std::as_const(pois)) {
        if ("Memory" == poi.name) {
          memories++;
          actionNames.insert(CMouseNormal::poiActionName(poi));
        }
      }
      category.setCheckState(CPoiPropSetup::eTreeColumnCheckbox, Qt::Unchecked);
      poiFile->slotCheckedStateChanged(&category);

      verdict("POIs close by with one name get menu entries of their own",
              memories > 1 && actionNames.size() == memories,
              QString("%1 POIs called Memory, %2 names: %3")
                  .arg(memories)
                  .arg(actionNames.size())
                  .arg(QStringList(actionNames.begin(), actionNames.end()).join(' ')));
    }
  }
}

/** A scenario replayed twice in one process. */
/** @return the track details a part is in, nullptr if it is in none */
CDetailsTrk* detailsOf(QWidget* part) {
  while (nullptr != part && nullptr == qobject_cast<CDetailsTrk*>(part)) {
    part = part->parentWidget();
  }
  return qobject_cast<CDetailsTrk*>(part);
}

/**
   The details graphs of one x axis kind zoom together: a wheel on graph 1 (distance) zooms graph 2 (distance) alike
   and leaves graph 3 (time); Reset Zoom on graph 2 gives graph 1 its whole x again.
 */
void checkDetailsGraphsShareX(CPlotWidget* plot1) {
  const QString name = "the details graphs of one x axis zoom together, and Reset Zoom resets their x";
  QWidget* details = detailsOf(plot1);
  if (nullptr == details) {
    verdict(name, false, "no details dialog around the profile");
    return;
  }
  CPlotWidget* plot2 = details->findChild<CPlotWidget*>("plotGraph2");
  CPlotWidget* plot3 = details->findChild<CPlotWidget*>("plotGraph3");
  QAction* reset2 = (nullptr == plot2) ? nullptr : plot2->getMenu()->findChild<QAction*>("actionResetZoom");
  CPlotController* controller2 = (nullptr == plot2) ? nullptr : plot2->findChild<CPlotController*>();
  CPlotController* controller3 = (nullptr == plot3) ? nullptr : plot3->findChild<CPlotController*>();
  if (nullptr == controller2 || nullptr == controller3 || nullptr == reset2) {
    verdict(name, false, "the details dialog lacks graph 2 or 3, or graph 2 its Reset Zoom");
    return;
  }

  controller2->setSetup({{{CKnownExtension::internalSpeedDist}}}, true);
  controller3->setSetup({{{CKnownExtension::internalProgress}}, CPlotAxis::Kind::eTime}, true);
  settle(100);
  for (CPlotWidget* plot : {plot1, plot2, plot3}) {
    plot->resetZoom();
  }

  const auto showsAll = [](const CPlotWidget* plot) {
    const CPlotData::extent_t view = plot->xView();
    const CPlotData::extent_t extent = plot->getData().xExtent();
    return extent.isValid() && view.min == extent.min && view.max == extent.max;
  };
  const auto viewOf = [](const CPlotWidget* plot) {
    return QString("%1..%2").arg(plot->xView().min, 0, 'f', 1).arg(plot->xView().max, 0, 'f', 1);
  };
  const bool kinds = plot2->getData().xKind == CPlotAxis::Kind::eLinear &&
                     plot3->getData().xKind == CPlotAxis::Kind::eTime && showsAll(plot2) && showsAll(plot3);

  const QPoint& at = center(plot1);
  CShotSynth::move(plot1, at);
  CShotSynth::wheel(plot1, at, QPoint(0, 120), Qt::NoModifier);
  settle(150);
  const bool zoomed = !showsAll(plot1);
  const bool follows = plot2->xView().min == plot1->xView().min && plot2->xView().max == plot1->xView().max;
  const bool timeStays = showsAll(plot3);
  const QString views = QString("%1 %2 %3").arg(viewOf(plot1), viewOf(plot2), viewOf(plot3));

  reset2->trigger();
  settle(60);
  const bool resets = showsAll(plot1) && showsAll(plot2) && showsAll(plot3);

  for (CPlotWidget* plot : {plot1, plot2, plot3}) {
    plot->resetZoom();
  }
  verdict(name, kinds && zoomed && follows && timeStays && resets,
          QString("kinds %1, zoomed %2, follows %3, time stays %4, reset %5 | %6")
              .arg(kinds)
              .arg(zoomed)
              .arg(follows)
              .arg(timeStays)
              .arg(resets)
              .arg(views));
}

/**
   The details graphs 2 and 3 show y within their graph limit, and Show Labels needs elevation. Runs after
   checkDetailsGraphsShareX(), which sets graph 2 and 3 to a distance and a time property.
 */
void checkDetailsGraphs(CGisItemTrk& trk, CPlotWidget* plot1) {
  QWidget* details = plot1->parentWidget();
  while (nullptr != details && !details->inherits("CDetailsTrk")) {
    details = details->parentWidget();
  }
  QList<CPlotWidget*> plots = {plot1};
  for (qint32 n = 1; n <= 3 && nullptr != details; n++) {
    if (n > 1) {
      plots << details->findChild<CPlotWidget*>(QString("plotGraph%1").arg(n));
    }
  }
  if (nullptr == details || plots.contains(nullptr)) {
    verdict("the details graphs show y within their graph limit", false, "the details dialog lacks a graph");
    return;
  }

  {
    const QString name = "the details graphs show y within their graph limit";
    QStringList detail;
    bool ok = true;
    for (qint32 i = 1; i <= 2; i++) {
      CPlotWidget* plot = plots[i];
      const QString& source = plot->findChild<CPlotController*>()->getSetup().values.first().key;
      CLimit& limit = trk.getGraphLimit(source);
      const CLimit::mode_e mode = limit.getMode();
      const qreal min = limit.getMin();
      const qreal max = limit.getMax();

      limit.setMode(CLimit::eModeUser);
      limit.setMin(1);
      limit.setMax(2);
      settle(60);
      // the unit of the limits; the axis of the progress can have a larger one
      const qreal scale = CKnownExtension::get(source).factor;
      const CPlotData::extent_t view = plot->yView(CPlotData::YSide::eLeft);
      const bool within = scale > 0 && qFuzzyCompare(view.min * scale, 1.0) && qFuzzyCompare(view.max * scale, 2.0);
      ok = ok && within;
      detail << QString("graph %1: %2..%3").arg(i + 1).arg(view.min * scale).arg(view.max * scale);

      limit.setMode(mode);
      if (CLimit::eModeUser == mode) {
        limit.setMin(min);
        limit.setMax(max);
      }
    }
    verdict(name, ok, detail.join(", "));
  }

  {
    const QString name = "the details show every part";
    QStringList wrong;
    for (const char* part : {"widgetReadout", "plotGraph1", "plotGraph2", "plotGraph3", "widgetTrackPoints",
                             "plotTrack", "partSummary", "partComment", "frameTrackPointInfo"}) {
      const QWidget* widget = details->findChild<QWidget*>(part);
      if (nullptr == widget || !widget->isVisible()) {
        wrong << part;
      }
    }
    verdict(name, wrong.isEmpty(), wrong.join(", "));
  }

  {
    const QString name = "a time graph takes the time zone set up for the application";
    CPlotController* controller = plots[2]->findChild<CPlotController*>();
    IUnit::tz_mode_e mode;
    QByteArray zone;
    bool shortFormat;
    IUnit::getTimeZoneSetup(mode, zone, shortFormat);
    IUnit::setTimeZoneSetup(IUnit::eTZSelected, "Asia/Tokyo", shortFormat);
    if (nullptr != controller) {
      controller->updateData();
    }
    const QByteArray shown = plots[2]->getData().timeZone.id();
    const bool isTime = plots[2]->getData().xKind == CPlotAxis::Kind::eTime;
    IUnit::setTimeZoneSetup(mode, zone, shortFormat);
    if (nullptr != controller) {
      controller->updateData();
    }
    verdict(name, isTime && "Asia/Tokyo" == shown, QString("time axis %1, zone %2").arg(isTime).arg(QString(shown)));
  }

  {
    const QString name = "Show Labels is enabled in the menu of a details graph with elevation";
    QStringList has;
    for (qint32 i = 0; i < plots.size(); i++) {
      emit plots[i]->sigMenuAboutToShow(NOFLOAT);
      const QList<QAction*>& entries = plots[i]->getMenu()->actions();
      for (const QAction* action : entries) {
        if ("actionShowWptLabels" == action->objectName() && action->isEnabled()) {
          has << QString::number(i + 1);
        }
      }
    }
    verdict(name, has == QStringList{"1"}, "graphs with it: " + has.join(' '));
  }
}

/**
   The graph dialog and the limits dialog of details graph 2: the graph follows each change, Cancel restores it and OK
   stores it. Leaves the scenario and the limits as they were.
 */
void checkGraphDialogs(CGisItemTrk& trk, CPlotWidget* plot1) {
  using YSide = CPlotData::YSide;
  const QString& ele = CKnownExtension::internalEle;
  const QString& speed = CKnownExtension::internalSpeedDist;
  const QString lacking = "gpxtpx:hr";

  CPlotWidget* plot = plot1->parentWidget()->findChild<CPlotWidget*>("plotGraph2");
  CPlotController* controller = (nullptr == plot) ? nullptr : plot->findChild<CPlotController*>();
  QAction* actionSetup = (nullptr == plot) ? nullptr : plot->findChild<QAction*>("actionGraphSetup");
  QAction* actionLimits = (nullptr == plot) ? nullptr : plot->findChild<QAction*>("actionGraphLimits");
  if (nullptr == controller || nullptr == actionSetup || nullptr == actionLimits) {
    verdict("the graph dialog changes a details graph", false, "graph 2 or its menu entries are missing");
    return;
  }

  CDetailsTrk* details = detailsOf(plot1);
  const CTrkScenario scenarioBefore = details->getScenario();

  // the action returns once its dialog is closed; one left open by use is cancelled
  const auto withDialog = [plot](QAction* action, const std::function<void(QDialog&)>& use) {
    bool used = false;
    QTimer::singleShot(200, plot, [&use, &used]() {
      QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (nullptr == dialog) {
        return;
      }
      use(*dialog);
      used = true;
      // a reject() after OK would turn the result
      if (dialog->isVisible()) {
        dialog->reject();
      }
    });
    action->trigger();
    settle(60);
    return used;
  };
  const auto child = [](QDialog& dialog, const QString& name) {
    QAbstractButton* button = dialog.findChild<QAbstractButton*>(name);
    if (nullptr == button) {
      qWarning() << "shoot: no button" << name;
    }
    return button;
  };
  const auto press = [&child](QDialog& dialog, const QString& name) {
    if (QAbstractButton* button = child(dialog, name); nullptr != button) {
      button->click();
      settle(60);
    }
  };
  const auto okButton = [](QDialog& dialog) {
    return dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
  };
  const auto shown = [plot, controller]() {
    QStringList list = controller->getSetup().toStringList();
    list << QString("lines %1").arg(plot->getData().series().size());
    list << QString("ranges %1").arg(plot->getData().xranges.size());
    return list.join(' ');
  };

  {
    const QString name = "a details graph follows the graph dialog, and Cancel restores it";
    const CPlotSetup before{{{speed}}};
    controller->setSetup(before, true);
    const bool hadActivities = !plot->getData().xranges.isEmpty();
    QString added, filled, plain;
    const bool used = withDialog(actionSetup, [&](QDialog& dialog) {
      press(dialog, "check_" + ele);
      added = shown();
      press(dialog, "radioFilled_" + ele);
      filled = shown();
      if (QComboBox* combo = dialog.findChild<QComboBox*>("comboActivities"); nullptr != combo) {
        combo->setCurrentIndex(qint32(CPlotSetup::Activities::eNone));
        settle(60);
      }
      plain = shown();
    });
    const bool ok = used && hadActivities &&
                    added.startsWith(QString("distance activity line L%1 R%2 lines 2").arg(speed, ele)) &&
                    filled.startsWith(QString("distance activity line R%2 L%1 lines 2").arg(speed, ele)) &&
                    plain.startsWith("distance no activities") && plain.endsWith("ranges 0");
    verdict(name, ok && controller->getSetup() == before,
            QString("%1 | %2 | %3 | then %4").arg(added, filled, plain, shown()));
  }

  {
    const QString name = "a value's colour is chosen in the graph dialog, and Fill without a fill is the line";
    const CPlotSetup before{{{speed}}};
    controller->setSetup(before, true);
    QString chosen;
    qint32 colorDrawn = -1;
    bool isOffUnshown = false, isFillLine = false;
    const bool used = withDialog(actionSetup, [&](QDialog& dialog) {
      QToolButton* button = dialog.findChild<QToolButton*>("buttonColor_" + speed);
      QToolButton* buttonUnshown = dialog.findChild<QToolButton*>("buttonColor_" + ele);
      isOffUnshown = nullptr != buttonUnshown && !buttonUnshown->isEnabled();
      if (nullptr != button && nullptr != button->menu()) {
        const QList<QAction*>& entries = button->menu()->actions();
        for (QAction* action : entries) {
          if (action->data().toInt() == 4) {
            action->trigger();
            settle(60);
            break;
          }
        }
      }
      chosen = shown();
      colorDrawn = plot->getData().series().isEmpty() ? -1 : plot->getData().series().first().colorIdx;

      if (QComboBox* combo = dialog.findChild<QComboBox*>("comboActivities"); nullptr != combo) {
        combo->setCurrentIndex(qint32(CPlotSetup::Activities::eFill));
        settle(60);
        press(dialog, "radioNoFill");
        isFillLine = plot->getData().isXRangeLine && !plot->getData().xranges.isEmpty();
      }
    });
    const bool ok = used && isOffUnshown && chosen.startsWith(QString("distance activity line 4L%1").arg(speed)) &&
                    colorDrawn == 4 && isFillLine;
    verdict(name, ok && controller->getSetup() == before,
            QString("%1, drawn %2 | unshown off %3, fill without a fill a line %4")
                .arg(chosen)
                .arg(colorDrawn)
                .arg(isOffUnshown)
                .arg(isFillLine));
  }

  {
    const QString name = "Cancel in the graph dialog restores the zoom of the only graph over time";
    CPlotWidget* plotTime = plot1->parentWidget()->findChild<CPlotWidget*>("plotGraph3");
    const CPlotData::extent_t extent = plotTime->getData().xExtent();
    plotTime->setXView({extent.min, (extent.min + extent.max) / 2});
    const qreal viewMax = plotTime->xView().max;
    bool isReset = false;
    const bool used = withDialog(plotTime->findChild<QAction*>("actionGraphSetup"), [&](QDialog& dialog) {
      press(dialog, "check_" + ele);
      isReset = plotTime->xView().max > viewMax;
    });
    verdict(name,
            used && isReset && plotTime->getData().xKind == CPlotAxis::Kind::eTime && viewMax < extent.max &&
                plotTime->xView().max == viewMax,
            QString("reset by the dialog %1, then %2 of %3").arg(isReset).arg(plotTime->xView().max).arg(viewMax));
    plotTime->setXView(extent);
  }

  {
    const QString name = "the graph dialog stores the graph in the scenario with OK, and refuses one without a value";
    controller->setSetup({{{speed}}}, true);
    bool isRefused = false;
    const bool used = withDialog(actionSetup, [&](QDialog& dialog) {
      press(dialog, "check_" + speed);
      isRefused = !okButton(dialog)->isEnabled() && plot->getData().series().isEmpty();
      press(dialog, "check_" + ele);
      okButton(dialog)->click();
    });
    const CPlotSetup setupStored = details->getScenario().partAt(2, 0)->setup;
    verdict(name,
            used && isRefused && controller->getSetup() == CPlotSetup{{{ele}}} && setupStored == CPlotSetup{{{ele}}},
            QString("refused %1, stored %2").arg(isRefused).arg(setupStored.toStringList().join(' ')));

    CTrackData data = trk.getTrackData();
    CGisItemTrk other(data, nullptr);
    const CPlotSetup setupOther = CDetailsTrk(other).getScenario().partAt(2, 0)->setup;
    verdict("the graphs of one track do not change those of another", setupOther == CPlotSetup{{{speed}}},
            setupOther.toStringList().join(' '));
  }

  {
    const QString name = "the graph dialog leaves out a value the track lacks, which blocks no axis";
    // two units the track lacks, one on each side
    controller->setSetup({{{lacking, YSide::eLeft}, {"gpxtpx:atemp", YSide::eRight}}}, true);
    emit plot->sigMenuAboutToShow(NOFLOAT);
    const bool hasLimits = actionLimits->isEnabled();
    bool isListed = true;
    bool isFree = false;
    const bool used = withDialog(actionSetup, [&](QDialog& dialog) {
      isListed = nullptr != dialog.findChild<QAbstractButton*>("check_" + lacking);
      isFree = child(dialog, "check_" + ele)->isEnabled() && !okButton(dialog)->isEnabled();
      press(dialog, "check_" + ele);
      okButton(dialog)->click();
    });
    verdict(name, used && !isListed && isFree && !hasLimits && controller->getSetup() == CPlotSetup{{{ele}}},
            QString("listed %1, free %2, limits %3, %4").arg(isListed).arg(isFree).arg(hasLimits).arg(shown()));
  }

  {
    const QString name = "the limits dialog sets the limits of each value, for every graph that shows it";
    controller->setSetup({{{speed, YSide::eLeft}, {ele, YSide::eRight}}}, true);
    emit plot->sigMenuAboutToShow(NOFLOAT);
    CLimit& limit = trk.getGraphLimit(ele);
    const CLimit::mode_e mode = limit.getMode();
    bool isAuto = false;
    bool hasSpeed = false;
    QString range;
    const bool used = withDialog(actionLimits, [&](QDialog& dialog) {
      hasSpeed = nullptr != dialog.findChild<QCheckBox*>("checkOnlyTrack_" + speed);
      QCheckBox* check = dialog.findChild<QCheckBox*>("checkOnlyTrack_" + ele);
      QDoubleSpinBox* spinMin = dialog.findChild<QDoubleSpinBox*>("spinMin_" + ele);
      QDoubleSpinBox* spinMax = dialog.findChild<QDoubleSpinBox*>("spinMax_" + ele);
      if (nullptr == check || nullptr == spinMin || nullptr == spinMax) {
        return;
      }
      const bool isFollowing = !check->isChecked();
      limit.setMin(120);
      check->click();
      const bool isStaying =
          limit.getMode() == CLimit::eModeUser && limit.getMinSet() == 120 && spinMin->value() == 120;
      check->click();
      limit.setMin(NOFLOAT);
      check->click();
      // steps start at the range of the data, and an empty input is automatic
      spinMin->stepUp();
      const bool isRange = spinMin->value() == trk.getMin(ele);
      QLineEdit* edit = spinMin->findChild<QLineEdit*>();
      edit->selectAll();
      QTest::keyClick(edit, Qt::Key_Delete);
      const bool isHint = edit->text().isEmpty() && edit->placeholderText() == "auto";
      QTest::keyClick(edit, Qt::Key_Return);
      // a click and a number, nothing to select or to delete first
      const bool isCleared = limit.getMinSet() == NOFLOAT;
      QTest::mouseClick(edit, Qt::LeftButton);
      QTest::keyClicks(edit, "150");
      QTest::keyClick(edit, Qt::Key_Return);
      const bool isTyped = limit.getMinSet() == 150;
      edit->clear();
      QTest::keyClick(edit, Qt::Key_Return);
      isAuto = isFollowing && isStaying && isRange && isHint && isCleared && isTyped && spinMin->text().isEmpty() &&
               spinMax->text().isEmpty() && limit.getMinSet() == NOFLOAT;
      spinMin->setValue(100);
      spinMax->setValue(4000);
      settle(60);
      const auto add = [&range](const CPlotWidget* widget, YSide side) {
        const CPlotData& data = widget->getData();
        const qreal scale = (side == YSide::eLeft) ? data.yAxisLeft.scale : data.yAxisRight.scale;
        range += QString("%1..%2 ")
                     .arg(qRound(widget->yView(side).min * scale))
                     .arg(qRound(widget->yView(side).max * scale));
      };
      add(plot1, YSide::eLeft);
      add(plot, YSide::eRight);
    });
    verdict(name, used && hasSpeed && isAuto && range == "100..4000 100..4000 ",
            QString("speed %1, automatic %2, %3").arg(hasSpeed).arg(isAuto).arg(range));
    limit.setMin(NOFLOAT);
    limit.setMax(NOFLOAT);
    limit.setMode(mode);
  }

  {
    const QString name = "the limits dialog starts with the range of the slope in percent";
    const QString& slope = CKnownExtension::internalSlope;
    const IUnit::slope_mode_e mode = IUnit::getSlopeMode();
    const auto maxIn = [&](IUnit::slope_mode_e modeShown) {
      IUnit::setSlopeMode(modeShown);
      controller->setSetup({{{slope}}}, true);
      qreal max = NOFLOAT;
      withDialog(actionLimits, [&](QDialog& dialog) {
        if (QDoubleSpinBox* spin = dialog.findChild<QDoubleSpinBox*>("spinMax_" + slope); nullptr != spin) {
          spin->stepUp();
          max = spin->value();
          spin->setValue(spin->minimum());
        }
      });
      return max;
    };
    const qreal degrees = maxIn(IUnit::eSlopeDegrees);
    const qreal percent = maxIn(IUnit::eSlopePercent);
    const qreal drawn = plot->getData().yExtent(YSide::eLeft).max;
    IUnit::setSlopeMode(mode);
    verdict(name,
            degrees > 0 && qAbs(percent - qTan(qDegreesToRadians(degrees)) * 100) < 0.1 && qAbs(percent - drawn) < 0.1,
            QString("%1 degrees, %2 percent, drawn %3").arg(degrees).arg(percent).arg(drawn));
  }

  {
    const QString name = "Show Labels switched in one details graph is switched in all";
    QList<QAction*> actions;
    for (const char* graph : {"plotGraph1", "plotGraph2", "plotGraph3"}) {
      const QList<QAction*>& entries = plot1->parentWidget()->findChild<CPlotWidget*>(graph)->getMenu()->actions();
      for (QAction* action : entries) {
        if ("actionShowWptLabels" == action->objectName()) {
          actions << action;
        }
      }
    }
    const auto areAll = [&actions](bool on) {
      return std::all_of(actions.cbegin(), actions.cend(), [on](const QAction* a) { return a->isChecked() == on; });
    };
    const bool before = plot1->getStyle().showMarkerLabels;
    plot1->findChild<CPlotController*>()->setShowLabels(!before);
    const bool isSwitched = areAll(!before) && plot->getStyle().showMarkerLabels == !before;
    plot1->findChild<CPlotController*>()->setShowLabels(before);
    verdict(name, 3 == actions.size() && isSwitched && areAll(before), QString("%1 actions").arg(actions.size()));
  }

  details->setScenario(scenarioBefore);
  settle(60);
}

/** The arrange dialog: the details follow each change, Cancel restores them and OK keeps the scenario */
void checkArrangeDialog(CPlotWidget* plot1) {
  using Part = CTrkScenario::Part;
  CDetailsTrk* details = detailsOf(plot1);
  const CTrkScenario before = details->getScenario();
  QAction* actionArrange = details->findChild<QAction*>("actionArrange");
  if (nullptr == actionArrange) {
    verdict("the arrange dialog opens from the header", false, "the header lacks its button");
    return;
  }

  const auto withDialog = [details, actionArrange](const std::function<void(QDialog&)>& use) {
    bool used = false;
    QTimer::singleShot(200, details, [&use, &used]() {
      QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (nullptr == dialog) {
        return;
      }
      used = nullptr != dialog->findChild<QTableWidget*>("tableGrid");
      if (used) {
        use(*dialog);
      }
      if (dialog->isVisible()) {
        dialog->reject();
      }
    });
    actionArrange->trigger();
    settle(60);
    return used;
  };
  const auto select = [](QDialog& dialog, const QRect& cells) {
    QTableWidget* table = dialog.findChild<QTableWidget*>("tableGrid");
    table->clearSelection();
    table->setRangeSelected({cells.top(), cells.left(), cells.bottom(), cells.right()}, true);
  };
  const auto press = [](QDialog& dialog, const char* name) {
    QPushButton* button = dialog.findChild<QPushButton*>(name);
    const bool isEnabled = button->isEnabled();
    button->click();
    settle(20);
    return isEnabled;
  };
  // the entry of the menu "Set part"
  const auto place = [](QDialog& dialog, const QString& text) {
    QMenu* menu = dialog.findChild<QPushButton*>("pushPlace")->menu();
    emit menu->aboutToShow();
    const QList<QAction*>& entries = menu->actions();
    for (QAction* action : entries) {
      if (action->text() == text) {
        action->trigger();
        break;
      }
    }
    settle(20);
  };

  {
    QString blocked;
    QStringList wrong;
    const auto expect = [&wrong](bool ok, const char* what) {
      if (!ok) {
        wrong << what;
      }
    };
    const bool used = withDialog([&](QDialog& dialog) {
      QSpinBox* spinRows = dialog.findChild<QSpinBox*>("spinRows");
      QSpinBox* spinColumns = dialog.findChild<QSpinBox*>("spinColumns");
      const QLabel* labelBlocked = dialog.findChild<QLabel*>("labelBlocked");
      const auto at = [details](qint32 row, qint32 column) { return details->getScenario().partAt(row, column); };

      spinRows->setValue(7);
      blocked = labelBlocked->text();
      expect(spinRows->value() == 8 && blocked.contains("Track points") && blocked.contains("Track point information"),
             "a used row blocks");
      spinColumns->setValue(9);
      expect(spinColumns->value() == 10 && labelBlocked->text().contains("Map"), "a used column blocks");
      blocked += " " + labelBlocked->text();
      spinRows->setValue(10);
      spinColumns->setValue(12);
      expect(details->getScenario().rows() == 10 && details->getScenario().columns() == 12, "rows and columns added");
      expect(labelBlocked->text().isEmpty(), "the hint goes");

      select(dialog, {0, 8, 4, 2});
      place(dialog, "New graph");
      expect(nullptr != at(9, 3) && at(9, 3)->graphId == 4 && at(9, 3)->setup.values.isEmpty(), "new graph");
      expect(nullptr != details->findChild<CPlotWidget*>("plotGraph4"), "new graph shown");

      select(dialog, {8, 1, 1, 1});
      expect(press(dialog, "pushTakeOut") && nullptr == at(0, 7), "map taken out");
      expect(dialog.findChild<QListWidget*>("listUnused")->count() == 4, "map in the list");

      QTableWidget* table = dialog.findChild<QTableWidget*>("tableGrid");
      const auto rectOf = [table](const QRect& cells) {
        return table->visualRect(table->model()->index(cells.y(), cells.x()));
      };
      const auto dragTo = [table](const QPoint& from, const QPoint& to) {
        QWidget* w = table->viewport();
        CShotSynth::mouse(QTest::MouseMove, w, Qt::NoButton, Qt::NoModifier, from);
        const Qt::CursorShape shape = w->cursor().shape();
        CShotSynth::mouse(QTest::MousePress, w, Qt::LeftButton, Qt::NoModifier, from);
        for (qint32 i = 1; i <= 10; i++) {
          const QPoint& pos = from + (to - from) * i / 10;
          QMouseEvent e(QEvent::MouseMove, pos, w->mapToGlobal(pos), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
          QApplication::sendEvent(w, &e);
        }
        CShotSynth::mouse(QTest::MouseRelease, w, Qt::LeftButton, Qt::NoModifier, to);
        settle(20);
        return shape;
      };
      const auto isGraph1At = [&](const QRect& cells) {
        const CTrkScenario::part_t* part = at(cells.y(), cells.x());
        return nullptr != part && part->graphId == 1 && part->cells == cells &&
               part->setup == before.partAt(0, 0)->setup;
      };
      const auto key = [table](Qt::Key key, Qt::KeyboardModifier modifier, qint32 count = 1) {
        for (qint32 i = 0; i < count; i++) {
          QTest::keyClick(table, key, modifier);
        }
      };
      const Qt::CursorShape middle = dragTo(rectOf({0, 0, 7, 2}).center(), rectOf({0, 2, 7, 2}).center());
      expect(middle == Qt::OpenHandCursor && isGraph1At({0, 2, 7, 2}) && nullptr != at(0, 0) && at(0, 0)->graphId == 2,
             "graphs 1 and 2 swapped");
      dragTo(rectOf({0, 2, 7, 2}).center(), rectOf({7, 4, 3, 1}).center());
      expect(isGraph1At({7, 4, 3, 1}) && nullptr != at(2, 0) && at(2, 0)->cells == QRect(0, 2, 7, 2) &&
                 at(2, 0)->type == Part::eSummary,
             "graph 1 and the summary swapped with their sizes");
      dragTo(rectOf({7, 4, 3, 1}).center(), rectOf({0, 2, 7, 2}).center());
      dragTo(rectOf({0, 2, 7, 2}).center(), rectOf({0, 0, 7, 2}).center());
      expect(isGraph1At({0, 0, 7, 2}), "graph 1 swapped back");
      dragTo(rectOf({0, 0, 7, 2}).center(), rectOf({7, 9, 1, 1}).center());
      expect(isGraph1At({4, 8, 7, 2}), "graph 1 dragged across other parts, with its values");
      key(Qt::Key_Left, Qt::ShiftModifier, 2);
      dragTo(rectOf({4, 8, 5, 2}).center(), rectOf({9, 0, 1, 1}).center());
      key(Qt::Key_Down, Qt::ShiftModifier, 2);
      expect(isGraph1At({7, 0, 5, 4}), "graph 1 resized and dragged back");
      select(dialog, {0, 0, 7, 2});
      place(dialog, "Map");
      expect(nullptr != at(0, 0) && at(0, 0)->type == Part::eMap, "map placed");

      const QPoint inset(2, 2);
      const Qt::CursorShape corner =
          dragTo(rectOf({0, 0, 7, 2}).bottomRight() - inset, rectOf({0, 0, 7, 2}).topLeft() + QPoint(90, 25));
      expect(corner == Qt::SizeFDiagCursor && at(0, 0)->cells == QRect(0, 0, 2, 1), "corner dragged to 2 x 1");
      const QRect& small = rectOf({0, 0, 2, 1});
      dragTo({small.right() - 2, small.center().y()}, {table->viewport()->width() - 5, small.center().y()});
      expect(at(0, 0)->cells == QRect(0, 0, 7, 1), "a dragged edge stops at the next part");
      key(Qt::Key_Down, Qt::ShiftModifier);
      key(Qt::Key_Left, Qt::ShiftModifier);
      key(Qt::Key_Down, Qt::ShiftModifier);
      expect(at(0, 0)->cells == QRect(0, 0, 6, 2), "resized by keys");
      key(Qt::Key_Right, Qt::ControlModifier, 3);
      expect(nullptr == at(0, 0) && at(0, 1)->cells == QRect(1, 0, 6, 2), "moved by keys up to the next part");
      key(Qt::Key_Left, Qt::ControlModifier, 3);
      expect(nullptr != at(0, 0) && at(0, 0)->cells == QRect(0, 0, 6, 2), "moved by keys to the end of the grid");
      dragTo(rectOf({4, 8, 1, 1}).center(), rectOf({6, 9, 1, 1}).center());
      const QList<QTableWidgetSelectionRange>& ranges = table->selectedRanges();
      expect(dialog.findChild<QPushButton*>("pushPlace")->isEnabled() && ranges.size() == 1 &&
                 ranges.first().columnCount() == 3 && ranges.first().rowCount() == 2,
             "empty cells selected by dragging");

      const QList<qint32> columns = details->getScenario().columnStretch();
      QHeaderView* header = table->horizontalHeader();
      header->resizeSection(0, header->sectionSize(0) * 3 / 2);
      const QList<qint32>& dragged = details->getScenario().columnStretch();
      expect(dragged[0] > columns[0] && dragged[0] + dragged[1] == columns[0] + columns[1] &&
                 dragged.mid(2) == columns.mid(2),
             "only the neighbour follows a dragged column");

      dialog.findChild<QCheckBox*>("checkReadout")->click();
      expect(!details->findChild<QWidget*>("widgetReadout")->isVisible(), "readout hidden");
      settle(60);
    });
    verdict("the details follow the arrange dialog", used && wrong.isEmpty(), wrong.join(", ") + " | " + blocked);
    verdict("Cancel in the arrange dialog restores the details",
            details->getScenario() == before && nullptr == details->findChild<CPlotWidget*>("plotGraph4"), "");
  }

  {
    QStringList wrong;
    const auto expect = [&wrong](bool ok, const char* what) {
      if (!ok) {
        wrong << what;
      }
    };
    const bool used = withDialog([&](QDialog& dialog) {
      QTableWidget* table = dialog.findChild<QTableWidget*>("tableGrid");
      QWidget* viewport = table->viewport();
      const auto rectOf = [table](qint32 row, qint32 column) {
        return table->visualRect(table->model()->index(row, column));
      };
      const auto moveTo = [viewport](const QPoint& pos) {
        QMouseEvent e(QEvent::MouseMove, pos, viewport->mapToGlobal(pos), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(viewport, &e);
      };
      const auto at = [details](qint32 row, qint32 column) { return details->getScenario().partAt(row, column); };

      const QPoint& graph1 = rectOf(0, 0).center();
      CShotSynth::mouse(QTest::MousePress, viewport, Qt::LeftButton, Qt::NoModifier, graph1);
      moveTo(rectOf(0, 7).center());
      expect(at(0, 0)->type == Part::eMap && at(0, 7)->graphId == 1, "the details follow while dragging");
      moveTo(graph1);
      expect(details->getScenario() == before, "dragged back");
      CShotSynth::mouse(QTest::MouseRelease, viewport, Qt::LeftButton, Qt::NoModifier, graph1);
      expect(details->getScenario() == before, "nothing changed after dragging back");

      dialog.findChild<QSpinBox*>("spinRows")->setValue(20);
      dialog.findChild<QSpinBox*>("spinColumns")->setValue(20);
      settle(20);
      select(dialog, {19, 19, 1, 1});
      const QPoint& last = rectOf(19, 19).center();
      QContextMenuEvent event(QContextMenuEvent::Mouse, last, viewport->mapToGlobal(last));
      QApplication::sendEvent(viewport, &event);
      QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      expect(nullptr != menu && menu == dialog.findChild<QPushButton*>("pushPlace")->menu(), "menu of the empty cells");
      if (nullptr != menu) {
        menu->actions().constLast()->trigger();
        menu->close();
      }
      settle(20);
      expect(nullptr != at(19, 19) && at(19, 19)->cells == QRect(19, 19, 1, 1), "graph in one of 20 x 20 cells");

      const QPoint& corner = rectOf(19, 19).topLeft();
      CShotSynth::mouse(QTest::MousePress, viewport, Qt::LeftButton, Qt::NoModifier, corner);
      moveTo(rectOf(12, 13).topLeft());
      CShotSynth::mouse(QTest::MouseRelease, viewport, Qt::LeftButton, Qt::NoModifier, rectOf(12, 13).topLeft());
      expect(nullptr != at(19, 19) && at(19, 19)->cells == QRect(13, 12, 7, 8), "resized by its corner");
      settle(60);
    });
    verdict("the arrange dialog undoes a drag back, and works with 20 x 20 cells",
            used && wrong.isEmpty() && details->getScenario() == before, wrong.join(", "));
  }

  {
    QStringList wrong;
    const auto expect = [&wrong](bool ok, const char* what) {
      if (!ok) {
        wrong << what;
      }
    };
    bool isClosedByUse = false;
    const bool used = withDialog([&](QDialog& dialog) {
      QTableWidget* table = dialog.findChild<QTableWidget*>("tableGrid");
      QWidget* viewport = table->viewport();
      const auto rectOf = [table](qint32 row, qint32 column) {
        return table->visualRect(table->model()->index(row, column));
      };
      const auto moveTo = [viewport](const QPoint& pos, Qt::MouseButtons buttons) {
        QMouseEvent e(QEvent::MouseMove, pos, viewport->mapToGlobal(pos), Qt::NoButton, buttons, Qt::NoModifier);
        QApplication::sendEvent(viewport, &e);
      };
      const QPoint& graph1 = rectOf(0, 0).center();
      const QPoint& graph2 = rectOf(2, 0).center();

      CShotSynth::mouse(QTest::MousePress, viewport, Qt::LeftButton, Qt::NoModifier, graph1);
      moveTo(graph2, Qt::LeftButton);
      expect(details->getScenario() != before, "dragged");
      QContextMenuEvent event(QContextMenuEvent::Mouse, graph2, viewport->mapToGlobal(graph2));
      QApplication::sendEvent(viewport, &event);
      expect(nullptr == QApplication::activePopupWidget(), "no menu while dragging");
      QTest::keyClick(table, Qt::Key_Escape);
      expect(dialog.isVisible() && details->getScenario() == before, "Esc ends the drag only");

      // another part, a second press on the same one is a double click
      const QPoint& map = rectOf(0, 7).center();
      CShotSynth::mouse(QTest::MousePress, viewport, Qt::LeftButton, Qt::NoModifier, map);
      moveTo(map, Qt::NoButton);
      moveTo(graph2, Qt::LeftButton);
      expect(details->getScenario() == before, "a drag ends without its release");

      QSpinBox* spinRows = dialog.findChild<QSpinBox*>("spinRows");
      spinRows->setFocus();
      spinRows->selectAll();
      QTest::keyClicks(spinRows, "5");
      QTest::keyClick(spinRows, Qt::Key_Return);
      expect(
          dialog.isVisible() && spinRows->value() == 8 && !dialog.findChild<QLabel*>("labelBlocked")->text().isEmpty(),
          "Enter in a number keeps the dialog open");
      table->setFocus();
      QTest::keyClick(table, Qt::Key_Return);
      expect(dialog.isVisible(), "Enter in the table keeps the dialog open");
      QTest::keyClick(table, Qt::Key_Tab);
      expect(dialog.isVisible() && !table->hasFocus(), "Tab leaves the table");

      emit table->horizontalHeader()->sectionHandleDoubleClicked(1);
      expect(details->getScenario() == before, "a double click on a header's divider changes nothing");
      isClosedByUse = !dialog.isVisible();
    });
    verdict("the arrange dialog survives an interrupted drag, Enter and Tab", used && !isClosedByUse && wrong.isEmpty(),
            wrong.join(", "));
  }

  {
    const auto graph = [details](const char* name) { return details->findChild<CPlotWidget*>(name); };
    const CPlotData::extent_t extent = graph("plotGraph3")->getData().xExtent();
    graph("plotGraph3")->setXView({extent.min, (extent.min + extent.max) / 2});
    const CPlotData::extent_t view = graph("plotGraph3")->xView();
    const bool used = withDialog([&](QDialog& dialog) {
      select(dialog, {0, 4, 1, 1});
      press(dialog, "pushTakeOut");
    });
    const CPlotData::extent_t after = graph("plotGraph3")->xView();
    verdict("Cancel in the arrange dialog restores the zoom of a graph taken out",
            used && view.max < extent.max && after.min == view.min && after.max == view.max,
            QString("%1 then %2").arg(view.max).arg(after.max));
    graph("plotGraph3")->setXView(extent);
  }

  {
    CPlotWidget* plot = details->findChild<CPlotWidget*>("plotGraph2");
    click(plot, plot->getGraphArea().center().toPoint());
    settle(400);
    const bool isOff = !actionArrange->isEnabled();
    CTrkScenario changed = before;
    changed.remove(changed.indexAt(2, 0));
    details->setScenario(changed);
    settle(60);
    verdict("no arranging while a range is selected, and a graph with a started range can go",
            isOff && actionArrange->isEnabled(),
            QString("off %1 on again %2").arg(isOff).arg(actionArrange->isEnabled()));
    details->setScenario(before);
    settle(60);
  }

  {
    const CPlotSetup setup{{{CKnownExtension::internalEle}}};
    bool isSelected = false, isFollowing = false, isRestored = false, isStored = false;
    QStringList entries;
    const auto graph2 = [details]() { return details->getScenario().partAt(2, 0)->setup; };
    const auto editGraph = [&](QDialog& dialog, bool ok, const std::function<void()>& open) {
      QTimer::singleShot(200, &dialog, [&, ok]() {
        QDialog* dialogGraph = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (nullptr == dialogGraph || dialogGraph == &dialog) {
          return;
        }
        for (const QString& key : {CKnownExtension::internalSpeedDist, CKnownExtension::internalEle}) {
          if (QAbstractButton* button = dialogGraph->findChild<QAbstractButton*>("check_" + key)) {
            button->click();
          }
        }
        isFollowing = graph2() == setup;
        dialogGraph->findChild<QDialogButtonBox*>()
            ->button(ok ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)
            ->click();
      });
      open();
    };
    const bool used = withDialog([&](QDialog& dialog) {
      QTableWidget* table = dialog.findChild<QTableWidget*>("tableGrid");
      const QPoint& pos = table->visualItemRect(table->item(2, 0)).center();
      click(table->viewport(), pos);
      isSelected = dialog.findChild<QPushButton*>("pushEditGraph")->isEnabled() &&
                   dialog.findChild<QPushButton*>("pushTakeOut")->isEnabled() &&
                   !dialog.findChild<QPushButton*>("pushPlace")->isEnabled();

      QContextMenuEvent event(QContextMenuEvent::Mouse, pos, table->viewport()->mapToGlobal(pos));
      QApplication::sendEvent(table->viewport(), &event);
      if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
        const QList<QAction*>& actions = menu->actions();
        for (const QAction* action : actions) {
          entries << action->text();
        }
        menu->close();
      }
      settle(20);

      editGraph(dialog, false, [&]() { press(dialog, "pushEditGraph"); });
      isRestored = isFollowing && graph2() == before.partAt(2, 0)->setup;
      isFollowing = false;
      editGraph(dialog, true, [&]() {
        click(table->viewport(), pos);
        CShotSynth::mouse(QTest::MouseDClick, table->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        settle(20);
      });
      isStored = isFollowing && graph2() == setup;
    });
    verdict("a graph clicked in the arrange dialog can be edited, and has a menu",
            used && isSelected && isRestored && isStored && entries.size() == 2 && details->getScenario() == before,
            QString("selected %1 restored %2 stored %3 menu %4")
                .arg(isSelected)
                .arg(isRestored)
                .arg(isStored)
                .arg(entries.join(", ")));
  }

  {
    const bool used = withDialog([&](QDialog& dialog) {
      dialog.findChild<QSpinBox*>("spinRows")->setValue(12);
      dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    verdict("OK in the arrange dialog keeps the scenario", used && details->getScenario().rows() == 12, "");
  }
  details->setScenario(before);
  settle(60);
}

/** The details with other scenarios than the default one, which they show again at the end */
void checkScenarios(CPlotWidget* plot1) {
  using Part = CTrkScenario::Part;
  CDetailsTrk* details = detailsOf(plot1);
  const CTrkScenario before = details->getScenario();
  const QStringList names = {"widgetReadout", "plotGraph1",  "plotGraph2",  "plotGraph3",          "plotTrack",
                             "plotGraph4",    "partSummary", "partComment", "frameTrackPointInfo", "widgetTrackPoints"};
  const auto geometries = [details, &names]() {
    QStringList list;
    for (const QString& name : names) {
      const QWidget* widget = details->findChild<QWidget*>(name);
      if (nullptr != widget && widget->isVisible()) {
        const QRect& rect = widget->geometry();
        list << QString("%1 %2,%3 %4x%5").arg(name).arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
      }
    }
    return list.join(", ");
  };
  const QString geometryBefore = geometries();

  {
    const QString name = "the details show a scenario with a fourth graph, without the map and the readout";
    CTrkScenario scenario = before;
    scenario.remove(scenario.indexAt(0, 7));
    scenario.place(Part::eGraph, {7, 0, 3, 4});
    scenario.setReadoutShown(false);
    details->setScenario(scenario);
    settle(60);
    const CPlotWidget* plot4 = details->findChild<CPlotWidget*>("plotGraph4");
    const bool ok = nullptr != plot4 && plot4->isVisible() && plot4->getData().series().isEmpty() &&
                    !details->findChild<QWidget*>("plotTrack")->isVisible() &&
                    !details->findChild<QWidget*>("widgetReadout")->isVisible() &&
                    details->findChild<CPlotWidget*>("plotGraph1") == plot1;
    verdict(name, ok, geometries());

    const QString hintEmpty = plot4->getData().hint;
    scenario.setGraphSetup(4, {{{"gpxtpx:hr"}}});
    details->setScenario(scenario);
    verdict("a graph without values hints at selecting them, one whose value the track lacks does not",
            !hintEmpty.isEmpty() && plot4->getData().hint.isEmpty() && plot4->getData().series().isEmpty(), hintEmpty);
  }

  {
    const QString name = "a part in one cell of a 20 x 20 grid is small, and empty cells keep their size";
    CTrkScenario scenario = before;
    for (const QPoint& cell : {QPoint(0, 2), QPoint(0, 4), QPoint(0, 6), QPoint(7, 0), QPoint(7, 4), QPoint(7, 6)}) {
      scenario.remove(scenario.indexAt(cell.y(), cell.x()));
    }
    scenario.setRows(20);
    scenario.setColumns(20);
    scenario.move(scenario.indexAt(0, 0), {19, 19, 1, 1});
    details->setScenario(scenario);
    settle(60);
    const QSize size = plot1->size();
    const bool isShare = qAbs(size.width() - details->width() / 20) < 10 && size.height() < details->height() / 20 + 5;
    verdict(name, isShare && plot1->x() > details->width() * 9 / 10,
            QString("%1 of %2x%3").arg(geometries()).arg(details->width()).arg(details->height()));
  }

  {
    const QString name = "the details show the default scenario as before, after others";
    details->setScenario(before);
    settle(60);
    const bool isGone = nullptr == details->findChild<CPlotWidget*>("plotGraph4");
    verdict(name, isGone && geometries() == geometryBefore,
            QString("%1 | before %2").arg(geometries(), geometryBefore));
  }
}

/** The scenarios in the header, with the details of two tracks; "Standard" is shown again at the end */
void checkStoredScenarios(CGisItemTrk& trk, CPlotWidget* plot1) {
  using Part = CTrkScenario::Part;
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QTemporaryDir dir;
  scenarios.setFolder(dir.path());
  const CTrkScenario standard = scenarios.get(CTrkScenarioStore::kStandard).scenario;

  CTrackData data = trk.getTrackData();
  CGisItemTrk trkOther(data, nullptr);
  CDetailsTrk* details = detailsOf(plot1);
  CDetailsTrk other(trkOther);
  const auto shown = [](const CDetailsTrk& d) { return d.findChild<QComboBox*>("comboScenario")->currentText(); };
  const auto action = [](const CDetailsTrk& d, const QString& name) { return d.findChild<QAction*>(name); };
  const auto select = [](const CDetailsTrk& d, const QString& name) {
    QComboBox* combo = d.findChild<QComboBox*>("comboScenario");
    const int idx = combo->findText(name);
    combo->setCurrentIndex(idx);
    emit combo->activated(idx);
  };
  /* trigger the entry, answer its dialog, and look if there was one */
  const auto answer = [&](const CDetailsTrk& d, const QString& name, const QString& text) {
    bool isAnswered = false;
    QTimer::singleShot(200, details, [&isAnswered, &text]() {
      QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (QInputDialog* input = qobject_cast<QInputDialog*>(dialog)) {
        input->setTextValue(text);
        input->accept();
      } else if (QMessageBox* box = qobject_cast<QMessageBox*>(dialog)) {
        box->button(QMessageBox::Yes)->click();
      } else if (nullptr != dialog) {
        dialog->reject();
        return;
      }
      isAnswered = nullptr != dialog;
    });
    action(d, name)->trigger();
    settle(60);
    return isAnswered;
  };
  const auto changedOf = [](CTrkScenario scenario, qint32 rows) {
    scenario.setRows(rows);
    return scenario;
  };
  const auto state = [&]() { return QString("'%1' '%2'").arg(shown(*details), shown(other)); };

  {
    const bool isClean = shown(*details) == "Standard" && !action(*details, "actionSaveScenario")->isEnabled() &&
                         !action(*details, "actionResetScenario")->isEnabled() &&
                         !action(*details, "actionRenameScenario")->isVisible();
    details->setScenario(changedOf(standard, 9));
    const bool isMarked = shown(*details) == "Standard *" && action(*details, "actionSaveScenario")->isEnabled();
    details->setScenario(standard);
    verdict("a changed scenario is marked in the header, until it is as stored again",
            isClean && isMarked && shown(*details) == "Standard", QString("clean %1 %2").arg(isClean).arg(state()));
  }

  {
    const QComboBox* combo = details->findChild<QComboBox*>("comboScenario");
    const qint32 width = combo->width();
    details->setScenario(changedOf(standard, 9));
    settle(60);
    const qint32 widthMarked = combo->width();
    details->setScenario(standard);
    const QString id = scenarios.saveAs("Bicycle tour by heart rate", standard);
    settle(60);
    const qint32 widthLong = combo->width();
    const qint32 widthText = combo->fontMetrics().horizontalAdvance("Bicycle tour by heart rate *");
    scenarios.rename(id, QString(200, 'm'));
    settle(60);
    const qint32 widthMax = combo->width();
    scenarios.remove(id);
    settle(60);
    verdict("the list of the scenarios is as wide as the longest name, with a limit, and a mark does not change it",
            width == widthMarked && widthLong > widthText && widthMax < 2 * widthLong && combo->width() == width,
            QString("%1, marked %2, long %3 for %4, limit %5")
                .arg(width)
                .arg(widthMarked)
                .arg(widthLong)
                .arg(widthText)
                .arg(widthMax));
  }

  {
    details->setScenario(changedOf(standard, 9));
    const bool isAnswered = answer(*details, "actionSaveScenarioAs", "Mine");
    const bool isSaved = shown(*details) == "Mine" && shown(other) == "Standard" && scenarios.list().size() == 2;
    select(other, "Mine");
    verdict("a scenario saved under a name can be selected in the details of another track",
            isAnswered && isSaved && other.getScenario().rows() == 9 &&
                scenarios.get(CTrkScenarioStore::kStandard).scenario == standard,
            QString("answered %1 saved %2 %3").arg(isAnswered).arg(isSaved).arg(state()));
  }

  {
    details->setScenario(changedOf(standard, 10));
    const bool isUntouched = other.getScenario().rows() == 9;
    action(*details, "actionSaveScenario")->trigger();
    const bool isFollowing = other.getScenario().rows() == 10 && shown(other) == "Mine";
    other.setScenario(changedOf(standard, 12));
    details->setScenario(changedOf(standard, 11));
    action(*details, "actionSaveScenario")->trigger();
    verdict("other details follow a saved scenario, unless they have changes of their own",
            isUntouched && isFollowing && shown(*details) == "Mine" && shown(other) == "Mine *" &&
                other.getScenario().rows() == 12,
            QString("untouched %1 following %2 %3").arg(isUntouched).arg(isFollowing).arg(state()));
  }

  {
    const bool isAnswered = answer(*details, "actionRenameScenario", "New");
    const bool isRenamed = shown(*details) == "New" && shown(other) == "New *";
    const bool isDeleted = answer(*details, "actionDeleteScenario", "");
    verdict("a deleted scenario makes way for the standard one, unsaved changes stay",
            isAnswered && isRenamed && isDeleted && shown(*details) == "Standard" &&
                details->getScenario() == standard && shown(other) == "Standard *" && other.getScenario().rows() == 12,
            QString("renamed %1 deleted %2 %3").arg(isRenamed).arg(isDeleted).arg(state()));
  }

  {
    const bool isAnswered = answer(other, "actionSaveScenario", "Kept");
    const CTrkScenario stored = scenarios.get(scenarios.idOf("Kept")).scenario;
    verdict("unsaved changes of a deleted scenario are saved under a new name, not as the standard one",
            isAnswered && shown(other) == "Kept" && stored.rows() == 12 && !scenarios.isStandardChanged(),
            QString("asked %1 rows %2 %3").arg(isAnswered).arg(stored.rows()).arg(state()));
    scenarios.resetStandard();
    scenarios.remove(scenarios.idOf("Kept"));
  }

  {
    details->setScenario(changedOf(standard, 9));
    details->setScenario([&]() {
      CTrkScenario scenario = standard;
      scenario.remove(scenario.indexAt(0, 7));
      scenario.place(Part::eGraph, {7, 0, 3, 4});
      return scenario;
    }());
    action(*details, "actionSaveScenario")->trigger();
    const bool isSaved = scenarios.isStandardChanged() && shown(*details) == "Standard";
    const bool isAnswered = answer(*details, "actionResetScenario", "");
    verdict("a changed standard scenario can be reset",
            isSaved && isAnswered && !scenarios.isStandardChanged() && details->getScenario() == standard,
            QString("saved %1 %2").arg(isSaved).arg(state()));
  }

  /* trigger the entry, enter the folder or the name, and answer each question; returns the questions */
  const auto questions = [&](const QString& name, const QString& input, QMessageBox::StandardButton button) {
    QStringList asked;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
      QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (QFileDialog* file = qobject_cast<QFileDialog*>(dialog)) {
        file->setDirectory(input);
        dialog->accept();
      } else if (QInputDialog* text = qobject_cast<QInputDialog*>(dialog)) {
        text->setTextValue(input);
        text->accept();
      } else if (QMessageBox* box = qobject_cast<QMessageBox*>(dialog)) {
        asked << box->text();
        box->button(button)->click();
      }
    });
    timer.start(200);
    action(*details, name)->trigger();
    settle(60);
    return asked;
  };

  {
    const QTemporaryDir dirOther;
    scenarios.setFolder(dirOther.path());
    scenarios.save(CTrkScenarioStore::kStandard, changedOf(standard, 10));
    const auto saved = [&](QMessageBox::StandardButton button, qsizetype& count) {
      scenarios.setFolder("");
      details->setScenario(changedOf(standard, 9));
      count = questions("actionSaveScenario", dirOther.path(), button).size();
      return scenarios.get(CTrkScenarioStore::kStandard).scenario.rows();
    };
    qsizetype countNo = 0;
    qsizetype countYes = 0;
    const qint32 rowsNo = saved(QMessageBox::No, countNo);
    const bool isKept = shown(*details) == "Standard *";
    const qint32 rowsYes = saved(QMessageBox::Yes, countYes);
    verdict("a scenario in the folder the user selects for the first save is replaced only after a question",
            countNo == 1 && rowsNo == 10 && isKept && countYes == 1 && rowsYes == 9 && shown(*details) == "Standard",
            QString("no: asked %1 rows %2 kept %3, yes: asked %4 rows %5")
                .arg(countNo)
                .arg(rowsNo)
                .arg(isKept)
                .arg(countYes)
                .arg(rowsYes));
    scenarios.resetStandard();

    const qsizetype countNew = questions("actionSaveScenarioAs", "Twice", QMessageBox::No).size();
    const QString id = scenarios.idOf("Twice");
    const qsizetype size = scenarios.list().size();
    details->setScenario(changedOf(standard, 11));
    const QStringList asked = questions("actionSaveScenarioAs", "Twice", QMessageBox::No) +
                              questions("actionSaveScenarioAs", "twice", QMessageBox::No);
    const bool isUntouched = scenarios.get(id).scenario.rows() != 11;
    questions("actionSaveScenarioAs", "twice", QMessageBox::Yes);
    verdict("a name that exists already is replaced only after a question, in upper or lower case",
            countNew == 0 && asked.size() == 2 && isUntouched && scenarios.get(id).scenario.rows() == 11 &&
                scenarios.list().size() == size && shown(*details) == "Twice",
            QString("new %1, asked '%2' untouched %3 scenarios %4 of %5 %6")
                .arg(countNew)
                .arg(asked.join("' '"))
                .arg(isUntouched)
                .arg(scenarios.list().size())
                .arg(size)
                .arg(state()));
  }

  /* the marked range has to stay while the scenario is saved and renamed */
  const auto marked = [&trk]() {
    int idx1 = NOIDX;
    int idx2 = NOIDX;
    trk.getMouseRange(idx1, idx2, true);
    return trk.getMode() == CGisItemTrk::eModeRange ? QString("%1-%2").arg(idx1).arg(idx2) : QString("none");
  };
  const auto saveWithRange = [&](const QString& name, const std::function<void()>& mark,
                                 const std::function<void()>& unmark) {
    details->setScenario(changedOf(standard, 9));
    questions("actionSaveScenarioAs", "Marked", QMessageBox::No);
    details->setScenario(changedOf(standard, 10));
    settle(60);
    mark();
    settle(100);
    QStringList ranges = {marked()};
    const auto isOn = [&](const QString& entry) { return action(*details, entry)->isEnabled(); };
    const bool isSafe = details->findChild<QToolButton*>("toolScenario")->isEnabled() && isOn("actionSaveScenario") &&
                        isOn("actionSaveScenarioAs") && isOn("actionRenameScenario") && !isOn("actionArrange") &&
                        !isOn("actionDeleteScenario") && !isOn("actionResetScenario") &&
                        !details->findChild<QComboBox*>("comboScenario")->isEnabled();
    action(*details, "actionSaveScenario")->trigger();
    settle(60);
    ranges << marked();
    const bool isSaved = scenarios.get(scenarios.idOf("Marked")).scenario.rows() == 10;
    questions("actionRenameScenario", "Renamed", QMessageBox::No);
    ranges << marked();
    questions("actionSaveScenarioAs", "Copied", QMessageBox::No);
    ranges << marked();
    const bool isKept = !ranges.contains("none") && ranges.count(ranges.first()) == 4;
    const bool isShown = shown(*details) == "Copied" && !isOn("actionDeleteScenario");
    unmark();
    settle(100);
    verdict(name, isSafe && isSaved && isKept && isShown && marked() == "none" && isOn("actionDeleteScenario"),
            QString("entries %1 saved %2 ranges %3 shown %4 %5 after it %6")
                .arg(isSafe)
                .arg(isSaved)
                .arg(ranges.join(" "))
                .arg(isShown)
                .arg(state(), marked()));
    scenarios.remove(scenarios.idOf("Renamed"));
    scenarios.remove(scenarios.idOf("Copied"));
    details->setScenario(standard);
    settle(60);
  };
  saveWithRange(
      "a scenario can be saved and renamed with a range marked in a graph, and the range stays",
      [plot1]() {
        const QPoint pos = center(plot1);
        CShotSynth::move(plot1, pos);
        click(plot1, pos);
        CShotSynth::move(plot1, pos + QPoint(plot1->width() / 5, 0));
        click(plot1, pos + QPoint(plot1->width() / 5, 0));
      },
      [plot1]() { click(plot1, center(plot1)); });
  QAbstractItemView* table = details->findChild<QAbstractItemView*>("treeTrackPoint");
  saveWithRange(
      "a scenario can be saved and renamed with rows marked in the table, and the range stays",
      [table]() {
        table->selectionModel()->select(QItemSelection(table->model()->index(5, 0), table->model()->index(12, 0)),
                                        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
      },
      [table]() { table->clearSelection(); });
  scenarios.setFolder("");
  settle(60);
}

/** The scenario a track remembers, with copies of the track that are made from its stored data */
void checkTrackScenario(const CGisItemTrk& trk) {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QTemporaryDir dir;
  scenarios.setFolder(dir.path());
  CTrkScenario scenario = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  scenario.setRows(9);
  const QString id = scenarios.saveAs("Mine", scenario);
  const auto shown = [](const CDetailsTrk& d) { return d.findChild<QComboBox*>("comboScenario")->currentText(); };

  CTrackData data = trk.getTrackData();
  CGisItemTrk track(data, nullptr);
  {
    CDetailsTrk details(track);
    const bool isStandard = shown(details) == "Standard" && track.getScenarioId().isEmpty();
    QComboBox* combo = details.findChild<QComboBox*>("comboScenario");
    combo->setCurrentIndex(combo->findText("Mine"));
    emit combo->activated(combo->currentIndex());

    CGisItemTrk copy(track, nullptr, NOIDX, false);
    const CDetailsTrk detailsCopy(copy);
    const qsizetype size = track.getHistory().events.size();
    verdict("a track remembers the selected scenario, without a history entry",
            isStandard && copy.getScenarioId() == id && shown(detailsCopy) == "Mine" &&
                detailsCopy.getScenario() == scenario && size == 1,
            QString("standard %1, '%2', %3 entries").arg(isStandard).arg(shown(detailsCopy)).arg(size));
  }

  {
    track.setScenarioId(CTrkScenarioStore::kStandard);
    track.setName("other");
    track.setScenarioId(id);
    const qsizetype size = track.getHistory().events.size();
    track.selectHistory(0);
    const CGisItemTrk copy(track, nullptr, NOIDX, false);
    verdict("a track keeps its scenario when an older history entry is selected",
            size == 2 && track.getName() != "other" && track.getScenarioId() == id && copy.getScenarioId() == id,
            QString("%1 entries, name %2").arg(size).arg(track.getName()));
  }

  {
    const QString file = dir.filePath(scenarios.get(id).name + ".json");
    const bool isGone = QFile::rename(file, file + ".bak");
    scenarios.reload();
    const CDetailsTrk details(track);
    const bool isStandard = shown(details) == "Standard" && track.getScenarioId() == id;
    const bool isBack = QFile::rename(file + ".bak", file);
    scenarios.reload();
    verdict("a track whose scenario is missing shows the standard one, until the scenario is back",
            isGone && isStandard && isBack && shown(details) == "Mine" && details.getScenario() == scenario,
            QString("standard %1, then '%2'").arg(isStandard).arg(shown(details)));
  }

  {
    // the version follows the 10 bytes of the magic
    QStringList wrong;
    for (const char version : {9, 10}) {
      IGisItem::history_t history = track.getHistory();
      history.events[history.histIdxCurrent].data[10] = version;
      CGisItemTrk old(data, nullptr);
      QDataStream stream(history.events[history.histIdxCurrent].data);
      stream.setByteOrder(QDataStream::LittleEndian);
      stream.setVersion(QDataStream::Qt_5_2);
      old.setScenarioId("before");
      old << stream;
      if (!old.getScenarioId().isEmpty() || old.getName() != track.getName()) {
        wrong << QString::number(version);
      }
    }
    verdict("a track of an older version has no scenario", wrong.isEmpty(), wrong.join(", "));
  }
  scenarios.setFolder("");
  settle(60);
}

/** The readout above the graphs and the tooltip of a graph, with the mouse over details graph 1 */
void checkReadout(CPlotWidget* plot) {
  CTrkReadout* readout = plot->parentWidget()->findChild<CTrkReadout*>("widgetReadout");
  if (nullptr == readout) {
    verdict("the readout has the values at the focus of a graph", false, "the details dialog has no readout");
    return;
  }
  const QPoint left = center(plot) - QPoint(60, 0);
  const QPoint right = center(plot) + QPoint(60, 0);
  const auto title = [](const QString& html) {
    static const QRegularExpression re("<b>([^<]*)</b></td><td><b>([^<]*)</b>");
    const QRegularExpressionMatch& match = re.match(html);
    return match.captured(1) + "|" + match.captured(2);
  };

  {
    CShotSynth::move(plot, left);
    settle(60);
    const QString before = title(readout->toToolTip());
    CShotSynth::move(plot, right);
    settle(60);
    const QString after = title(readout->toToolTip());
    verdict("the readout has the values at the focus of a graph",
            before.startsWith("Point ") && after.startsWith("Point ") && before != after && after.endsWith("|"),
            before + ", then " + after);
  }

  {
    CShotSynth::move(plot, left);
    const bool isEarly = QToolTip::isVisible();
    settle(1200);
    const bool isShown = QToolTip::isVisible() && QToolTip::text() == readout->toToolTip();
    CShotSynth::move(plot, right);
    settle(500);
    verdict("a graph shows all values in a tooltip once the mouse rests, and closes it with the next move",
            !isEarly && isShown && !QToolTip::isVisible(),
            QString("early %1, shown %2, still %3").arg(isEarly).arg(isShown).arg(QToolTip::isVisible()));
    QToolTip::hideText();
  }

  {
    CShotSynth::move(plot, left);
    click(plot, left);
    CShotSynth::move(plot, right);
    click(plot, right);
    settle(1200);
    const QString both = title(readout->toToolTip());
    const bool isCovered = QToolTip::isVisible();
    plot->findChild<CPlotController*>()->slotStopRange();
    settle(60);
    const QString none = title(readout->toToolTip());
    verdict("a range selected in a graph is in the readout until its end, and the click opens no tooltip",
            both.startsWith("Point ") && both.endsWith("|Range") && !isCovered && !none.endsWith("Range"),
            QString("%1, tooltip %2, then %3").arg(both).arg(isCovered).arg(none));
  }
}

/** What the readout has for tracks that lack a value or have special ones */
void checkReadoutTracks(CHarness& h) {
  const CTrackData& source = h.trk->getTrackData();

  // the details of the track with its points changed by change; use gets the values of point idx
  const auto withTrack = [&h, &source](const QString& name, const std::function<void(CTrackData::trkpt_t&)>& change,
                                       qint32 idx, const std::function<bool(const QString&)>& use) {
    CTrackData data = source;
    for (CTrackData::trkseg_t& seg : data.segs) {
      for (CTrackData::trkpt_t& pt : seg.pts) {
        change(pt);
      }
    }
    // the track asks what to do about its invalid points
    QTimer::singleShot(200, h.main, []() {
      if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()); nullptr != dialog) {
        dialog->reject();
      }
    });
    const std::unique_ptr<CGisItemTrk> trk(new CGisItemTrk(data, nullptr));
    // a new track removes the surfaces: they come from a database
    for (CTrackData::trkpt_t& pt : const_cast<CTrackData&>(trk->getTrackData())) {
      CTrackData::trkpt_t changed = pt;
      change(changed);
      pt.surfaceClass = changed.surfaceClass;
      pt.surfaceLabel = changed.surfaceLabel;
      pt.surfaceWay = changed.surfaceWay;
    }
    // deleted before the track
    const std::unique_ptr<CDetailsTrk> details(new CDetailsTrk(*trk));
    details->resize(1200, 700);
    const CTrackData::trkpt_t* pt = trk->getTrackData().getTrkPtByTotalIndex(idx);
    details->setMouseFocus(pt);
    details->setMouseRangeFocus(trk->getTrackData().getTrkPtByTotalIndex(0), pt);
    static const QRegularExpression reSpan("</?span[^>]*>");
    const QString html = details->findChild<CTrkReadout*>("widgetReadout")->toToolTip().remove(reSpan);
    static const QRegularExpression reMarkup("(<[^>]*>|&nbsp;)+");
    const bool hasNaN = html.contains("nan") || html.contains("inf");
    verdict(name, !hasNaN && use(html), QString(html).replace(reMarkup, " ").simplified());
  };
  const auto has = [](const QString& html, const QString& name) { return html.contains("<td>" + name + "&nbsp;"); };

  withTrack(
      "the readout of a track without elevation has no ascent and descent",
      [](CTrackData::trkpt_t& pt) { pt.ele = NOINT; }, 50,
      [&](const QString& html) {
        return has(html, "Distance") && !has(html, "Elevation") && !has(html, "Ascent") && !has(html, "Descent");
      });
  withTrack(
      "the readout of a track without time has no time and no speed",
      [](CTrackData::trkpt_t& pt) { pt.time = QDateTime(); }, 50,
      [&](const QString& html) {
        return has(html, "Distance") && has(html, "Elevation") && !has(html, "Time") && !has(html, "Time moving") &&
               !has(html, "Clock time") && !has(html, "Date") && !has(html, "Speed");
      });
  withTrack(
      "the readout shows sensors with unknown tags, and a tag with text in the tooltip only",
      [](CTrackData::trkpt_t& pt) {
        pt.extensions["probe|number"] = 12.5;
        pt.extensions["probe|text"] = "a <b>& c";
      },
      50,
      [&](const QString& html) {
        return has(html, "number") && html.contains("12.5") && has(html, "text") &&
               html.contains("a &lt;b&gt;&amp; c") && html.indexOf("number") < html.indexOf("Date");
      });
  withTrack(
      "the readout of a hidden point has its index in all points and no distance",
      [](CTrackData::trkpt_t& pt) {
        if (pt.idxTotal == 50) {
          pt.setFlag(CTrackData::trkpt_t::eFlagHidden);
        }
      },
      50,
      [&](const QString& html) {
        return html.contains("<b>Point 50</b>") && has(html, "Index in all points") &&
               html.contains("<td>Distance&nbsp;&nbsp;</td><td>&nbsp;");
      });
  withTrack(
      "the readout shows the surface of a point with its class and way type",
      [](CTrackData::trkpt_t& pt) {
        pt.surfaceClass = CSurface::eClassUnpaved;
        pt.surfaceLabel = CSurface::eLabelWood;
        pt.surfaceWay = CSurface::eWayPath;
      },
      50,
      [&](const QString& html) {
        return has(html, "Surface") && has(html, "Surface class") && has(html, "Way type") && html.contains("wood") &&
               html.contains("path");
      });
}

void checkScenarioTwice(CHarness& h) {
  CShotContext& ctx = h.ctx;
  CMainWindow* main = h.main;
  CGisListWks* wks = h.wks;
  CCanvas* canvas = h.canvas;
  CGisItemTrk* trk = h.trk;
  CShotRecorder& recorder = h.recorder;
  QTreeWidgetItem* project = h.project;
  const auto resetMap = [&h]() { h.resetMap(); };

  {
    const QString name = "a scenario that opens a details tab replays the same the second time";
    resetMap();
    project->setExpanded(true);
    wks->scrollToItem(trk);
    settle(200);

    recorder.start();
    QTimer::singleShot(300, wks, []() {
      QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      const QList<QAction*>& entries = (nullptr == menu) ? QList<QAction*>() : menu->actions();
      for (QAction* entry : entries) {
        if ("actionEditDetails" == entry->objectName()) {
          const QPoint& at = menu->actionGeometry(entry).center();
          CShotSynth::arrive(menu, at);
          CShotSynth::mouse(QTest::MouseClick, menu, Qt::LeftButton, Qt::NoModifier, at);
          return;
        }
      }
      if (nullptr != menu) {
        menu->close();
      }
    });
    click(wks->viewport(), wks->visualItemRect(trk).center(), Qt::RightButton);
    settle(500);
    const QJsonArray& details = recorder.stop();
    qDebug().noquote() << "shoot: case" << name << "recorded" << QJsonDocument(details).toJson(QJsonDocument::Compact);

    QTabWidget* tabs = tabsOf(canvas);
    // The recording opened the tab; the replays must find the window without it.
    closeDetails(canvas);
    const qint32 before = (nullptr == tabs) ? -1 : tabs->count();
    const auto imageInto = [main, tabs](QImage& image, qint32& tabCount) {
      return [main, tabs, &image, &tabCount]() -> qint32 {
        tabCount = (nullptr == tabs) ? -1 : tabs->count();
        image = CShotWriter::render(main, main->size());
        return image.isNull() ? 1 : 0;
      };
    };
    QImage first;
    QImage second;
    qint32 firstTabs = 0;
    qint32 secondTabs = 0;
    qint32 replayFailures = CShotReplay::replay(details, ctx, imageInto(first, firstTabs));
    CShotReplay::clear(details, ctx);
    replayFailures += CShotReplay::replay(details, ctx, imageInto(second, secondTabs));
    CShotReplay::clear(details, ctx);
    closeDetails(canvas);

    verdict(
        name,
        0 == replayFailures && !first.isNull() && first == second && before + 1 == firstTabs && firstTabs == secondTabs,
        QString("%1 replay failure(s), %2 tabs before, %3 then %4, images %5")
            .arg(replayFailures)
            .arg(before)
            .arg(firstTabs)
            .arg(secondTabs)
            .arg(first == second ? "equal" : "differ"));
  }

  {
    const QString name = "a range started in a plot is undone before the scenario replays again";
    resetMap();
    trk->edit();
    settle(500);
    CPlotWidget* plot = nullptr;
    CPlotController* controller = nullptr;
    const QList<CPlotWidget*>& plots = main->findChildren<CPlotWidget*>("plotGraph1");
    for (CPlotWidget* candidate : plots) {
      if (candidate->isVisible() && NOFLOAT != candidate->xAt(center(candidate).x())) {
        plot = candidate;
        controller = candidate->findChild<CPlotController*>();
        break;
      }
    }
    if (nullptr == plot || nullptr == controller) {
      verdict(name, false, "the details tab shows no profile");
    } else {
      recorder.start();
      CShotSynth::move(plot, center(plot));
      click(plot, center(plot));
      settle(200);
      const QJsonArray& steps = recorder.stop();
      qDebug().noquote() << "shoot: case" << name << "recorded" << QJsonDocument(steps).toJson(QJsonDocument::Compact);
      const auto rangeState = [controller, trk]() {
        return QString("%1/%2").arg(controller->isSelectingRange()).arg(int(trk->getRangState()));
      };
      const QString recorded = rangeState();
      qint32 replayFailures = CShotReplay::replay(steps, ctx, {});
      const QString firstState = rangeState();
      replayFailures += CShotReplay::replay(steps, ctx, {});
      const QString secondState = rangeState();
      CShotReplay::clear(steps, ctx);
      const QString cleared = rangeState();
      verdict(name,
              0 == replayFailures && recorded.startsWith("1/") && recorded == firstState && firstState == secondState &&
                  !controller->isSelectingRange(),
              QString("%1 replay failure(s), recorded %2, replays %3 then %4, cleared %5")
                  .arg(replayFailures)
                  .arg(recorded, firstState, secondState, cleared));
    }
    closeDetails(canvas);
  }
}

/** Graphs of several values on a track where every fifth point lacks its time and one time goes back. */
void checkPlotSetups(CHarness& h) {
  using YSide = CPlotData::YSide;
  const QString& ele = CKnownExtension::internalEle;
  const QString& speed = CKnownExtension::internalSpeedDist;
  const QString& speedTime = CKnownExtension::internalSpeedTime;

  CTrackData trkData = h.trk->getTrackData();
  qint32 cnt = 0;
  for (CTrackData::trkseg_t& seg : trkData.segs) {
    for (CTrackData::trkpt_t& pt : seg.pts) {
      if (++cnt % 5 == 0) {
        pt.time = QDateTime();
      } else if (cnt == 101) {
        pt.time = pt.time.addSecs(-600);
      }
    }
  }
  CPlotWidget plot(nullptr);
  plot.setStyle(CPlotStyle::normal(CMainWindow::self().getMapFont()));
  plot.resize(600, 260);
  plot.show();
  // the track asks what to do about its points without time
  const auto closeInvalidDialog = [&plot]() {
    QTimer::singleShot(200, &plot, []() {
      if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()); nullptr != dialog) {
        dialog->reject();
      }
    });
  };
  closeInvalidDialog();
  // deletes its controller, before the plot goes
  const std::unique_ptr<CGisItemTrk> trk(new CGisItemTrk(trkData, nullptr));
  CPlotController* controller = new CPlotController(*trk, &plot, "probeSetups", &plot);
  if (!QTest::qWaitForWindowExposed(&plot)) {
    verdict("a graph has values on the left and the right axis", false, "the window of the graph never came up");
    return;
  }

  const auto sides = [&plot]() {
    QString text;
    for (const CPlotData::series_t& series : plot.getData().series()) {
      text += series.side == YSide::eLeft ? 'L' : 'R';
    }
    return text;
  };
  const auto setup = [&](CPlotAxis::Kind kind) {
    controller->setSetup({{{ele, YSide::eLeft}, {speed, YSide::eRight}}, kind}, true);
    settle();
  };

  for (const CPlotAxis::Kind kind : {CPlotAxis::Kind::eLinear, CPlotAxis::Kind::eTime}) {
    const bool isTime = kind == CPlotAxis::Kind::eTime;
    const QString over = isTime ? "time" : "distance";
    setup(kind);
    const CPlotData& data = plot.getData();
    const bool ok = data.xKind == kind && sides() == "LR" && data.yAxisLeft.unit == IUnit::self().elevationUnit &&
                    data.yAxisRight.unit == IUnit::self().speedUnit && data.yExtent(YSide::eLeft).isValid() &&
                    data.yExtent(YSide::eRight).isValid() && !data.xranges.isEmpty() &&
                    data.xranges.last().x2 != NOFLOAT;
    verdict("a graph has values on the left and the right axis over " + over, ok,
            QString("%1, %2, %3").arg(sides(), data.yAxisLeft.unit, data.yAxisRight.unit));
  }

  {
    const CPlotData& data = plot.getData();
    CLimit& limitEle = trk->getGraphLimit(ele);
    CLimit& limitSpeed = trk->getGraphLimit(speed);
    limitEle.setMode(CLimit::eModeUser);
    limitEle.setMin(1000);
    limitEle.setMax(3000);
    limitSpeed.setMode(CLimit::eModeUser);
    limitSpeed.setMin(1);
    limitSpeed.setMax(9);
    settle();
    const qreal scaleLeft = data.yAxisLeft.scale;
    const qreal scaleRight = data.yAxisRight.scale;
    const CPlotData::extent_t left = plot.yView(YSide::eLeft);
    const CPlotData::extent_t right = plot.yView(YSide::eRight);
    verdict("each axis has the limits of its value",
            qFuzzyCompare(left.min * scaleLeft, 1000.0) && qFuzzyCompare(left.max * scaleLeft, 3000.0) &&
                qFuzzyCompare(right.min * scaleRight, 1.0) && qFuzzyCompare(right.max * scaleRight, 9.0),
            QString("left %1..%2, right %3..%4")
                .arg(left.min * scaleLeft)
                .arg(left.max * scaleLeft)
                .arg(right.min * scaleRight)
                .arg(right.max * scaleRight));
    limitEle.setMode(CLimit::eModeAuto);
    limitSpeed.setMode(CLimit::eModeAuto);
  }

  {
    CLimit& limit1 = trk->getGraphLimit(speed);
    CLimit& limit2 = trk->getGraphLimit(speedTime);
    limit1.setMode(CLimit::eModeUser);
    limit1.setMin(1);
    limit1.setMax(2);
    limit2.setMode(CLimit::eModeUser);
    limit2.setMin(3);
    limit2.setMax(4);
    controller->setSetup({{{speed}, {speedTime}}}, true);
    settle();
    const qreal scale = plot.getData().yAxisLeft.scale;
    const CPlotData::extent_t view = plot.yView(YSide::eLeft);
    verdict("an axis holds the limits of all its values",
            sides() == "LL" && qFuzzyCompare(view.min * scale, 1.0) && qFuzzyCompare(view.max * scale, 4.0),
            QString("%1, %2..%3").arg(sides()).arg(view.min * scale).arg(view.max * scale));
    limit1.setMode(CLimit::eModeAuto);
    limit2.setMode(CLimit::eModeAuto);
  }

  {
    trk->getGraphLimit(speedTime).setMode(CLimit::eModeUser);
    trk->getGraphLimit(speedTime).setMin(3);
    trk->getGraphLimit(speedTime).setMax(4);
    QByteArray buffer;
    QDataStream out(&buffer, QIODevice::WriteOnly);
    *trk >> out;
    closeInvalidDialog();
    QDataStream in(buffer);
    *trk << in;
    settle();
    CLimit& limit = trk->getGraphLimit(speed);
    verdict("a track read with limits for the speed over time has them for the speed",
            limit.getMode() == CLimit::eModeUser && limit.getMin() == 3 && limit.getMax() == 4 &&
                trk->getGraphLimit(speedTime).isDefault(),
            QString("mode %1, %2..%3").arg(limit.getMode()).arg(limit.getMin()).arg(limit.getMax()));
    limit.setMode(CLimit::eModeAuto);
  }

  {
    controller->setSetup({{{ele}, {speed}}}, true);
    settle();
    verdict("a value of another unit stays off the axis",
            sides() == "L" && plot.getData().series().first().limitKey == ele, sides());
  }

  {
    setup(CPlotAxis::Kind::eTime);
    const qreal xMin = plot.xView().min;
    const qreal xMax = plot.xView().max;
    QStringList wrong;
    for (qint32 i = 1; i <= 9; i++) {
      const qint32 px = qRound(plot.pxOf(xMin + i * (xMax - xMin) / 10));
      CShotSynth::move(&plot, QPoint(px, center(&plot).y()));
      settle();
      const CTrackData::trkpt_t* focus = trk->getMouseMoveFocusPoint();
      // nearer than any other point with a time
      const qreal x = plot.xAt(px);
      qreal nearest = NOFLOAT;
      for (const CTrackData::trkpt_t& pt : trk->getTrackData()) {
        if (pt.time.isValid()) {
          nearest = qMin(nearest, qAbs(pt.time.toSecsSinceEpoch() - x));
        }
      }
      // the track searches in whole seconds
      if (nullptr == focus || !focus->time.isValid() || qAbs(focus->time.toSecsSinceEpoch() - x) > nearest + 1) {
        wrong << QString::number(i);
      }
    }
    verdict("a hover over time finds the nearest point with a time", wrong.isEmpty(),
            "wrong steps: " + QString::number(wrong.size()));
  }

  {
    setup(CPlotAxis::Kind::eLinear);
    const QString before = plot.getData().series().first().label;
    trk->setupInterpolation(true, CGisItemTrk::eQualityMedium);
    settle();
    const QList<CPlotData::series_t> shown = plot.getData().series();
    const QString withLine = sides();
    bool onSpline = shown.size() == 3 && shown.last().points.size() > 1;
    for (const QPointF& pt : onSpline ? shown.last().points : QPolygonF()) {
      onSpline = onSpline && qAbs(pt.y() - trk->getElevationInterpolated(pt.x())) < 0.01;
    }
    const bool renamed = shown.first().label != before;
    trk->setupInterpolation(false, CGisItemTrk::eQualityMedium);
    settle();
    verdict(
        "the interpolated elevation shows beside the elevation while it is on",
        withLine == "LRL" && onSpline && renamed && sides() == "LR" && plot.getData().series().first().label == before,
        QString("%1, on the spline %2, renamed %3, then %4").arg(withLine).arg(onSpline).arg(renamed).arg(sides()));
  }

  {
    CTrackData dataNoEle = h.trk->getTrackData();
    for (CTrackData::trkseg_t& seg : dataNoEle.segs) {
      for (CTrackData::trkpt_t& pt : seg.pts) {
        pt.ele = NOINT;
      }
    }
    closeInvalidDialog();
    CGisItemTrk noEle(dataNoEle, nullptr);
    const CPlotData& data = CPlotController::plotData(noEle, {{{ele}, {speed}}});
    const QList<CPlotData::series_t>& series = data.series();
    verdict("a track without elevation leaves the axis to the next value",
            series.size() == 1 && series.first().limitKey == speed && data.yAxisLeft.unit == IUnit::self().speedUnit,
            QString("%1 lines, left axis in %2").arg(series.size()).arg(data.yAxisLeft.unit));
  }

  {
    CTrackData dataGaps = h.trk->getTrackData();
    qint32 n = 0;
    for (CTrackData::trkseg_t& seg : dataGaps.segs) {
      for (CTrackData::trkpt_t& pt : seg.pts) {
        n++;
        pt.time = (n % 5 == 0) ? QDateTime() : pt.time;
        pt.ele = (n % 7 == 1) ? NOINT : pt.ele;
      }
    }
    closeInvalidDialog();
    CGisItemTrk gaps(dataGaps, nullptr);
    const auto isLike = [&](const QString& key, qreal tolerance) {
      return qAbs(gaps.getMin(key) - h.trk->getMin(key)) < tolerance &&
             qAbs(gaps.getMax(key) - h.trk->getMax(key)) < tolerance;
    };
    const QString& slope = CKnownExtension::internalSlope;
    verdict("points without time or elevation leave the range of elevation, speed and slope",
            isLike(ele, 20) && isLike(speed, 0.5) && isLike(slope, 10),
            QString("elevation %1..%2, speed %3..%4, slope %5..%6")
                .arg(gaps.getMin(ele))
                .arg(gaps.getMax(ele))
                .arg(gaps.getMin(speed))
                .arg(gaps.getMax(speed))
                .arg(gaps.getMin(slope))
                .arg(gaps.getMax(slope)));
  }
}

/** The track info parts: placed by the scenario, the comment's scrolling and edit links, the summary and activities
 * tables, their width in a narrow cell. */
void checkTrackInfo(CHarness& h) {
  using Part = CTrkScenario::Part;
  CGisItemTrk& trk = *h.trk;
  h.resetMap();
  const bool wasReadOnly = trk.isReadOnly();
  const QString description = trk.getDescription();
  const trkact_t activity = (*trk.getTrackData().begin()).getAct();
  trk.setReadOnlyMode(false);
  QString text;
  for (int i = 0; i < 60; i++) {
    text += QString("<p>Paragraph %1 of a long description</p>").arg(i);
  }
  trk.setDescription(text);
  trk.edit();
  settle(500);
  QPointer<CDetailsTrk> details;
  const QList<CDetailsTrk*>& allDetails = h.main->findChildren<CDetailsTrk*>();
  for (CDetailsTrk* candidate : allDetails) {
    details = candidate->isVisible() ? candidate : details.data();
  }
  if (details.isNull()) {
    verdict("the track info parts follow the scenario", false, "no track details");
    return;
  }
  const CTrkScenario before = details->getScenario();
  const QStringList names = {"partSummary", "partActivities", "partComment", "partSurface"};
  const auto shown = [&details, &names]() {
    QStringList list;
    for (const QString& name : names) {
      const QWidget* part = details->findChild<QWidget*>(name);
      if (nullptr != part && part->isVisible()) {
        list << name;
      }
    }
    return list;
  };

  {
    const QStringList standard = shown();
    CTrkScenario scenario = before;
    scenario.remove(scenario.indexAt(6, 7));
    scenario.place(Part::eActivities, {7, 6, 3, 1});
    scenario.place(Part::eSurface, {7, 7, 3, 1});
    details->setScenario(scenario);
    settle(100);
    verdict("the track info parts follow the scenario",
            standard == QStringList({"partSummary", "partComment"}) && shown() == names,
            QString("Standard: %1; all four: %2").arg(standard.join(", "), shown().join(", ")));
  }

  {
    QTextBrowser* comment = details->findChild<QTextBrowser*>("partComment");
    QScrollBar* bar = comment->verticalScrollBar();
    bar->setValue(bar->maximum() / 2);
    const qint32 before = bar->value();
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
    settle(100);
    const qint32 after = bar->value();
    QWidget* top = comment->window();
    const QPoint pos = comment->viewport()->rect().center();
    QTest::wheelEvent(top->windowHandle(), comment->viewport()->mapTo(top, pos), QPoint(0, -120));
    settle(100);
    verdict("the comment scrolls by itself and keeps its place on an update",
            0 < before && before == after && after < bar->value(),
            QString("at %1, %2 after an update, %3 after the wheel").arg(before).arg(after).arg(bar->value()));
  }

  {
    const QTextBrowser* comment = details->findChild<QTextBrowser*>("partComment");
    const QString& editable = comment->toPlainText();
    trk.setReadOnlyMode(true);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
    const QString& readOnly = comment->toPlainText();
    trk.setReadOnlyMode(false);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
    verdict("the comment has the edit links only on an editable track, and no empty entry",
            editable.startsWith("Edit: description \u00b7 comment \u00b7 links") && editable.contains("Paragraph 59") &&
                !editable.contains("Comment") && !readOnly.contains("Edit:") && readOnly.startsWith("Paragraph 0"),
            QString("editable '%1', read-only '%2'").arg(editable.left(60), readOnly.left(30)));
  }

  {
    const QLabel* summary = qobject_cast<QLabel*>(details->findChild<QScrollArea*>("partSummary")->widget());
    const QString& text = summary->text();
    verdict("the summary is a table", text.startsWith("<table>") && text.contains(">Points</td>"), text.left(80));
  }

  {
    const CTrkScenario current = details->getScenario();
    CTrkScenario scenario = current;
    const auto takeOut = [&scenario](Part type) {
      for (const CTrkScenario::part_t& part : scenario.parts()) {
        if (part.type == type) {
          const QRect cells = part.cells;
          scenario.remove(scenario.indexAt(cells.y(), cells.x()));
          return cells;
        }
      }
      return QRect();
    };
    const QRect cells = takeOut(Part::eSummary);
    takeOut(Part::eComment);
    const bool isPlaced = scenario.place(Part::eSummaryComment, cells);
    details->setScenario(scenario);
    settle(100);
    const QTextBrowser* both = details->findChild<QTextBrowser*>("partSummaryComment");
    const QString& text = both->toPlainText();
    const qsizetype points = text.indexOf("Points");
    const qsizetype edit = text.indexOf("Edit: description \u00b7 comment \u00b7 links");
    verdict("the summary and comment part shows the summary, then the comment",
            isPlaced && both->isVisible() && 0 <= points && points < edit && edit < text.indexOf("Paragraph 59"),
            QString("placed %1, visible %2: '%3'").arg(isPlaced).arg(both->isVisible()).arg(text.left(60)));
    details->setScenario(current);
    settle(100);
  }

  QLabel* activities = qobject_cast<QLabel*>(details->findChild<QScrollArea*>("partActivities")->widget());
  trk.setActivity(CTrackData::trkpt_t::eAct20Foot);
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
  const QString forOne = activities->text();
  trk.setMode(CGisItemTrk::eModeRange, "checkTrackInfo");
  trk.setMouseRangeByTotalIndex(0, 100, "checkTrackInfo");
  trk.setActivityRange(CTrackData::trkpt_t::eAct20Bike);
  trk.setMode(CGisItemTrk::eModeNormal, "checkTrackInfo");
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
  verdict("the activities part has a note for one activity and a row per activity for more",
          forOne == "Activities are listed when the track has more than one." &&
              activities->text().startsWith("<table>") && 4 == activities->text().count("<tr>") &&
              activities->text().contains(">Total</th>") && activities->text().contains(">Moving</th>"),
          QString("one: '%1', %2 rows for two").arg(forOne).arg(activities->text().count("<tr>")));
  const QString& tooltip = trk.getInfo(IGisItem::eFeatureShowActivity);
  verdict("the track's tooltip has the same activities table", tooltip.contains(activities->text()), tooltip.left(80));
  trk.setDescription(description);
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
  settle(100);
  {
    // as narrow as in the smallest main window
    QStringList wrong;
    for (const QString& name : names) {
      QAbstractScrollArea* part = details->findChild<QAbstractScrollArea*>(name);
      const QRect geometry = part->geometry();
      part->setGeometry(QRect(geometry.topLeft(), QSize(190, geometry.height())));
      settle(100);
      const qint32 width = part->width();
      const qint32 range = part->horizontalScrollBar()->maximum();
      // only the table of the activities may be wider than the part
      const QScrollArea* scroll = qobject_cast<QScrollArea*>(part);
      const bool isWide = name == "partActivities" && scroll->widget()->sizeHint().width() > part->viewport()->width();
      // a label that does not scroll must fit its text into the width it has
      const QLabel* label = scroll ? qobject_cast<QLabel*>(scroll->widget()) : nullptr;
      qreal needed = 0;
      if (label && !isWide) {
        QTextDocument doc;
        doc.setDefaultFont(label->font());
        doc.setHtml(label->text());
        doc.setTextWidth(label->contentsRect().width());
        needed = doc.idealWidth() - label->contentsRect().width();
      }
      if (190 != width) {
        wrong << QString("%1 is %2 px wide, not 190").arg(name).arg(width);
      } else if (0 < needed) {
        wrong << QString("%1 cut by %2 px").arg(name).arg(needed);
      } else if ((0 < range) != isWide) {
        wrong << QString("%1 %2 px too wide").arg(name).arg(range);
      }
      part->setGeometry(geometry);
    }
    verdict("only the activities scroll sideways in a narrow cell, when their table is wider", wrong.isEmpty(),
            wrong.join(", "));
  }

  details->setScenario(before);
  trk.setActivity(activity);
  trk.setReadOnlyMode(wasReadOnly);
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkTrackInfo()");
  settle(60);
}

/** The header of the details: tools that change the track, only while it may be changed, and the history. */
void checkDetailsHeader(CHarness& h) {
  CGisItemTrk& trk = *h.trk;
  h.resetMap();
  trk.edit();
  settle(500);
  QToolButton* button = nullptr;
  const QList<QToolButton*>& buttons = h.main->findChildren<QToolButton*>("toolStyle");
  for (QToolButton* candidate : buttons) {
    button = candidate->isVisible() ? candidate : button;
  }
  QPointer<QWidget> window =
      (nullptr == button) ? nullptr : button->parentWidget()->findChild<QWidget*>("ITrkStyleWindow");
  if (window.isNull()) {
    verdict("the style window opens from the header", false, "the details have no style button or window");
    return;
  }
  QWidget* details = button->parentWidget();
  QToolButton* toolActivity = details->findChild<QToolButton*>("toolActivity");
  QToolButton* toolEnergy = details->findChild<QToolButton*>("toolSetEnergyCycling");
  QToolButton* toolHistory = details->findChild<QToolButton*>("toolHistory");
  QPointer<QListWidget> windowHistory = details->findChild<QListWidget*>("listHistory");
  QToolButton* toolFilter = details->findChild<QToolButton*>("toolFilter");
  QPointer<QWidget> windowFilter = details->findChild<QWidget*>("ITrkFilterWindow");
  if (nullptr == toolActivity || nullptr == toolEnergy || nullptr == toolHistory || windowHistory.isNull() ||
      nullptr == toolFilter || windowFilter.isNull()) {
    verdict("the header has buttons for activity, energy, history and filter", false, "the details lack one of them");
    return;
  }
  const QString before = trk.getColorizeSource();
  const bool wasReadOnly = trk.isReadOnly();
  trk.setReadOnlyMode(false);
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");

  const bool wasHidden = !window->isVisible();
  click(button, center(button));
  settle(100);
  verdict("the style window opens from the header", wasHidden && window->isVisible() && window->isWindow(),
          window->windowTitle());

  {
    QRadioButton* radioValue = window->findChild<QRadioButton*>("radioColorValue");
    QRadioButton* radioActivity = window->findChild<QRadioButton*>("radioColorActivity");
    QWidget* legend = window->findChild<QWidget*>("widgetLegend");
    radioValue->click();
    settle(100);
    const QString value = trk.getColorizeSource();
    const bool hasLegend = legend->isVisible();
    radioActivity->click();
    settle(100);
    verdict("the style window colors the track by a value and by activity",
            !value.isEmpty() && "activity" != value && hasLegend && "activity" == trk.getColorizeSource() &&
                !legend->isVisible(),
            value + ", then " + trk.getColorizeSource());
  }

  {
    // as the Style window of another track does
    QSpinBox* spinWidth = window->findChild<QSpinBox*>("spinLineWidth");
    QCheckBox* checkArrows = window->findChild<QCheckBox*>("checkWithArrows");
    const CValue::mode_e modeWidth = trk.lineScale.getMode();
    const CValue::mode_e modeArrows = trk.showArrows.getMode();
    trk.lineScale.setMode(CValue::eModeSys);
    trk.showArrows.setMode(CValue::eModeSys);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");
    const qint32 width = spinWidth->value();
    const bool hasArrows = checkArrows->isChecked();
    CValue widthOther("TrackDetails/lineScale", 1.0, []() {});
    CValue arrowsOther("TrackDetails/showArrows", true, []() {});
    widthOther = width + 2;
    arrowsOther = !hasArrows;
    QEvent activate(QEvent::WindowActivate);
    QApplication::sendEvent(window, &activate);
    verdict("the style window takes over the width and arrows of all tracks when it is activated",
            width + 2 == spinWidth->value() && hasArrows != checkArrows->isChecked(),
            QString("width %1, then %2, arrows %3, then %4")
                .arg(width)
                .arg(spinWidth->value())
                .arg(hasArrows)
                .arg(checkArrows->isChecked()));
    widthOther = width;
    arrowsOther = hasArrows;
    trk.lineScale.setMode(modeWidth);
    trk.showArrows.setMode(modeArrows);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");
  }

  {
    trk.edit();
    trk.edit();
    qint32 updates = 0;
    const QMetaObject::Connection counter =
        QObject::connect(windowHistory->model(), &QAbstractItemModel::modelReset, h.main, [&updates]() { updates++; });
    emit h.main->sigCanvasChange();
    settle(50);
    QObject::disconnect(counter);
    verdict("details edited again update once when the map view changes", 1 == updates,
            QString("%1 updates").arg(updates));
  }

  {
    const auto buttons = [&window]() {
      return window->findChild<QWidget*>("widgetColorActivity")->findChildren<QToolButton*>().size();
    };
    const auto areOn = [&]() {
      return button->isEnabled() && window->isEnabled() && toolActivity->isEnabled() && toolEnergy->isEnabled() &&
             toolFilter->isEnabled() && windowFilter->isEnabled();
    };
    const auto areOff = [&]() {
      return !button->isEnabled() && !window->isEnabled() && !toolActivity->isEnabled() && !toolEnergy->isEnabled() &&
             !toolFilter->isEnabled() && !windowFilter->isEnabled();
    };
    const qsizetype count = buttons();
    trk.setMode(CGisItemTrk::eModeRange, "checkDetailsHeader");
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");
    const bool isOffInRange = areOff() && window->isVisible() && toolHistory->isEnabled();
    trk.setMode(CGisItemTrk::eModeNormal, "checkDetailsHeader");
    const bool isOnAgain = areOn() && count == buttons() && 0 < count;
    trk.setReadOnlyMode(true);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");
    const bool isOffReadOnly = areOff() && toolHistory->isEnabled();
    trk.setReadOnlyMode(false);
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "checkDetailsHeader()");
    verdict("style, activity, energy and filter are disabled with a range and on a read-only track, history is not",
            isOffInRange && isOnAgain && isOffReadOnly && areOn(),
            QString("range %1, after it %2 with %3 of %4 activity buttons, read-only %5")
                .arg(isOffInRange)
                .arg(isOnAgain)
                .arg(buttons())
                .arg(count)
                .arg(isOffReadOnly));
  }

  {
    const QString name = trk.getName();
    trk.setName("Renamed");
    QListWidget* list = windowHistory;
    const qint32 last = list->count() - 1;
    const bool hasEntry = 1 <= last && last == list->currentRow();
    const bool wasClosed = !windowHistory->isVisible();
    click(toolHistory, center(toolHistory));
    settle(100);
    const bool isOpen = wasClosed && windowHistory->isVisible();
    const bool isWide = 0 == list->horizontalScrollBar()->maximum();
    list->scrollToItem(list->item(last - 1));
    click(list->viewport(), list->visualItemRect(list->item(last - 1)).center());
    settle(100);
    const QString back = trk.getName();
    const bool staysOpen = windowHistory->isVisible() && last == list->count() - 1;
    list->scrollToItem(list->item(last));
    click(list->viewport(), list->visualItemRect(list->item(last)).center());
    settle(100);
    verdict("the history opens from the header as wide as its entries, goes back and forth and stays open",
            hasEntry && isOpen && isWide && staysOpen && name == back && "Renamed" == trk.getName(),
            QString("entries %1, open %2, wide %3, stays %4, %5, then %6")
                .arg(last + 1)
                .arg(isOpen)
                .arg(isWide)
                .arg(staysOpen)
                .arg(back, trk.getName()));
    trk.setName(name);
  }

  {
    QString title;
    qsizetype entries = 0;
    QTimer::singleShot(200, h.main, [&title, &entries]() {
      if (QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget()); nullptr != menu) {
        title = menu->title();
        entries = menu->actions().size();
        menu->close();
      }
    });
    click(toolActivity, center(toolActivity));
    verdict("the activity button opens the menu of activities", 1 < entries,
            QString("%1 with %2 entries").arg(title).arg(entries));

    QString dialogName;
    QTimer::singleShot(200, h.main, [&dialogName]() {
      if (QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()); nullptr != dialog) {
        dialogName = dialog->metaObject()->className();
        dialog->reject();
      }
    });
    click(toolEnergy, center(toolEnergy));
    verdict("the energy button opens its dialog", "CEnergyCyclingDialog" == dialogName, dialogName);
  }

  {
    const bool wasClosed = !windowFilter->isVisible();
    click(toolFilter, center(toolFilter));
    settle(100);
    const bool isOpen = wasClosed && windowFilter->isVisible() && windowFilter->isWindow();

    QComboBox* combo = windowFilter->findChild<QComboBox*>("comboFilter");
    QLayout* pages = windowFilter->findChild<QWidget*>("widgetFilter")->layout();
    const qint32 width = windowFilter->width();
    qint32 filters = 0;
    QStringList misfits;
    for (int i = 0; i < combo->count(); i++) {
      if (!combo->itemData(i).isValid()) {
        continue;
      }
      filters++;
      combo->setCurrentIndex(i);
      settle(20);
      qint32 visible = 0;
      for (int n = 0; n < pages->count(); n++) {
        visible += pages->itemAt(n)->widget()->isVisible() ? 1 : 0;
      }
      QWidget* page = pages->itemAt(combo->itemData(i).toInt())->widget();
      const qint32 need = page->hasHeightForWidth() ? page->heightForWidth(page->width()) : page->sizeHint().height();
      const qint32 unused = windowFilter->height() - (page->mapTo(windowFilter, QPoint(0, 0)).y() + need);
      if (1 != visible || !page->isVisible() || unused < 0 || 30 < unused || width != windowFilter->width()) {
        misfits << QString("%1 (%2 visible, %3 px unused)").arg(combo->itemText(i)).arg(visible).arg(unused);
      }
    }
    verdict("the filter window opens from the header and fits each filter",
            isOpen && 19 == filters && misfits.isEmpty(),
            QString("open %1, filters %2, width %3 %4").arg(isOpen).arg(filters).arg(width).arg(misfits.join(", ")));

    {
      QWidget* page = windowFilter->findChild<QWidget*>("IFilterSpeed");
      for (int i = 0; i < combo->count(); i++) {
        if (combo->itemData(i).isValid() && page == pages->itemAt(combo->itemData(i).toInt())->widget()) {
          combo->setCurrentIndex(i);
        }
      }
      QComboBox* comboActivity = page->findChild<QComboBox*>("comboActivityType");
      const qint32 activityBefore = comboActivity->currentIndex();
      QStringList heights;
      bool isFitting = true;
      for (const qint32 activity : {0, 2, 1, 0, activityBefore}) {
        comboActivity->setCurrentIndex(activity);
        emit comboActivity->activated(activity);
        settle(50);
        const qint32 need = windowFilter->layout()->hasHeightForWidth()
                                ? windowFilter->layout()->totalHeightForWidth(windowFilter->width())
                                : windowFilter->sizeHint().height();
        isFitting = isFitting && need == windowFilter->height();
        heights << QString("%1 of %2").arg(windowFilter->height()).arg(need);
      }
      verdict("the filter window follows the activity of Change Speed", isFitting, heights.join(", "));
    }

    const auto apply = [&](const QString& name) {
      QWidget* page = windowFilter->findChild<QWidget*>(name);
      for (int i = 0; i < combo->count(); i++) {
        if (combo->itemData(i).isValid() && page == pages->itemAt(combo->itemData(i).toInt())->widget()) {
          combo->setCurrentIndex(i);
        }
      }
      settle(50);
      QPushButton* pushApply = page->findChild<QPushButton*>("pushApply");
      click(pushApply, center(pushApply));
      settle(100);
      return trk.getNumberOfVisiblePoints();
    };
    const qint32 all = apply("IFilterReset");
    const qint32 reduced = apply("IFilterDouglasPeuker");
    const qint32 again = apply("IFilterReset");
    verdict("the filter window hides points and shows them again and stays open",
            0 < reduced && reduced < all && all == again && windowFilter->isVisible(),
            QString("%1, %2, then %3 points").arg(all).arg(reduced).arg(again));
  }

  trk.setColorizeSource(before);
  trk.setReadOnlyMode(wasReadOnly);
  QTabWidget* tabs = tabsOf(h.canvas);
  if (nullptr != tabs) {
    tabs->setCurrentIndex(0);
    settle(100);
    const bool isOnMap =
        !window.isNull() && window->isVisible() && windowHistory->isVisible() && windowFilter->isVisible();
    closeDetails(h.canvas);
    const bool areGone = window.isNull() && windowHistory.isNull() && windowFilter.isNull();
    verdict("the windows of the details stay open on the map tab and close with the details", isOnMap && areGone,
            QString("on the map tab %1, gone %2").arg(isOnMap).arg(areGone));
  }
}

/** The help button of the track details opens their page in the help. */
void checkDetailsHelp(CHarness& h) {
  h.trk->edit();
  settle(500);
  QPointer<CDetailsTrk> details;
  const QList<CDetailsTrk*>& allDetails = h.main->findChildren<CDetailsTrk*>();
  for (CDetailsTrk* candidate : allDetails) {
    details = candidate->isVisible() ? candidate : details.data();
  }
  QToolButton* button = details.isNull() ? nullptr : details->findChild<QToolButton*>("toolHelp");
  if (nullptr == button) {
    verdict("the help button of the track details opens their page", false, "no track details or no button");
    closeDetails(h.canvas);
    return;
  }
  button->click();
  settle(500);
  QString shown;
  bool isVisible = false;
  const QList<CHelp*>& helps = h.main->findChildren<CHelp*>();
  for (CHelp* help : helps) {
    const CHelpBrowser* browser = help->findChild<CHelpBrowser*>();
    if (nullptr != browser) {
      shown = browser->url().toLocalFile();
      isVisible = help->isVisible();
      help->close();
    }
  }
  closeDetails(h.canvas);
  verdict("the help button of the track details opens their page",
          isVisible && shown.endsWith("/pages/track-details.html"),
          QString("visible %1, %2").arg(isVisible).arg(shown));
}

/** The overview of a track draws to any size: the maps all over it, the outline of the track whole. */
void checkOverviewSize(CHarness& h) {
  const QList<QSize> sizes = {QSize(500, 150), QSize(150, 400)};
  const QColor background(Qt::magenta);
  CPlotTrack map(h.main);
  map.setWindowFlags(Qt::Tool);
  QPalette palette = map.palette();
  palette.setColor(QPalette::Window, background);
  map.setPalette(palette);
  map.setTrack(h.trk);

  QPolygonF square;
  for (const QPointF& pt : {QPointF(0, 0), QPointF(0.01, 0), QPointF(0.01, 0.01), QPointF(0, 0.01), QPointF(0, 0)}) {
    square << pt;
  }
  CPlotTrack outline(h.main);
  outline.setWindowFlags(Qt::Tool);
  outline.setTrack(square);

  QStringList wrong;
  for (const QSize& size : sizes) {
    const QString name = QString("%1x%2").arg(size.width()).arg(size.height());
    map.resize(size);
    map.show();
    settle(1500);
    const QImage imageMap = map.grab().toImage();
    // near each corner, inside the rounded frame: neither the window nor the white below the maps
    const QRect inner = map.rect().adjusted(12, 12, -12, -12);
    for (const QPoint& pt : {inner.topLeft(), inner.topRight(), inner.bottomLeft(), inner.bottomRight()}) {
      const QRect spot(pt - QPoint(2, 2), QSize(5, 5));
      bool isEmpty = true;
      for (int y = spot.top(); y <= spot.bottom(); y++) {
        for (int x = spot.left(); x <= spot.right(); x++) {
          const QColor color = imageMap.pixelColor(x, y);
          isEmpty = isEmpty && (color == background || color == QColor(Qt::white));
        }
      }
      if (isEmpty) {
        wrong << QString("%1: no map at %2,%3").arg(name).arg(pt.x()).arg(pt.y());
      }
    }
    if (map.size() != size) {
      wrong << QString("%1: the map is %2x%3").arg(name).arg(map.width()).arg(map.height());
    }

    outline.resize(size);
    outline.show();
    settle(50);
    const QImage imageLine = outline.grab().toImage();
    QRect box;
    for (int y = 0; y < imageLine.height(); y++) {
      for (int x = 0; x < imageLine.width(); x++) {
        if (imageLine.pixelColor(x, y) == QColor(Qt::darkBlue)) {
          box |= QRect(x, y, 1, 1);
        }
      }
    }
    // a square as high or wide as the short side, in the middle
    const qint32 side = qMin(size.width(), size.height());
    const QPoint offset = box.center() - outline.rect().center();
    if (qAbs(box.width() - box.height()) > 4 || box.width() < side - 16 || box.width() > side ||
        offset.manhattanLength() > 4) {
      wrong << QString("%1: the outline is %2x%3, %4,%5 off the middle")
                   .arg(name)
                   .arg(box.width())
                   .arg(box.height())
                   .arg(offset.x())
                   .arg(offset.y());
    }
  }
  verdict("the overview of a track draws to a wide and to a tall size", wrong.isEmpty(), wrong.join("; "));

  const QList<IGisItem::key_t> keys = {h.trk->getKey()};
  CCombineTrk dialog(keys, keys, h.main);
  dialog.show();
  settle(200);
  const QWidget* preview = dialog.findChild<QWidget*>("plotTrack");
  const QList<QListWidget*> lists = dialog.findChildren<QListWidget*>();
  const qint32 left = lists.first()->geometry().left();
  verdict("the preview of Combine Tracks takes the width of the dialog",
          150 <= preview->height() && left == preview->geometry().left() &&
              dialog.width() - 2 * left <= preview->width() + 2,
          QString("%1x%2 in a dialog %3 wide").arg(preview->width()).arg(preview->height()).arg(dialog.width()));
}

/** The overview zooms in by the mouse wheel and back to the whole track by its button. */
void checkOverviewZoom(CHarness& h) {
  CPlotTrack map(h.main);
  map.setWindowFlags(Qt::Tool);
  map.resize(300, 300);
  map.setTrack(h.trk);
  // the wheel zooms around the point in focus: the one nearest the middle of the track's area [rad]
  const QPointF middle = h.trk->getBoundingRect().center();
  const CTrackData::trkpt_t* focus = nullptr;
  qreal distanceFocus = 0;
  for (qint32 i = 0; i < h.trk->getNumberOfVisiblePoints(); i++) {
    const CTrackData::trkpt_t* pt = h.trk->getTrackData().getTrkPtByVisibleIndex(i);
    const qreal distance = QLineF(middle, QPointF(pt->lon, pt->lat) * DEG_TO_RAD).length();
    if (focus == nullptr || distance < distanceFocus) {
      focus = pt;
      distanceFocus = distance;
    }
  }
  map.setMouseFocus(focus);
  map.show();
  settle(1500);
  QToolButton* button = map.findChild<QToolButton*>();
  // the width of the track in the image
  const auto trackWidth = [&map]() {
    const QImage image = map.grab().toImage();
    qint32 left = image.width();
    qint32 right = -1;
    for (qint32 y = 0; y < image.height(); y++) {
      for (qint32 x = 0; x < image.width(); x++) {
        if (image.pixelColor(x, y) == QColor(Qt::darkBlue)) {
          left = qMin(left, x);
          right = qMax(right, x);
        }
      }
    }
    return right - left;
  };
  // in: a step as the map view zooms in
  const qint32 in = CMainWindow::self().flipMouseWheel() ? -120 : 120;
  const auto wheel = [&map](qint32 delta) {
    const QPointF pos = map.rect().center();
    QWheelEvent e(pos, map.mapToGlobal(pos), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier,
                  Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&map, &e);
    settle(1500);
  };

  const qint32 whole = trackWidth();
  const bool isOffWhole = !button->isEnabled();
  wheel(in);
  wheel(in);
  const qint32 zoomed = trackWidth();
  const bool isOnZoomed = button->isEnabled();
  button->click();
  settle(1500);
  const qint32 back = trackWidth();
  const bool isOffBack = !button->isEnabled();
  wheel(-in);
  const qint32 out = trackWidth();
  // the other way round with View->Flip Mouse Wheel
  QAction* actionFlip = h.main->findChild<QAction*>("actionFlipMouseWheel");
  actionFlip->toggle();
  wheel(-in);
  const qint32 flipped = trackWidth();
  actionFlip->toggle();
  verdict(
      "the overview zooms in by the wheel as the map view does, its button shows the whole track, no zoom out past "
      "it",
      isOffWhole && isOnZoomed && isOffBack && zoomed > whole * 3 / 2 && qAbs(back - whole) <= 2 &&
          qAbs(out - whole) <= 2 && flipped > whole * 6 / 5,
      QString("track %1 px wide, zoomed %2, back %3, out %4, flipped %5; button %6 %7 %8")
          .arg(whole)
          .arg(zoomed)
          .arg(back)
          .arg(out)
          .arg(flipped)
          .arg(isOffWhole)
          .arg(isOnZoomed)
          .arg(isOffBack));
}

/** The pictures of tracks get all their tiles from a slow and from a fast server, the map zooms meanwhile. */
void checkSlowMap(CHarness& h) {
  constexpr qint32 kSlowMs = 6000;
  qint32 replyMs = 0;
  qint32 spreadMs = 0;
  constexpr qint32 kTimeoutMs = 60000;

  const auto tileOf = [](qint32 size) {
    QImage image(size, size, QImage::Format_RGB32);
    image.fill(QColor(0, 160, 0));
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return data;
  };
  const QByteArray tile = tileOf(256);
  const QByteArray tileLarge = tileOf(512);
  bool isMixed = false;

  QTcpServer server;
  qint32 replies = 0;
  QHash<QByteArray, qint32> requests;
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
    while (QTcpSocket* socket = server.nextPendingConnection()) {
      QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
      QObject::connect(
          socket, &QTcpSocket::readyRead, socket,
          [&, socket]() {
            requests[socket->readLine()]++;
            // not in the order of the requests
            const qint32 delay = replyMs + (requests.size() * 7 % 5) * spreadMs;
            QTimer::singleShot(delay, socket, [&, socket]() {
              socket->readAll();
              const QByteArray& data = isMixed && replies % 2 == 1 ? tileLarge : tile;
              socket->write("HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nConnection: close\r\nContent-Length: " +
                            QByteArray::number(data.size()) + "\r\n\r\n" + data);
              socket->disconnectFromHost();
              replies++;
            });
          },
          Qt::SingleShotConnection);
    }
  });
  const QTemporaryDir dir;
  if (!server.listen(QHostAddress::LocalHost)) {
    verdict("a local tile server starts", false, server.errorString());
    return;
  }
  // each map has tiles of its own, none in the cache; all files first: a new one reloads the maps
  const QStringList names = {"fast", "mixed", "view", "slow"};
  for (const QString& name : names) {
    QFile file(dir.filePath(name + ".tms"));
    if (file.open(QIODevice::WriteOnly)) {
      file.write(
          QString("<TMS><Title>%1</Title><MinZoomLevel>1</MinZoomLevel><MaxZoomLevel>18</MaxZoomLevel>"
                  "<Layer idx=\"0\"><Title>%1</Title><ServerUrl>http://127.0.0.1:%2/%1/{z}/{x}/{y}.png</ServerUrl>"
                  "</Layer></TMS>")
              .arg(name)
              .arg(server.serverPort())
              .toUtf8());
    }
  }
  CMapDraw::setupMapPath(dir.path());
  const auto showMap = [&](const QString& name) {
    h.canvas->setMap(dir.filePath(name + ".tms"));
    settle(500);
  };

  // [%] of the picture; the shading of the elevation data covers a missing tile, too, but in gray
  const auto mapped = [](const QImage& picture) {
    qint32 green = 0;
    for (qint32 y = 0; y < picture.height(); y++) {
      for (qint32 x = 0; x < picture.width(); x++) {
        const QColor color = picture.pixelColor(x, y);
        green += color.green() > color.red() + 40 && color.green() > color.blue() + 40 ? 1 : 0;
      }
    }
    return 100 * green / qMax(1, picture.width() * picture.height());
  };
  // the rest is the line
  constexpr qint32 kMinMapped = 90;

  const QStringList namesFast = {"fast", "mixed"};
  for (const QString& name : namesFast) {
    isMixed = name == "mixed";
    showMap(name);
    CPlotTrack map(h.main);
    map.setWindowFlags(Qt::Tool);
    map.resize(500, 500);
    map.setTrack(h.trk);
    map.show();
    const bool isDone = QTest::qWaitFor([&map]() { return map.isDrawComplete(); }, 20000);
    const qint32 mappedMap = mapped(map.grab().toImage());
    verdict(QString("the track details map has all tiles of a fast server, %1").arg(name),
            isDone && kMinMapped <= mappedMap,
            QString("%1 % mapped, done %2, %3 replies").arg(mappedMap).arg(isDone).arg(replies));
  }
  isMixed = false;

  // slow enough for redraws while tiles are on their way
  replyMs = 900;
  spreadMs = 200;
  requests.clear();
  showMap("view");
  h.canvas->zoomTo(h.trk->getBoundingRect());
  const bool isViewDone = QTest::qWaitFor([&requests]() { return !requests.isEmpty(); }, 5000) &&
                          QTest::qWaitFor([&h]() { return h.canvas->isDrawComplete(); }, kTimeoutMs);
  settle(500);
  const qint32 mappedView = mapped(h.canvas->grab().toImage());
  const qint32 repeated = std::count_if(requests.cbegin(), requests.cend(), [](qint32 count) { return count > 1; });
  verdict("the map view gets each tile of a slow server once",
          isViewDone && !requests.isEmpty() && repeated == 0 && kMinMapped <= mappedView,
          QString("%1 % mapped, %2 tiles, %3 of them repeated").arg(mappedView).arg(requests.size()).arg(repeated));

  replies = 0;
  replyMs = kSlowMs;
  spreadMs = 0;
  showMap("slow");
  // both at once: a server this slow takes its time
  CPlotTrack map(h.main);
  map.setWindowFlags(Qt::Tool);
  map.resize(500, 500);
  map.setTrack(h.trk);
  CDiaryTiles diary(*h.trk->getParentProject(), h.main);
  QImage picture;
  bool isDiaryDone = false;
  QObject::connect(&diary, &CDiaryTiles::sigTile, &diary, [&picture](const QString&, const QJsonObject& each) {
    picture.loadFromData(QByteArray::fromBase64(each["image"].toString().section(',', 1).toLatin1()));
  });
  QObject::connect(&diary, &CDiaryTiles::sigFinished, &diary, [&isDiaryDone]() { isDiaryDone = true; });

  QElapsedTimer time;
  time.start();
  map.show();
  diary.slotDraw({h.trk->getKey().item});
  // the wheel zooms the line, tiles still missing
  const auto lineOf = [&map]() {
    const QImage shown = map.grab().toImage();
    QRegion line;
    for (qint32 y = 0; y < shown.height(); y++) {
      for (qint32 x = 0; x < shown.width(); x++) {
        if (shown.pixelColor(x, y) == QColor(Qt::darkBlue)) {
          line += QRect(x, y, 1, 1);
        }
      }
    }
    return line;
  };
  settle(2000);
  const QRegion lineWhole = lineOf();
  const QPointF pos = map.rect().center();
  QWheelEvent wheel(pos, map.mapToGlobal(pos), QPoint(), QPoint(0, CMainWindow::self().flipMouseWheel() ? -120 : 120),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QCoreApplication::sendEvent(&map, &wheel);
  settle(2000);
  verdict("the track details map zooms while it waits for tiles",
          !lineWhole.isEmpty() && lineOf() != lineWhole && !map.isDrawComplete(),
          QString("line drawn %1, zoomed %2, %3 replies")
              .arg(!lineWhole.isEmpty())
              .arg(lineOf() != lineWhole)
              .arg(replies));

  // the first tiles show before the last ones are there
  qint32 mappedEarly = 0;
  const bool isDone = QTest::qWaitFor(
      [&]() {
        if (!map.isDrawComplete() && mappedEarly == 0) {
          mappedEarly = mapped(map.grab().toImage());
        }
        return isDiaryDone && map.isDrawComplete();
      },
      kTimeoutMs);
  const QString detail = QString("%1 % mapped, both done %2 after %3 ms, %4 replies");
  const qint32 mappedMap = mapped(map.grab().toImage());
  verdict(
      "the track details map shows the tiles as they arrive, all of them in the end",
      isDone && 0 < mappedEarly && kMinMapped <= mappedMap,
      detail.arg(mappedMap).arg(isDone).arg(time.elapsed()).arg(replies) + QString(", %1 % at first").arg(mappedEarly));
  const qint32 mappedDiary = mapped(picture);
  verdict("the picture of a track in the project details waits for all tiles of a slow server",
          isDone && kMinMapped <= mappedDiary, detail.arg(mappedDiary).arg(isDone).arg(time.elapsed()).arg(replies));
}

/** The question about unsaved changes of the scenario, when the tab is closed or another scenario is selected */
void checkUnsavedScenario(CHarness& h) {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QTemporaryDir dir;
  scenarios.setFolder(dir.path());
  const CTrkScenario standard = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  const QString id = scenarios.saveAs("Mine", standard);
  const QString idBefore = h.trk->getScenarioId();
  h.trk->setScenarioId(id);
  QTabWidget* tabs = tabsOf(h.canvas);

  const auto open = [&h]() {
    h.resetMap();
    h.trk->edit();
    settle(300);
    QPointer<CDetailsTrk> details;
    const QList<CDetailsTrk*>& allDetails = h.main->findChildren<CDetailsTrk*>();
    for (CDetailsTrk* candidate : allDetails) {
      details = candidate->isVisible() ? candidate : details.data();
    }
    return details;
  };
  const auto change = [](CDetailsTrk* details, qint32 rows) {
    CTrkScenario scenario = details->getScenario();
    scenario.setRows(rows);
    details->setScenario(scenario);
  };
  const auto closeTab = [tabs](QWidget* details) { emit tabs->tabCloseRequested(tabs->indexOf(details)); };
  const auto closeCurrent = [&h](QWidget*) { h.main->findChild<QAction*>("actionCloseTab")->trigger(); };
  /* do it, answer the question with the button, and look if there was one, with Cancel as default */
  const auto answer = [&h](QMessageBox::StandardButton button, const std::function<void()>& act) {
    bool isAsked = false;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, h.main, [&isAsked, button]() {
      if (QMessageBox* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
        isAsked = box->defaultButton() == box->button(QMessageBox::Cancel);
        box->button(button)->click();
      }
    });
    timer.start(200);
    act();
    settle(300);
    return isAsked;
  };

  {
    const QPointer<CDetailsTrk> details = open();
    const bool isAsked = answer(QMessageBox::Cancel, [&]() { closeTab(details); });
    verdict("the details close without a question if the scenario has no changes", !isAsked && details.isNull(),
            QString("asked %1").arg(isAsked));
  }

  for (const auto& [way, close] : {std::pair<QString, std::function<void(QWidget*)>>{"its button", closeTab},
                                   std::pair<QString, std::function<void(QWidget*)>>{"the menu", closeCurrent}}) {
    QPointer<CDetailsTrk> details = open();
    change(details, 9);
    const bool isAsked = answer(QMessageBox::Cancel, [&]() { close(details); });
    const bool isKept = !details.isNull() && details->getScenario().rows() == 9;
    const bool isAskedAgain = answer(QMessageBox::Discard, [&]() { close(details); });
    const bool isDiscarded = details.isNull() && scenarios.get(id).scenario == standard;

    details = open();
    change(details, 10);
    const bool isAskedToSave = answer(QMessageBox::Save, [&]() { close(details); });
    const bool isSaved = details.isNull() && scenarios.get(id).scenario.rows() == 10;
    scenarios.save(id, standard);
    verdict("a tab with unsaved changes of the scenario asks before it closes by " + way,
            isAsked && isKept && isAskedAgain && isDiscarded && isAskedToSave && isSaved,
            QString("kept %1 discarded %2 saved %3").arg(isKept).arg(isDiscarded).arg(isSaved));
  }

  {
    const QPointer<CDetailsTrk> details = open();
    QComboBox* combo = details->findChild<QComboBox*>("comboScenario");
    const auto select = [combo](const QString& name) {
      combo->setCurrentIndex(combo->findText(name));
      emit combo->activated(combo->currentIndex());
    };
    change(details, 9);
    const bool isAsked = answer(QMessageBox::Cancel, [&]() { select("Standard"); });
    const bool isKept = combo->currentText() == "Mine *" && details->getScenario().rows() == 9;
    const bool isAskedToSave = answer(QMessageBox::Save, [&]() { select("Standard"); });
    const bool isSaved = combo->currentText() == "Standard" && scenarios.get(id).scenario.rows() == 9;
    change(details, 11);
    const bool isAskedAgain = answer(QMessageBox::Discard, [&]() { select("Mine"); });
    const bool isDiscarded = combo->currentText() == "Mine" && details->getScenario().rows() == 9 &&
                             scenarios.get(CTrkScenarioStore::kStandard).scenario == standard;
    verdict("unsaved changes of the scenario ask before another one is selected",
            isAsked && isKept && isAskedToSave && isSaved && isAskedAgain && isDiscarded,
            QString("kept %1 saved %2 discarded %3").arg(isKept).arg(isSaved).arg(isDiscarded));
    closeDetails(h.canvas);
  }

  {
    CGisWorkspace& workspace = CGisWorkspace::self();
    const QList<IGisItem::key_t> keys{h.trk->getKey()};
    const auto checkedScenario = [&]() {
      const std::unique_ptr<QMenu> menu(workspace.getScenarioMenu(keys, nullptr));
      QStringList names;
      const QList<QAction*>& actions = menu->actions();
      for (const QAction* action : actions) {
        if (action->isChecked()) {
          names << action->text();
        }
      }
      return names.join(' ');
    };
    const qsizetype sizeHistory = h.trk->getHistory().events.size();
    const QPointer<CDetailsTrk> details = open();
    QComboBox* combo = details->findChild<QComboBox*>("comboScenario");
    change(details, 10);
    const bool isAsked =
        answer(QMessageBox::Cancel, [&]() { workspace.setScenarioTrkByKey(keys, CTrkScenarioStore::kStandard); });
    const bool isKept = combo->currentText() == "Mine *" && checkedScenario() == "Mine";
    const bool isAskedAgain =
        answer(QMessageBox::Discard, [&]() { workspace.setScenarioTrkByKey(keys, CTrkScenarioStore::kStandard); });
    const bool isShown = combo->currentText() == "Standard" && checkedScenario() == "Standard";

    change(details, 11);
    tabs->setCurrentIndex(0);
    settle(500);
    const QImage& before = h.canvas->grab().toImage();
    QTimer::singleShot(50, h.main, []() { CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis); });
    const bool isAskedOnMap = answer(QMessageBox::Cancel, [&]() { workspace.setScenarioTrkByKey(keys, id); });
    settle(500);
    const QImage& after = h.canvas->grab().toImage();
    verdict("the map shows the project again after a question about the scenario", isAskedOnMap && after == before,
            QString("asked %1").arg(isAskedOnMap));

    h.trk->setMode(CGisItemTrk::eModeRange, "selftest");
    const bool isAskedInRange = answer(QMessageBox::Cancel, [&]() { workspace.setScenarioTrkByKey(keys, id); });
    h.trk->setMode(CGisItemTrk::eModeNormal, "selftest");
    verdict("the workspace leaves the scenario of open details alone while a range is marked",
            !isAskedInRange && checkedScenario() == "Standard", checkedScenario());
    details->setScenario(standard);

    closeDetails(h.canvas);
    workspace.setScenarioTrkByKey(keys, id);
    const bool isStored = h.trk->getScenarioId() == id && checkedScenario() == "Mine";
    verdict(
        "the workspace sets the scenario of a track with open and with closed details",
        isAsked && isKept && isAskedAgain && isShown && isStored && h.trk->getHistory().events.size() == sizeHistory,
        QString("kept %1 shown %2 stored %3").arg(isKept).arg(isShown).arg(isStored));
  }

  {
    const QPointer<CDetailsTrk> details = open();
    change(details, 12);
    bool wasOpen = false;
    QTimer::singleShot(200, h.main, [&details, &wasOpen]() {
      wasOpen = nullptr != QApplication::activeModalWidget();
      // as a device with the track that is unplugged
      delete details.data();
    });
    const qint32 before = tabs->count();
    closeTab(details);
    settle(300);
    verdict("the details go away while the question about unsaved changes is open",
            wasOpen && details.isNull() && tabs->count() == before - 1 && nullptr == QApplication::activeModalWidget(),
            QString("open %1, %2 tabs, then %3").arg(wasOpen).arg(before).arg(tabs->count()));
  }

  h.trk->setScenarioId(idBefore);
  scenarios.setFolder("");
  settle(60);
}

/** The columns of the track points and "Show Labels" as parts of the scenario */
void checkScenarioColumns(CHarness& h) {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const CTrkScenario standard = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  CTrackData data = h.trk->getTrackData();
  CGisItemTrk trk1(data, nullptr);
  CGisItemTrk trk2(data, nullptr);
  CDetailsTrk details(trk1);
  CDetailsTrk other(trk2);
  const auto tableOf = [](const CDetailsTrk& d) { return d.findChild<CTableTrk*>("treeTrackPoint"); };
  const auto shown = [&tableOf](const CDetailsTrk& d) {
    const QTreeView* table = tableOf(d);
    QStringList names;
    for (qint32 visual = 0; visual < table->header()->count(); visual++) {
      const qint32 column = table->header()->logicalIndex(visual);
      if (!table->isColumnHidden(column)) {
        names << table->model()->headerData(column, Qt::Horizontal).toString();
      }
    }
    return names.join(' ');
  };
  const auto mark = [](const CDetailsTrk& d) { return d.findChild<QComboBox*>("comboScenario")->currentText(); };
  const auto toggle = [&tableOf](const CDetailsTrk& d, const QString& name) {
    QTimer::singleShot(100, &d, [name]() {
      QMenu* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if (nullptr == menu) {
        return;
      }
      const QList<QAction*>& entries = menu->actions();
      for (QAction* action : entries) {
        if (action->text() == name) {
          action->trigger();
        }
      }
      menu->close();
    });
    emit tableOf(d)->header()->customContextMenuRequested({5, 5});
  };

  const QString before = shown(details);
  {
    const bool isClean = mark(details) == "Standard";
    tableOf(details)->setColumnWidth(CTableTrk::eColTime, 400);
    const bool isWidthFree = mark(details) == "Standard";
    toggle(details, "Time");
    const QString hidden = shown(details);
    const bool isMarked = mark(details) == "Standard *";
    toggle(details, "Time");
    verdict("a hidden column changes the scenario, shown again it has its place, and a width changes nothing",
            isClean && isWidthFree && isMarked && hidden == QString(before).remove("Time ") &&
                shown(details) == before && mark(details) == "Standard" && shown(other) == before,
            QString("%1 %2 | %3 | %4").arg(isClean).arg(isWidthFree).arg(hidden, shown(details)));
  }

  {
    QHeaderView* header = tableOf(details)->header();
    header->moveSection(header->visualIndex(CTableTrk::eColPosition), 1);
    const QString moved = shown(details);
    const bool isMarked = mark(details) == "Standard *";
    other.setScenario(details.getScenario());
    const QString taken = shown(other);
    details.setScenario(standard);
    other.setScenario(standard);
    verdict("a moved column changes the scenario, and the table follows the scenario",
            isMarked && moved.startsWith("# Position Time") && taken == moved && shown(details) == before &&
                shown(other) == before,
            QString("%1 | %2 | %3").arg(moved, taken, shown(details)));
  }

  {
    CTrkScenario scenario = standard;
    scenario.setPointColumns({"#num", "lacking:value", "#ele"});
    details.setScenario(scenario);
    const QString without = shown(details);
    toggle(details, "Time");
    const QStringList& keys = details.getScenario().pointColumns();
    verdict("a column of a value the track lacks stays in the scenario",
            without == "# Ele." && keys.size() == 4 && keys.contains("lacking:value") && keys.contains("#time"),
            without + " | " + keys.join(' '));
    details.setScenario(standard);
  }

  {
    SETTINGS;
    const QVariant settingBefore = cfg.value("Plot/showWptLabels");
    CPlotWidget* plot1 = details.findChild<CPlotWidget*>("plotGraph1");
    CPlotWidget* plot2 = details.findChild<CPlotWidget*>("plotGraph2");
    const bool isOff = !plot1->getStyle().showMarkerLabels;
    plot1->findChild<CPlotController*>()->setShowLabels(true);
    const bool isOn = plot2->getStyle().showMarkerLabels && details.getScenario().areLabelsShown();
    const bool isMarked = mark(details) == "Standard *";
    const bool isOther = other.findChild<CPlotWidget*>("plotGraph1")->getStyle().showMarkerLabels;
    details.setScenario(standard);
    const bool isBack = !plot1->getStyle().showMarkerLabels && mark(details) == "Standard";
    verdict("Show Labels changes the scenario, not the setting of the map profile",
            isOff && isOn && isMarked && !isOther && isBack && cfg.value("Plot/showWptLabels") == settingBefore,
            QString("%1%2%3%4%5").arg(isOff).arg(isOn).arg(isMarked).arg(isOther).arg(isBack));
  }
}

/** The graph limits of the scenario, with a graph outside the details as the profile on the map is */
void checkScenarioLimits(CHarness& h) {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QTemporaryDir dir;
  scenarios.setFolder(dir.path());
  const QString ele = CKnownExtension::internalEle;
  const CTrkScenario standard = scenarios.get(CTrkScenarioStore::kStandard).scenario;
  const QString idBefore = h.trk->getScenarioId();
  h.trk->setScenarioId(scenarios.saveAs("Mine", standard));
  const QString id = h.trk->getScenarioId();

  CPlotWidget plot(nullptr);
  plot.resize(400, 200);
  plot.show();
  CPlotController* controller = new CPlotController(*h.trk, &plot, "probeLimits", &plot);
  controller->setSetup({{{ele}}}, true);
  const auto range = [&plot]() {
    const CPlotData::extent_t view = plot.yView(CPlotData::YSide::eLeft);
    const qreal scale = plot.getData().yAxisLeft.scale;
    return QString("%1..%2").arg(qRound(view.min * scale)).arg(qRound(view.max * scale));
  };
  settle(60);
  const QString rangeBefore = range();

  h.resetMap();
  h.trk->edit();
  settle(300);
  QPointer<CDetailsTrk> details;
  const QList<CDetailsTrk*>& allDetails = h.main->findChildren<CDetailsTrk*>();
  for (CDetailsTrk* candidate : allDetails) {
    details = candidate->isVisible() ? candidate : details.data();
  }
  const QComboBox* combo = details->findChild<QComboBox*>("comboScenario");
  CLimit& limit = h.trk->getGraphLimit(ele);

  /* the two fields of the dialog and its hint */
  const auto fields = [](CGisItemTrk& trk) {
    const QString key = CKnownExtension::internalEle;
    const CPlotLimitsDialog dialog(trk, {key}, nullptr);
    const auto shown = [&dialog, &key](const QString& name) {
      const QLineEdit* edit = dialog.findChild<QDoubleSpinBox*>(name + key)->findChild<QLineEdit*>();
      return edit->text().isEmpty() ? edit->placeholderText() : edit->text();
    };
    return QString("%1..%2 %3")
        .arg(shown("spinMin_"), shown("spinMax_"), dialog.findChild<QLabel*>("labelHint")->text());
  };

  {
    const QString shown = fields(*h.trk);
    verdict("limits are of the scenario and automatic as default",
            limit.isDefault() && shown.startsWith("auto..auto") && shown.contains("\"Mine\"") &&
                combo->currentText() == "Mine",
            QString("%1 | %2").arg(shown, combo->currentText()));
  }

  {
    limit.setMin(100);
    limit.setMax(4000);
    settle(60);
    const bool isMarked = combo->currentText() == "Mine *";
    const bool isStored = scenarios.get(id).scenario != standard;
    verdict("limits of the scenario change the scenario and work in every graph of the track",
            isMarked && !isStored && range() == "100..4000", QString("%1, %2").arg(combo->currentText(), range()));
  }

  {
    const QString slope = CKnownExtension::internalSlope;
    CLimit& limitSlope = h.trk->getGraphLimit(slope);
    const CTrkScenario before = details->getScenario();
    const IUnit::slope_mode_e mode = IUnit::getSlopeMode();
    IUnit::setSlopeMode(IUnit::eSlopePercent);
    limitSlope.setMax(100);
    const qreal percent = limitSlope.getMax();
    IUnit::setSlopeMode(IUnit::eSlopeDegrees);
    const qreal degrees = limitSlope.getMax();
    IUnit::setSlopeMode(mode);
    details->setScenario(before);
    verdict("a limit of the scenario for the slope follows the unit",
            qAbs(percent - 100) < 0.01 && qAbs(degrees - 45) < 0.01,
            QString("%1 percent, %2 degrees").arg(percent).arg(degrees));
  }

  {
    details->findChild<QAction*>("actionSaveScenario")->trigger();
    CTrackData data = h.trk->getTrackData();
    CGisItemTrk other(data, nullptr);
    const QString without = fields(other);
    other.setScenarioId(id);
    const QString with = fields(other);
    CLimit& limitOther = other.getGraphLimit(ele);
    const bool isFollowing = qFuzzyCompare(limitOther.getMin(), 100) && qFuzzyCompare(limitOther.getMax(), 4000);
    limitOther.setMode(CLimit::eModeUser);
    const QString own = fields(other);
    verdict("another track with the scenario follows its limits, unless it has its own",
            combo->currentText() == "Mine" && without.startsWith("auto..auto") && isFollowing &&
                with == fields(*h.trk) && with.startsWith("100") && own.startsWith("auto..auto") &&
                limitOther.getMin() == NOFLOAT,
            QString("without %1 | with %2 | own %3").arg(without, with, own));
  }

  {
    limit.setMin(200);
    settle(60);
    const QString rangeChanged = range();
    // as discarded
    delete details.data();
    settle(60);
    const QString rangeClosed = range();
    CTrkScenario changed = scenarios.get(id).scenario;
    changed.setLimit(ele, {300, 3000});
    scenarios.save(id, changed);
    settle(60);
    const QString rangeSaved = range();
    scenarios.remove(id);
    settle(60);
    verdict("without the details a track has the limits of the stored scenario",
            rangeChanged == "200..4000" && rangeClosed == "100..4000" && rangeSaved == "300..3000" &&
                range() == rangeBefore,
            QString("%1, closed %2, saved %3, removed %4").arg(rangeChanged, rangeClosed, rangeSaved, range()));
  }

  h.trk->setScenarioId(idBefore);
  scenarios.setFolder("");
  settle(60);
}

/** The track details and the map profile in the running application, beyond what the recorder records. */
void checkTrackDetails(CHarness& h) {
  // the cases name cells of this layout, whatever the built-in "Standard" is
  const std::optional<CTrkScenario>& layout = CTrkScenario::fromJson(QJsonDocument::fromJson(R"({
    "rows": [100, 100, 100, 100, 100, 100, 100, 100],
    "columns": [100, 100, 100, 100, 100, 100, 100, 100, 100, 100],
    "parts": [
      {"type": "graph", "cells": [0, 0, 7, 2], "id": 1, "setup": ["distance", "activity line", "Lql:ele", "Lql:dem"]},
      {"type": "graph", "cells": [0, 2, 7, 2], "id": 2, "setup": ["distance", "activity line", "Lql:speeddist"]},
      {"type": "graph", "cells": [0, 4, 7, 2], "id": 3, "setup": ["time", "activity line", "Lql:progress"]},
      {"type": "points", "cells": [0, 6, 7, 2]},
      {"type": "map", "cells": [7, 0, 3, 4]},
      {"type": "summary", "cells": [7, 4, 3, 1]},
      {"type": "comment", "cells": [7, 5, 3, 1]},
      {"type": "point info", "cells": [7, 6, 3, 2]}
    ]})")
                                                                         .object());
  verdict("the track details cases have their own layout", layout.has_value(), "");
  if (!layout) {
    return;
  }
  CTrkScenarioStore::self().setBuiltInStandard(*layout);

  CMainWindow* main = h.main;
  CCanvas* canvas = h.canvas;
  CGisItemTrk* trk = h.trk;
  const auto resetMap = [&h]() { h.resetMap(); };

  {
    resetMap();
    trk->edit();
    settle(500);
    CPlotWidget* plot = nullptr;
    const QList<CPlotWidget*>& plots = main->findChildren<CPlotWidget*>("plotGraph1");
    for (CPlotWidget* candidate : plots) {
      if (candidate->isVisible() && NOFLOAT != candidate->xAt(center(candidate).x())) {
        plot = candidate;
        break;
      }
    }
    if (nullptr == plot) {
      verdict("the details tab shows its graphs", false, "the details tab shows no profile");
    } else {
      checkDetailsGraphsShareX(plot);
      checkDetailsGraphs(*trk, plot);
      checkGraphDialogs(*trk, plot);
      checkReadout(plot);
      checkScenarios(plot);
      checkArrangeDialog(plot);
      checkStoredScenarios(*trk, plot);
      checkTrackScenario(*trk);
    }
    closeDetails(canvas);
  }

  checkReadoutTracks(h);
  checkOverviewSize(h);
  checkDetailsHelp(h);
  checkOverviewZoom(h);
  checkTrackInfo(h);
  checkDetailsHeader(h);
  checkUnsavedScenario(h);
  checkScenarioLimits(h);
  checkScenarioColumns(h);

  {
    const QString name =
        "the overview of the details is hidden before its map copy has activated maps and elevation data";
    resetMap();
    trk->edit();
    QWidget* overview = nullptr;
    const QList<QWidget*>& widgets = main->findChildren<QWidget*>("plotTrack");
    for (QWidget* candidate : widgets) {
      overview = candidate->isVisible() ? candidate : overview;
    }
    const auto hasCopy = [&overview]() { return nullptr != overview && nullptr != overview->findChild<CCanvas*>(); };
    const bool wasCopied = QTest::qWaitFor(hasCopy, 2000);
    if (nullptr != overview) {
      overview->hide();
    }
    const bool isGone = !hasCopy();
    // as in a dialog's exec(): the lists of the copy still wait for their deleteLater(), which settle() would run
    QEventLoop loop;
    QTimer::singleShot(300, &loop, &QEventLoop::quit);
    loop.exec();
    if (nullptr != overview) {
      overview->show();
    }
    verdict(name, wasCopied && isGone, QString("map copy made %1, gone %2").arg(wasCopied).arg(isGone));
    settle(500);
    closeDetails(canvas);
  }

  const bool wasReadOnly = trk->isReadOnly();
  for (const QString& opener :
       {QString("actionGraphSetup"), QString("actionGraphLimits"), QString("actionSaveScenarioAs"),
        QString("toolSetEnergyCycling"), QString("comment"), QString("links")}) {
    const QString name = "the details go away while a dialog is open: " + opener;
    resetMap();
    trk->setReadOnlyMode(false);
    trk->edit();
    settle(500);
    QPointer<QWidget> details;
    const QList<CPlotWidget*>& plots = main->findChildren<CPlotWidget*>("plotGraph1");
    for (CPlotWidget* plot : plots) {
      for (QWidget* w = plot; nullptr != w && details.isNull(); w = w->parentWidget()) {
        details = w->inherits("CDetailsTrk") ? w : nullptr;
      }
    }
    bool wasOpen = false;
    if (!details.isNull()) {
      QTimer::singleShot(200, main, [&details, &wasOpen]() {
        wasOpen = nullptr != QApplication::activeModalWidget();
        // as a device with the track that is unplugged
        delete details;
      });
      if (QAction* action = details->findChild<QAction*>(opener); nullptr != action) {
        action->trigger();
      } else if (QToolButton* button = details->findChild<QToolButton*>(opener); nullptr != button) {
        button->click();
      } else {
        emit details->findChild<QTextBrowser*>("partComment")->anchorClicked(QUrl(opener));
      }
    }
    settle(500);
    verdict(name, wasOpen && details.isNull() && nullptr == QApplication::activeModalWidget(),
            QString("open %1, gone %2").arg(wasOpen).arg(details.isNull()));
  }
  trk->setReadOnlyMode(wasReadOnly);

  {
    CColorLegend legend(main);
    legend.setWindowFlags(Qt::Tool);
    legend.resize(100, 300);
    legend.setMinimum(0);
    legend.setMaximum(0.5);
    verdict("a color legend draws a range smaller than its labels", !legend.grab().isNull(), "0 to 0.5");
  }

  {
    const QString name = "the details close with a range half-selected in a graph, and the track's range mode ends";
    resetMap();
    trk->edit();
    settle(500);
    CPlotWidget* plot = nullptr;
    const QList<CPlotWidget*>& plots = main->findChildren<CPlotWidget*>("plotGraph1");
    for (CPlotWidget* candidate : plots) {
      if (candidate->isVisible() && NOFLOAT != candidate->xAt(center(candidate).x())) {
        plot = candidate;
        break;
      }
    }
    CPlotController* controller = (nullptr == plot) ? nullptr : plot->findChild<CPlotController*>();
    if (nullptr == controller) {
      verdict(name, false, "the details tab shows no profile");
    } else {
      CShotSynth::move(plot, center(plot));
      click(plot, center(plot));
      settle(100);
      const bool started = controller->isSelectingRange();
      closeDetails(canvas);
      const bool normal = CGisItemTrk::eModeNormal == trk->getMode();
      verdict(name, started && normal,
              QString("range started %1, track back in normal mode %2").arg(started).arg(normal));
    }
  }

  {
    const QString name = "the map profile window closes by Esc with a range half-selected, and the range mode ends";
    resetMap();
    QAction* actionWindow = main->findChild<QAction*>("actionProfileIsWindow");
    QAction* actionShow = main->findChild<QAction*>("actionShowTrackProfile");
    if (nullptr == actionWindow || nullptr == actionShow) {
      verdict(name, false, "no action to show the profile as a window");
    } else {
      const bool wasWindow = actionWindow->isChecked();
      const bool wasShown = actionShow->isChecked();
      actionShow->setChecked(true);
      actionWindow->setChecked(true);
      trk->gainUserFocus(true);
      canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
      // the canvas looks for the focused track once a second
      settle(1200);

      CPlotWidget* plot = canvas->findChild<CPlotWidget*>("plotTrackProfile");
      CPlotController* controller = (nullptr == plot) ? nullptr : plot->findChild<CPlotController*>();
      if (nullptr == controller || !plot->isWindow()) {
        verdict(name, false, "the focused track shows no profile window");
      } else {
        CShotSynth::move(plot, center(plot));
        click(plot, center(plot));
        settle(100);
        const bool started = controller->isSelectingRange();
        QTest::keyClick(plot, Qt::Key_Escape);
        settle(200);
        const bool closed = nullptr == canvas->findChild<CPlotWidget*>("plotTrackProfile");
        const bool normal = CGisItemTrk::eModeNormal == trk->getMode();
        verdict(name, started && closed && normal,
                QString("range started %1, window gone %2, track back in normal mode %3")
                    .arg(started)
                    .arg(closed)
                    .arg(normal));
      }

      trk->gainUserFocus(false);
      actionWindow->setChecked(wasWindow);
      actionShow->setChecked(wasShown);
      canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
      settle(200);
    }
  }
}

/** Rendering every part around the map at once. */
void checkRenderAll(CHarness& h) {
  CMainWindow* main = h.main;
  CCanvas* canvas = h.canvas;
  const auto resetMap = [&h]() { h.resetMap(); };

  {
    const QString name = "the parts around the map render together as render() renders each";
    resetMap();
    QList<QWidget*> parts;
    for (QWidget* w = canvas; nullptr != w && w != main; w = w->parentWidget()) {
      parts << w;
    }
    parts << main;
    QElapsedTimer timer;
    timer.start();
    QList<QImage> each;
    for (QWidget* part : std::as_const(parts)) {
      each << CShotWriter::render(part, part->isWindow() ? part->size() : QSize());
    }
    const qint64 eachMs = timer.restart();
    const QHash<const QWidget*, QImage>& all = CShotWriter::renderAll(parts);
    const qint64 allMs = timer.elapsed();
    qint32 equal = 0;
    for (qsizetype i = 0; i < parts.size(); i++) {
      equal += (!each.at(i).isNull() && each.at(i) == all.value(parts.at(i))) ? 1 : 0;
    }
    // The times are for reading only: a loaded machine reverses them.
    verdict(name, equal == parts.size(),
            QString("%1 of %2 parts equal, %3 ms one by one, %4 ms together")
                .arg(equal)
                .arg(parts.size())
                .arg(eachMs)
                .arg(allMs));
  }
}

/** Steps that cannot replay fail, and say why. */
void checkReplayRefuses(CHarness& h) {
  panel_t& p = h.p;
  const auto refuses = [&h](const QString& name, const QJsonObject& step, const QString& why) {
    const CShotWarnings warnings;
    const qint32 failed = CShotReplay::perform(h.main, {step});
    verdict(name, 1 == failed && warnings.contains(why),
            QString("%1 failure(s): %2").arg(failed).arg(warnings.first()));
  };
  const QString& button = CShotAddress::addressOf(h.main, p.button).value_or(QString());

  refuses("a step on a control that is not there fails", CShotStep::click("probeNoSuchButton"), "is not there");
  p.button->hide();
  refuses("a click on a hidden button fails", CShotStep::click(button), "hidden");
  p.button->show();
  refuses("a step a control cannot do fails", QJsonObject{{"do", "frobnicate"}, {"widget", button}}, "did not replay");
  settle(100);
}

/** A shot file taken as a build takes it. */
void checkShootScenario(CHarness& h) {
  panel_t& p = h.p;
  const QString name = "the shots of a scenario are taken in one replay of it, a context menu shot inside it";
  QTemporaryDir dir;
  const CShotWriter writer(dir.path());
  CShotContext ctx(writer);
  ctx.setFixture(h.ctx.project(), h.ctx.trk(), h.ctx.wpt(), h.ctx.rte(), h.ctx.area());

  const QString& button = CShotAddress::addressOf(h.main, p.button).value_or(QString());
  const QString& menuLabel = CShotAddress::addressOf(h.main, p.menuLabel).value_or(QString());
  const QJsonArray size{h.main->width(), h.main->height()};
  const QJsonObject open = CShotStep::menuAt(menuLabel, QJsonArray{0.5, 0.5});
  const QJsonObject content{
      {"scenarios", QJsonObject{{"press", QJsonArray{CShotStep::click(button)}}}},
      {"shots",
       QJsonArray{QJsonObject{{"id", "selftest/button"}, {"scenario", "press"}, {"size", size}, {"widget", button}},
                  QJsonObject{{"id", "selftest/menu"},
                              {"scenario", "press"},
                              {"size", size},
                              {"widget", QString()},
                              {"open", open},
                              {"active", "probeContextEntry"}}}}};
  const QString& path = dir.filePath("selftest.json");
  QFile out(path);
  if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(content).toJson()) < 0) {
    verdict(name, false, "the shot file cannot be written");
    return;
  }
  out.close();

  zeroCounts(p);
  const qint32 failed = CShotPage::run(path, ctx, "*", "press");
  settle(100);
  const bool images =
      QFileInfo::exists(dir.filePath("selftest/button.png")) && QFileInfo::exists(dir.filePath("selftest/menu.png"));
  const bool closed = nullptr == QApplication::activePopupWidget();
  verdict(name, 0 == failed && 1 == p.counts.value("button") && images && closed,
          QString("%1 failure(s), %2, images %3, menu %4")
              .arg(failed)
              .arg(countsOf(p, {"button"}))
              .arg(images ? "written" : "missing")
              .arg(closed ? "closed" : "open"));
}

/** @return the mark @p object describes, an empty one when it cannot be read */
CShotMarks::mark_t markOf(const QJsonObject& object) {
  QList<CShotMarks::mark_t> marks;
  CShotMarks::parse(QJsonArray{object}, marks);
  return marks.value(0);
}

/** Each kind of mark lands on its target, drawn there and nowhere else; marks that cannot be drawn say why. */
void checkMarks(CHarness& h) {
  CMainWindow* main = h.main;
  panel_t& p = h.p;

  // A docker on the left in front of its tab group, and the map beside it.
  QDockWidget* left = nullptr;
  const QList<QDockWidget*>& docks = main->findChildren<QDockWidget*>();
  for (QDockWidget* dock : docks) {
    const QRect r(dock->mapTo(main, QPoint(0, 0)), dock->size());
    if (nullptr == left && !dock->isFloating() && dock->isVisible() && main->rect().contains(r) &&
        Qt::LeftDockWidgetArea == main->dockWidgetArea(dock) && !dock->objectName().isEmpty()) {
      left = dock;
    }
  }
  const QString& central = CShotAddress::addressOf(main, main->centralWidget()).value_or(QString());
  const QString& toolbar = "toolBar";
  QString entry;
  if (const QToolBar* bar = main->findChild<QToolBar*>(toolbar); nullptr != bar) {
    for (QAction* action : bar->actions()) {
      if (entry.isEmpty() && action->isVisible() && !action->objectName().isEmpty() &&
          nullptr != bar->widgetForAction(action)) {
        entry = action->objectName();
      }
    }
  }
  const QString& leftName = (nullptr == left) ? QString() : left->objectName();
  // A tab group: another docker tabified behind the one on the left, the layout restored afterwards.
  const QByteArray layout = main->saveState();
  const auto restore = qScopeGuard([main, layout]() {
    main->restoreState(layout);
    settle();
  });
  QDockWidget* behind = nullptr;
  for (QDockWidget* dock : docks) {
    if (nullptr == behind && dock != left && !dock->isFloating() && dock->isVisible() &&
        Qt::LeftDockWidgetArea == main->dockWidgetArea(dock)) {
      behind = dock;
    }
  }
  if (nullptr != left && nullptr != behind) {
    main->tabifyDockWidget(behind, left);
    settle(120);
  }
  const QString& tabbed = (nullptr == left || main->tabifiedDockWidgets(left).isEmpty()) ? QString() : leftName;
  const QString& wksName = CShotAddress::addressOf(main, h.wks).value_or(QString());
  const QString& projectRow = CShotAddress::rowPathOf(h.wks->model()->index(0, 0));
  fillTabs(p);
  p.tabs->widget(1)->setObjectName("probeTabTwo");
  // A place on the map: the centre of the canvas, in degrees.
  const QString& mapName = CShotAddress::addressOf(main, h.canvas).value_or(QString());
  QPointF mapCentre(h.canvas->width() / 2, h.canvas->height() / 2);
  h.canvas->convertPx2Rad(mapCentre);
  mapCentre /= DEG_TO_RAD;

  struct probe_t {
    QString name;
    QJsonObject mark;
    QWidget* shot;
  };
  const QList<probe_t> probes = {
      {"a frame around a docker", {{"widget", leftName}}, main},
      {"a frame on a docker's title bar", {{"widget", leftName}, {"part", "title"}}, main},
      {"a disc on the main window's separator beside the map",
       {{"part", "splitter"}, {"between", QJsonArray{leftName, central}}},
       main},
      {"a resize cursor on it",
       {{"part", "splitter"}, {"between", QJsonArray{leftName, central}}, {"shape", "cursor"}, {"cursor", "resize"}},
       main},
      {"a frame on a toolbar action", {{"widget", toolbar}, {"part", "action"}, {"action", entry}}, main},
      {"a hand on it",
       {{"widget", toolbar}, {"part", "action"}, {"action", entry}, {"shape", "cursor"}, {"cursor", "hand"}},
       main},
      {"an arrow at it",
       {{"widget", toolbar}, {"part", "action"}, {"action", entry}, {"shape", "arrow"}, {"tail", QJsonArray{90, 70}}},
       main},
      {"a number on it",
       {{"widget", toolbar},
        {"part", "action"},
        {"action", entry},
        {"shape", "number"},
        {"number", 12},
        {"at", QJsonArray{0.9, 0.9}}},
       main},
      {"a disc on a slider's knob", {{"root", "window"}, {"widget", "probeSlider"}, {"part", "handle"}}, p.window},
      {"a frame on a docker's tab", {{"widget", tabbed}, {"part", "tab"}}, main},
      {"a disc on the arrow of a workspace row, as tall as its status line makes it",
       {{"widget", wksName}, {"part", "branch"}, {"row", projectRow}},
       main},
      {"a frame on a tab widget page's tab",
       {{"root", "window"}, {"widget", "probeTabEdit"}, {"part", "tab"}},
       p.window},
      {"a frame on the tab of a page not shown",
       {{"root", "window"}, {"widget", "probeTabTwo"}, {"part", "tab"}},
       p.window},
      {"a frame on a button in a workspace row",
       {{"widget", wksName}, {"part", "button"}, {"row", projectRow}, {"button", "visible"}},
       main},
      {"a pointer on a place on the map",
       {{"widget", mapName},
        {"part", "point"},
        {"lat", mapCentre.y()},
        {"lon", mapCentre.x()},
        {"shape", "cursor"},
        {"cursor", "pointer"}},
       main},
      {"a disc on a place on the map",
       {{"widget", mapName}, {"part", "point"}, {"lat", mapCentre.y()}, {"lon", mapCentre.x()}},
       main},
      {"a disc on a QSplitter's handle",
       {{"root", "window"},
        {"part", "splitter"},
        {"between", QJsonArray{"probeSplitter/QLabel#0", "probeSplitter/QLabel#1"}}},
       p.window},
  };

  QHash<QWidget*, QImage> plain;
  for (const probe_t& probe : probes) {
    if (!plain.contains(probe.shot)) {
      plain[probe.shot] = CShotWriter::render(probe.shot, probe.shot->isWindow() ? probe.shot->size() : QSize());
    }
    const QString name = "marks: " + probe.name + " lands on it";
    CShotMarks::placed_t placed;
    QString problem = CShotMarks::place(markOf(probe.mark), probe.shot, placed);
    QImage image = plain.value(probe.shot);
    QList<QRect> drawn;
    if (problem.isEmpty()) {
      problem = CShotMarks::paint(image, {placed}, probe.shot, QRect(), &drawn);
    }
    if (!problem.isEmpty()) {
      verdict(name, false, problem);
      continue;
    }
    // Drawn inside its bounds, which hold its target's centre, and nowhere else.
    const QImage& before = plain.value(probe.shot);
    const QRect bounds = drawn.value(0);
    qint32 inside = 0;
    qint32 outside = 0;
    for (qint32 y = 0; y < image.height(); y++) {
      for (qint32 x = 0; x < image.width(); x++) {
        if (image.pixel(x, y) != before.pixel(x, y)) {
          (bounds.contains(x, y) ? inside : outside)++;
        }
      }
    }
    // An arrow ends at its target's edge; every other shape covers its centre.
    const QRect target = placed.area.translated(-probe.shot->mapToGlobal(QPoint(0, 0)));
    const auto text = [](const QRect& r) {
      return QString("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    };
    verdict(name, inside > 0 && 0 == outside && bounds.intersects(target),
            QString("%1 pixels inside %2, %3 outside, target %4")
                .arg(inside)
                .arg(text(bounds))
                .arg(outside)
                .arg(text(target)));
  }

  for (const auto& [what, mark] :
       QList<QPair<QString, QJsonObject>>{{"a tab", {{"widget", leftName}, {"part", "tab"}, {"shape", "disc"}}},
                                          {"a docker", {{"widget", leftName}, {"shape", "disc"}}}}) {
    CShotMarks::placed_t placed;
    QString problem = CShotMarks::place(markOf(mark), main, placed);
    QImage image(main->size(), QImage::Format_ARGB32_Premultiplied);
    if (problem.isEmpty()) {
      problem = CShotMarks::paint(image, {placed}, main, QRect());
    }
    verdict(QString("marks: a disc on %1, too big for it, is refused").arg(what),
            problem.contains("too big for a disc"), problem);
  }

  // What a mark that cannot be placed says: its target is not on screen now, not there, or no fit for it.
  {
    // By name: the sort order is whatever an earlier case left.
    QTreeWidgetItem* root = p.tree->findItems("root", Qt::MatchExactly).value(0);
    const bool expanded = root->isExpanded();
    root->setExpanded(false);
    settle();
    const QModelIndex& parent = p.tree->model()->index(p.tree->indexOfTopLevelItem(root), 0);
    const QString& child = CShotAddress::rowPathOf(p.tree->model()->index(0, 0, parent));
    using found_e = CShotMarks::found_e;
    const QList<std::tuple<QString, QJsonObject, found_e>> kinds = {
        {"the arrow of a row under a closed parent is not on screen",
         {{"root", "window"}, {"widget", "probeTree"}, {"part", "branch"}, {"row", child}},
         found_e::eClosed},
        {"a widget that is not there is not found",
         {{"root", "window"}, {"widget", "probeNoSuchWidget"}},
         found_e::eMissing},
        {"a tab on a button does not fit",
         {{"root", "window"}, {"widget", "probeButton"}, {"part", "tab"}},
         found_e::eWrong},
    };
    for (const auto& [what, mark, wanted] : kinds) {
      CShotMarks::placed_t placed;
      const QString& problem = CShotMarks::place(markOf(mark), p.window, placed);
      verdict("marks: " + what, !problem.isEmpty() && wanted == placed.found,
              QString("kind %1: %2").arg(qint32(placed.found)).arg(problem));
    }
    root->setExpanded(expanded);
    settle();
    {
      // Half a turn of the earth away from the centre is never on the map.
      const QJsonObject far{{"widget", mapName}, {"part", "point"}, {"lat", 0.0}, {"lon", mapCentre.x() - 180.0}};
      CShotMarks::placed_t placed;
      const QString& problem = CShotMarks::place(markOf(far), main, placed);
      verdict("marks: a place not on the map now is not on screen",
              !problem.isEmpty() && found_e::eClosed == placed.found,
              QString("kind %1: %2").arg(qint32(placed.found)).arg(problem));
    }
    QList<CShotMarks::mark_t> parsed;
    const QString& problem = CShotMarks::parse(QJsonArray{leftName}, parsed);
    verdict("marks: a mark given as a plain string is refused", !problem.isEmpty() && parsed.isEmpty(), problem);
  }

  // Pointing: the most specific candidate under the pointer is the docker's tab, the row's button.
  {
    const QDockWidget* front = left;
    const QTabBar* bar = nullptr;
    const qint32 tab = CShotMarks::dockTab(front, bar);
    const QModelIndex& projectIndex = h.wks->model()->index(0, 0);
    QString problem;
    const QRect& button = CShotHandlers::rowButtonRect(h.wks, projectIndex, "visible", problem);
    struct pointing_t {
      QString name;
      QString marker;
      std::function<QPoint()> global;
      QJsonObject wanted; /**< empty: refused */
      QString hint;       /**< what the tooltip at the pointer says, empty for none */
      QJsonObject shot;   /**< the selected image's shot */
      QWidget* window;    /**< the window the target lies in */
    };
    const auto atTab = [bar, tab]() {
      return (nullptr == bar) ? QPoint() : bar->mapToGlobal(bar->tabRect(tab).center());
    };
    const auto atButton = [&h, button]() {
      return button.isValid() ? h.wks->viewport()->mapToGlobal(button.center()) : QPoint();
    };
    const QJsonObject buttonMark{{"widget", wksName}, {"part", "button"}, {"row", projectRow}, {"button", "visible"}};
    const QJsonObject knobMark{{"root", "window"}, {"widget", "probeSlider"}, {"part", "handle"}};
    const auto atKnob = [&p, knobMark]() {
      CShotMarks::placed_t placed;
      return CShotMarks::place(markOf(knobMark), p.window, placed).isEmpty() ? placed.area.center() : QPoint();
    };
    // A tool button with Designer's placeholder text is named by its tooltip's first sentence.
    const QString toolText = p.tool->text();
    const QString toolTip = p.tool->toolTip();
    p.tool->setText("...");
    p.tool->setToolTip("Set an activity. Then more.");
    const auto restoreTool = qScopeGuard([&p, toolText, toolTip]() {
      p.tool->setText(toolText);
      p.tool->setToolTip(toolTip);
    });
    const auto atTool = [&p]() { return p.tool->mapToGlobal(p.tool->rect().center()); };
    // A place on the map off its centre, where nothing else lies.
    const auto atPlace = [&h]() {
      return h.canvas->mapToGlobal(QPoint(h.canvas->width() / 2 + 40, h.canvas->height() / 2 + 30));
    };
    // A window a scenario opens: its shot names it by its class.
    const QJsonObject dialogShot{{"widget", QString()},
                                 {"window", QString::fromLatin1(p.window->metaObject()->className())}};
    const QList<pointing_t> pointings = {
        {"pointing at a docker's tab offers it first",
         "frame",
         atTab,
         {{"widget", leftName}, {"part", "tab"}},
         {},
         {},
         main},
        {"a yellow frame keeps its color",
         "frame-yellow",
         atTab,
         {{"widget", leftName}, {"part", "tab"}, {"shape", "frame"}, {"color", "yellow"}},
         {},
         {},
         main},
        {"pointing at a button in a workspace row offers it first", "frame", atButton, buttonMark, {}, {}, main},
        {"pointing at the map offers the place under the pointer first",
         "pointer",
         atPlace,
         {{"widget", mapName}, {"part", "point"}, {"shape", "cursor"}, {"cursor", "pointer"}},
         {},
         {},
         main},
        {"pointing at a slider's knob in a window of its own marks it, in that window's image",
         "disc",
         atKnob,
         knobMark,
         {},
         dialogShot,
         p.window},
        {"pointing at a tool button with placeholder text names it by its tooltip",
         "frame",
         atTool,
         {{"root", "window"}, {"widget", "probeTool"}, {"name", "Set an activity"}},
         {},
         dialogShot,
         p.window},
        {"a disc pointed at a docker's tab is refused, a frame suggested at the pointer",
         "disc",
         atTab,
         {},
         "mark this with a frame",
         {},
         main},
        {"a mark placed outside the selected image is placed, and the pointer says so",
         "frame",
         atButton,
         buttonMark,
         "not in this image",
         {{"widget", toolbar}},
         main},
    };
    // The offscreen screen is smaller than the main window: the target is moved onto it, as on a desktop.
    const QPoint mainHome = main->pos();
    const QPoint windowHome = p.window->pos();
    const QPoint middle = QGuiApplication::primaryScreen()->geometry().center();
    for (const pointing_t& pointing : pointings) {
      const QString name = "marks: " + pointing.name;
      if (pointing.global().isNull()) {
        verdict(name, false, "there is nothing to point at");
        continue;
      }
      pointing.window->move(pointing.window->pos() + middle - pointing.global());
      pointing.window->raise();
      settle();
      QStringList sent;
      QStringList reported;
      CShotMarker marker([&sent](const QString& line) { sent << line; },
                         [&reported](const QString& line) { reported << line; }, nullptr);
      marker.setMarker(pointing.marker);
      marker.setShot(pointing.shot);
      QToolTip::hideText();
      QCursor::setPos(pointing.global());
      settle();
      marker.markAtPointer("selftest/pointing");
      marker.confirm();
      QJsonObject placed;
      for (const QString& line : sent) {
        if (line.startsWith("mark-placed ")) {
          placed = QJsonDocument::fromJson(line.section('\t', 1).toUtf8()).object();
        }
      }
      // A hint at the pointer, wrapped into short lines.
      const QString tip = QToolTip::isVisible() ? QToolTip::text() : QString();
      QToolTip::hideText();
      qsizetype longest = 0;
      for (const QString& line : tip.split('\n')) {
        longest = qMax(longest, line.size());
      }
      bool same = pointing.wanted.isEmpty() ? placed.isEmpty() : !placed.isEmpty();
      for (auto it = pointing.wanted.begin(); it != pointing.wanted.end(); ++it) {
        same = same && placed[it.key()] == it.value();
      }
      same =
          same && (pointing.hint.isEmpty() ? tip.isEmpty()
                                           : QString(tip).replace('\n', ' ').contains(pointing.hint) && longest <= 40);
      main->move(mainHome);
      p.window->move(windowHome);
      settle();
      verdict(name, same,
              QString("%1 | %2 | at the pointer: %3")
                  .arg(QString::fromUtf8(QJsonDocument(placed).toJson(QJsonDocument::Compact)), reported.value(0),
                       tip.isEmpty() ? QString("nothing") : QString(tip).replace('\n', " / ")));
    }

    // A frame dragged over @p area of @p window, pointed at @p at first: the mark placed, empty for none.
    const auto dragged = [](QWidget* window, QWidget* at, const QRect& area, const QJsonObject& shot) {
      const QPoint windowHome = window->pos();
      const QPoint shift = QGuiApplication::primaryScreen()->geometry().center() - area.center();
      window->move(window->pos() + shift);
      window->raise();
      settle();
      const QRect moved = area.translated(shift);
      QStringList sent;
      CShotMarker marker([&sent](const QString& line) { sent << line; }, [](const QString&) {}, nullptr);
      marker.setMarker("frame-blue");
      marker.setShot(shot);
      QCursor::setPos(at->mapToGlobal(at->rect().center()));
      settle();
      marker.markAtPointer("selftest/drag");
      const auto mouse = [window](QEvent::Type type, const QPoint& global, Qt::MouseButtons buttons) {
        QMouseEvent event(type, QPointF(window->mapFromGlobal(global)), QPointF(global),
                          QEvent::MouseMove == type ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
        QApplication::sendEvent(window, &event);
      };
      mouse(QEvent::MouseButtonPress, moved.topLeft(), Qt::LeftButton);
      mouse(QEvent::MouseMove, moved.center(), Qt::LeftButton);
      mouse(QEvent::MouseMove, moved.bottomRight(), Qt::LeftButton);
      mouse(QEvent::MouseButtonRelease, moved.bottomRight(), Qt::NoButton);
      marker.cancel();
      QJsonObject placed;
      for (const QString& line : std::as_const(sent)) {
        if (line.startsWith("mark-placed ")) {
          placed = QJsonDocument::fromJson(line.section('\t', 1).toUtf8()).object();
        }
      }
      window->move(windowHome);
      settle();
      return placed;
    };
    const auto compact = [](const QJsonObject& o) {
      return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    };

    // Two widgets side by side: one mark around both.
    {
      const QRect area = QRect(p.button->mapToGlobal(QPoint(0, 0)), p.button->size())
                             .united(QRect(p.check->mapToGlobal(QPoint(0, 0)), p.check->size()))
                             .adjusted(-2, -2, 2, 2);
      const QJsonObject& placed = dragged(p.window, p.button, area, dialogShot);
      verdict("marks: a frame dragged around two widgets frames both in one mark",
              "probeButton" == placed["widget"].toString() && QJsonArray{"probeCheck"} == placed["group"].toArray() &&
                  "blue" == placed["color"].toString(),
              compact(placed));
    }

    // A number takes a second click for its place, in the same window; its value is the lowest free one.
    {
      const QPoint windowHome = p.window->pos();
      p.window->move(p.window->pos() + QGuiApplication::primaryScreen()->geometry().center() - atTool());
      p.window->raise();
      settle();
      QStringList sent;
      QStringList reported;
      CShotMarker marker([&sent](const QString& line) { sent << line; },
                         [&reported](const QString& line) { reported << line; }, nullptr);
      marker.setShot(dialogShot);
      marker.setMarks({QJsonObject{{"root", "window"},
                                   {"widget", "probeButton"},
                                   {"shape", "number"},
                                   {"number", 1},
                                   {"at", QJsonArray{0.5, 0.5}}}});
      marker.setMarker("number");
      QCursor::setPos(atTool());
      settle();
      marker.markAtPointer("selftest/number");
      marker.confirm();
      const auto click = [&p](const QPoint& global) {
        QMouseEvent event(QEvent::MouseButtonRelease, QPointF(p.window->mapFromGlobal(global)), QPointF(global),
                          Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(p.window, &event);
      };
      const auto placed = [&sent]() {
        const QStringList& lines = sent.filter("mark-placed ");
        return QJsonDocument::fromJson(lines.value(0).section('\t', 1).toUtf8()).object();
      };
      click(p.window->mapToGlobal(QPoint(-40, -40)));
      const bool refused = placed().isEmpty() && reported.value(reported.size() - 1).contains("same window");
      const QRect tool(p.tool->mapToGlobal(QPoint(0, 0)), p.tool->size());
      click(tool.topLeft() + QPoint(tool.width() / 2, 0));
      marker.cancel();
      QToolTip::hideText();
      const QJsonObject& mark = placed();
      const QJsonArray& at = mark["at"].toArray();
      p.window->move(windowHome);
      settle();
      verdict("marks: a number outside the window is refused", refused, reported.join(" / "));
      verdict("marks: a number goes where the second click is, with the lowest free value",
              "probeTool" == mark["widget"].toString() && 2 == mark["number"].toInt() &&
                  qAbs(at.at(0).toDouble(-1) - 0.5) < 0.05 && 0.0 == at.at(1).toDouble(-1),
              compact(mark));
    }

    // Other marks while a number waits for its place: it is dropped, its value may be taken now.
    {
      const QPoint windowHome = p.window->pos();
      p.window->move(p.window->pos() + QGuiApplication::primaryScreen()->geometry().center() - atTool());
      p.window->raise();
      settle();
      QStringList sent;
      QStringList reported;
      CShotMarker marker([&sent](const QString& line) { sent << line; },
                         [&reported](const QString& line) { reported << line; }, nullptr);
      marker.setShot(dialogShot);
      marker.setMarker("number");
      QCursor::setPos(atTool());
      settle();
      marker.markAtPointer("selftest/number");
      marker.confirm();
      marker.setMarks({});
      const bool kept = !sent.contains("marking 0");
      marker.setMarks({QJsonObject{{"root", "window"}, {"widget", "probeButton"}}});
      const bool dropped = sent.contains("marking 0") && sent.filter("mark-placed ").isEmpty();
      marker.cancel();
      p.window->move(windowHome);
      settle();
      verdict("marks: a number being placed is dropped when the marks change, and only then", kept && dropped,
              reported.join(" / "));
    }

    // A widget scrolled out of view lies under the rectangle too, but is not framed.
    {
      QScrollArea scroll;
      scroll.setObjectName("probeScroll");
      QWidget* content = new QWidget;
      content->resize(200, 400);
      QPushButton* shown = new QPushButton("shown", content);
      shown->setObjectName("probeShown");
      shown->setGeometry(10, 10, 80, 24);
      QPushButton* scrolled = new QPushButton("scrolled", content);
      scrolled->setObjectName("probeScrolled");
      scrolled->setGeometry(10, 300, 80, 24);
      scroll.setWidget(content);
      scroll.resize(220, 120);
      scroll.show();
      settle();
      // Across the left part of the view and far below it, so neither the view nor the content lies inside.
      const QRect area(scroll.mapToGlobal(QPoint(-2, -2)), QSize(110, 420));
      const QJsonObject& placed =
          dragged(&scroll, shown, area,
                  {{"widget", QString()}, {"window", QString::fromLatin1(scroll.metaObject()->className())}});
      verdict("marks: a frame dragged over a scrolled view leaves out what is scrolled away",
              "probeShown" == placed["widget"].toString().section('/', -1) && !placed.contains("group"),
              compact(placed));
    }
  }

  // A name more than one widget carries.
  QString repeated;
  QHash<QString, qint32> names;
  for (const QWidget* w : main->findChildren<QWidget*>()) {
    if (!w->objectName().isEmpty() && !w->objectName().startsWith("qt_") && ++names[w->objectName()] == 2 &&
        repeated.isEmpty()) {
      repeated = w->objectName();
    }
  }
  struct refusal_t {
    QString name;
    QJsonObject mark;
    QString why;
  };
  const QList<refusal_t> refusals = {
      {"a name more than one widget carries", {{"widget", repeated}}, "widgets"},
      {"a separator between widgets that are no neighbours",
       {{"part", "splitter"}, {"between", QJsonArray{leftName, toolbar}}},
       "no neighbours"},
      {"an entry the toolbar does not have",
       {{"widget", toolbar}, {"part", "action"}, {"action", "noSuchAction"}},
       "no entry"},
      {"a menu entry while no menu is open", {{"root", "menu"}, {"part", "action"}, {"action", entry}}, "no menu"},
      {"a tab on what has no tab", {{"widget", toolbar}, {"part", "tab"}}, "no docker or tab page"},
      {"a row button the rows do not have",
       {{"widget", wksName}, {"part", "button"}, {"row", projectRow}, {"button", "noSuchButton"}},
       "no button"},
      {"a row button on a row the list does not have",
       {{"widget", wksName}, {"part", "button"}, {"row", "999:0"}, {"button", "visible"}},
       "no row"},
  };
  for (const refusal_t& refusal : refusals) {
    CShotMarks::placed_t placed;
    const QString& problem = CShotMarks::place(markOf(refusal.mark), main, placed);
    verdict("marks: " + refusal.name + " is refused", problem.contains(refusal.why), problem);
  }
  {
    QList<CShotMarks::mark_t> marks;
    const QString& problem = CShotMarks::parse(
        QJsonArray{QJsonObject{{"widget", leftName}, {"shape", "cursor"}, {"cursor", "resize"}}}, marks);
    verdict("marks: a resize cursor on something that is no splitter is refused", problem.contains("no splitter"),
            problem);
  }
  const QList<std::tuple<QString, QJsonObject, QString>> refusedMarks = {
      {"an unknown color", {{"widget", leftName}, {"color", "green"}}, "unknown color"},
      {"a color on a disc", {{"widget", leftName}, {"shape", "disc"}, {"color", "yellow"}}, "only a frame"},
      {"a group on a disc", {{"widget", leftName}, {"shape", "disc"}, {"group", QJsonArray{tabbed}}}, "a group"},
      {"a number mark without its number",
       {{"widget", leftName}, {"shape", "number"}, {"at", QJsonArray{0.5, 0.5}}},
       "no number"},
      {"a number mark without its place", {{"widget", leftName}, {"shape", "number"}, {"number", 1}}, "where"},
      {"a number on a frame", {{"widget", leftName}, {"shape", "frame"}, {"number", 1}}, "only the shape number"}};
  for (const auto& [what, mark, why] : refusedMarks) {
    QList<CShotMarks::mark_t> marks;
    const QString& problem = CShotMarks::parse(QJsonArray{mark}, marks);
    verdict(QString("marks: %1 is refused").arg(what), problem.contains(why), problem);
  }

  // A number: the lowest free one, centred where its mark says, not covered by a frame placed later.
  {
    const auto numbered = [](qint32 number) { return QJsonObject{{"number", number}}; };
    const qint32 gap = CShotMarks::lowestFreeNumber({numbered(4), numbered(1), QJsonObject(), numbered(2)});
    const qint32 first = CShotMarks::lowestFreeNumber({});
    verdict("marks: the lowest free number is offered", 3 == gap && 1 == first,
            QString("%1 beside 1, 2 and 4; %2 beside none").arg(gap).arg(first));

    const QJsonObject target{{"root", "window"}, {"widget", "probeEdit"}};
    QJsonObject number = target;
    number["shape"] = "number";
    number["number"] = 7;
    number["at"] = QJsonArray{0.5, 0.0};
    CShotMarks::placed_t placedNumber;
    CShotMarks::placed_t placedFrame;
    QString problem = CShotMarks::place(markOf(number), p.window, placedNumber);
    problem += CShotMarks::place(markOf(target), p.window, placedFrame);
    QImage image = CShotWriter::render(p.window, p.window->size());
    QList<QRect> drawn;
    if (problem.isEmpty()) {
      problem = CShotMarks::paint(image, {placedNumber, placedFrame}, p.window, QRect(), &drawn);
    }
    const QRect area = placedNumber.area.translated(-p.window->mapToGlobal(QPoint(0, 0)));
    const QPoint wanted(area.x() + area.width() / 2, area.y());
    const QPoint off = drawn.value(0).center() - wanted;
    // On the disc beside the digit, where the frame's edge runs.
    const QColor disc = problem.isEmpty() ? image.pixelColor(wanted - QPoint(8, 6)) : QColor();
    verdict("marks: a number is centred on its place and lies over a frame placed later",
            problem.isEmpty() && off.manhattanLength() <= 2 && QColor(215, 0, 0) == disc,
            problem.isEmpty() ? QString("%1,%2 off, disc %3").arg(off.x()).arg(off.y()).arg(disc.name()) : problem);
  }

  // At the image's edge a number moves inside, with its digit drawn.
  {
    CShotMarks::placed_t placed;
    QString problem = CShotMarks::place(markOf({{"root", "window"},
                                                {"widget", "probeEdit"},
                                                {"shape", "number"},
                                                {"number", 10},
                                                {"at", QJsonArray{-5.0, 0.5}}}),
                                        p.window, placed);
    QImage image(p.window->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QList<QRect> drawn;
    if (problem.isEmpty()) {
      problem = CShotMarks::paint(image, {placed}, p.window, QRect(), &drawn);
    }
    const QRect bounds = drawn.value(0);
    // Only the digits are pure white on black; the outline is see-through.
    qint32 white = 0;
    for (qint32 y = bounds.top(); problem.isEmpty() && y <= bounds.bottom(); y++) {
      for (qint32 x = bounds.left(); x <= bounds.right(); x++) {
        white += (QColor(Qt::white) == image.pixelColor(x, y));
      }
    }
    verdict("marks: a number past the image's edge moves inside, its digits drawn",
            problem.isEmpty() && 0 == bounds.left() && white > 0,
            problem.isEmpty() ? QString("left at %1, %2 white pixels").arg(bounds.left()).arg(white) : problem);
  }

  // A group's frame goes around all its widgets.
  {
    CShotMarks::placed_t placed;
    const QString& problem = CShotMarks::place(
        markOf({{"root", "window"}, {"widget", "probeButton"}, {"group", QJsonArray{"probeCheck"}}}), p.window, placed);
    const QRect both = QRect(p.button->mapToGlobal(QPoint(0, 0)), p.button->size())
                           .united(QRect(p.check->mapToGlobal(QPoint(0, 0)), p.check->size()));
    verdict("marks: a frame with a group goes around all its widgets", problem.isEmpty() && placed.area == both,
            problem.isEmpty() ? QString("%1,%2 %3x%4, both %5,%6 %7x%8")
                                    .arg(placed.area.x())
                                    .arg(placed.area.y())
                                    .arg(placed.area.width())
                                    .arg(placed.area.height())
                                    .arg(both.x())
                                    .arg(both.y())
                                    .arg(both.width())
                                    .arg(both.height())
                              : problem);
  }

  // A frame in its color: each new pixel leans to it, none to red.
  for (const QString& color : {QString("yellow"), QString("blue")}) {
    CShotMarks::placed_t placed;
    QString problem = CShotMarks::place(markOf({{"widget", leftName}, {"color", color}}), main, placed);
    const QImage before = CShotWriter::render(main, main->size());
    QImage image = before;
    QList<QRect> drawn;
    if (problem.isEmpty()) {
      problem = CShotMarks::paint(image, {placed}, main, QRect(), &drawn);
    }
    qint32 colored = 0;
    qint32 red = 0;
    QString firstRed;
    for (qint32 y = 0; problem.isEmpty() && y < image.height(); y++) {
      for (qint32 x = 0; x < image.width(); x++) {
        const QColor c = image.pixelColor(x, y);
        if (c == before.pixelColor(x, y)) {
          continue;
        }
        colored += ("yellow" == color) ? (c.red() > 180 && c.green() > 160 && c.blue() < 120)
                                       : (c.blue() > 180 && c.red() < 160);
        if (c.red() > 180 && c.green() < 90 && c.blue() < 90) {
          if (0 == red++) {
            firstRed = QString(" (first at %1,%2: %3, before %4)")
                           .arg(x)
                           .arg(y)
                           .arg(c.name(QColor::HexArgb), before.pixelColor(x, y).name(QColor::HexArgb))
                           .append(drawn.value(0).contains(x, y) ? QString() : QString(", outside the frame"));
          }
        }
      }
    }
    verdict(
        QString("marks: a %1 frame is drawn %1").arg(color), problem.isEmpty() && colored > 0 && 0 == red,
        problem.isEmpty() ? QString("%1 %2 pixels, %3 red%4").arg(colored).arg(color).arg(red).arg(firstRed) : problem);
  }

  // Through a shot file, as a build takes it: drawn, or the shot fails.
  QTemporaryDir dir;
  const CShotWriter writer(dir.path());
  CShotContext ctx(writer);
  ctx.setFixture(h.ctx.project(), h.ctx.trk(), h.ctx.wpt(), h.ctx.rte(), h.ctx.area());
  const QJsonArray size{main->width(), main->height()};
  const QRect leftRect = (nullptr == left) ? QRect() : QRect(left->mapTo(main, QPoint(0, 0)), left->size());
  const QJsonObject content{
      {"scenarios", QJsonObject()},
      {"shots",
       QJsonArray{
           QJsonObject{{"id", "selftest/marked"},
                       {"size", size},
                       {"widget", QString()},
                       {"mark", QJsonArray{QJsonObject{{"widget", leftName}}}}},
           QJsonObject{{"id", "selftest/framed-part"},
                       {"size", size},
                       {"widget", leftName},
                       {"mark", QJsonArray{QJsonObject{{"widget", leftName}}}}},
           QJsonObject{{"id", "selftest/outside-part"},
                       {"size", size},
                       {"widget", leftName},
                       {"mark", QJsonArray{QJsonObject{{"widget", toolbar}, {"part", "action"}, {"action", entry}}}}},
           QJsonObject{{"id", "selftest/cut"},
                       {"size", size},
                       {"widget", QString()},
                       {"rect", QJsonArray{0, 0, 10, 10}},
                       {"mark", QJsonArray{QJsonObject{{"widget", leftName}}}}},
           QJsonObject{{"id", "selftest/drawn-past"},
                       {"size", size},
                       {"widget", QString()},
                       {"rect", QJsonArray{leftRect.x(), leftRect.y(), leftRect.width(), leftRect.height()}},
                       {"mark", QJsonArray{QJsonObject{
                                    {"widget", leftName}, {"shape", "arrow"}, {"tail", QJsonArray{400, 0}}}}}}}}};
  const QString& path = dir.filePath("selftest.json");
  QFile out(path);
  if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(content).toJson()) < 0) {
    verdict("marks: a shot file draws them", false, "the shot file cannot be written");
    return;
  }
  out.close();
  const CShotWarnings warnings;
  const qint32 failed = CShotPage::run(path, ctx, "*", "-");
  const bool marked = QFileInfo::exists(dir.filePath("selftest/marked.png"));
  const bool cut = QFileInfo::exists(dir.filePath("selftest/cut.png"));
  const QImage framed(dir.filePath("selftest/framed-part.png"));
  const QSize part = (nullptr == left) ? QSize() : left->size();
  verdict(
      "marks: a part whose frame reaches past it is cut from its window with room for it",
      !framed.isNull() && framed.width() > part.width() && framed.height() > part.height(),
      QString("image %1x%2, part %3x%4").arg(framed.width()).arg(framed.height()).arg(part.width()).arg(part.height()));
  verdict("marks: a mark on something outside the part fails its shot",
          !QFileInfo::exists(dir.filePath("selftest/outside-part.png")) &&
              warnings.contains("selftest/outside-part: it marks"),
          warnings.first());
  verdict("marks: a mark on something outside the rect a shot keeps fails it",
          !cut && warnings.contains("selftest/cut: it marks"), warnings.first());
  verdict("marks: a mark inside the rect whose drawing reaches past it fails its shot",
          !QFileInfo::exists(dir.filePath("selftest/drawn-past.png")) && warnings.contains("not completely inside"),
          warnings.first());
  verdict("marks: a shot file draws them, and only the failing shots fail", 3 == failed && marked,
          QString("%1 failure(s), marked %2").arg(failed).arg(marked ? "written" : "missing"));
}

/** What every case together must have covered. */
void checkCoverage() {
  const QStringList& missing = CShotHandlers::unreplayed();
  verdict("every handler replays in some case", missing.isEmpty(), missing.join(", "));
}

void checkMenuNames(CHarness& h) {
  // A menu entry is addressed by its objectName; without one, picking it is not recorded.
  QStringList unnamed;
  const QList<QAction*>& actions = h.main->findChildren<QAction*>();
  for (const QAction* action : actions) {
    if (action->isSeparator() || action->text().isEmpty() || !action->objectName().isEmpty() ||
        nullptr != action->menu()) {
      continue;
    }
    // The self test's own windows hold entries without one on purpose.
    const auto isProbe = [&h](const QObject* object) {
      for (const QObject* o = object; nullptr != o; o = o->parent()) {
        if (o == h.p.window || o == h.p.surfaces) {
          return true;
        }
      }
      return false;
    };
    const QList<QObject*>& owners = action->associatedObjects();
    if (!isProbe(action) && std::any_of(owners.begin(), owners.end(), [](const QObject* owner) {
          return nullptr != qobject_cast<const QMenu*>(owner) || nullptr != qobject_cast<const QToolBar*>(owner);
        })) {
      unnamed << action->text();
    }
  }
  unnamed.sort();
  verdict("every entry of the main window's menus and toolbars has an objectName", unnamed.isEmpty(),
          unnamed.join(", "));
}

struct group_t {
  QString name;
  void (*check)(CHarness&);
};

/** In the order a run of all takes them. */
const QList<group_t>& allGroups() {
  static const QList<group_t> all = {{"qt-controls", checkQtControls},
                                     {"workspace", checkWorkspace},
                                     {"map", checkMap},
                                     {"plot-icon-grid", checkPlotAndIconGrid},
                                     {"plot-setups", checkPlotSetups},
                                     {"row-buttons", checkRowButtons},
                                     {"geo-search-menus", checkGeoSearchMenus},
                                     {"map-pois", checkMapPois},
                                     {"scenario-twice", checkScenarioTwice},
                                     {"track-details", checkTrackDetails},
                                     {"slow-map", checkSlowMap},
                                     {"render-all", checkRenderAll},
                                     {"replay-refuses", checkReplayRefuses},
                                     {"shoot-scenario", checkShootScenario},
                                     {"marks", checkMarks},
                                     {"menu-names", checkMenuNames}};
  return all;
}
}  // namespace

QStringList CShotSelfTest::groups() {
  QStringList names;
  for (const group_t& group : allGroups()) {
    names << group.name;
  }
  return names;
}

qint32 CShotSelfTest::run(CShotContext& ctx, const QString& group) {
  failures = 0;
  cases = 0;
  if (!group.isEmpty() && !groups().contains(group)) {
    verdict(QString("the self test has a group %1").arg(group), false, groups().join(", "));
    return failures;
  }

  CMainWindow* main = ctx.mainWindow();
  CGisListWks* wks = const_cast<CGisListWks*>(ctx.wksList());
  CCanvas* canvas = ctx.canvas();
  CGisItemTrk* trk = ctx.trk();
  const bool trackUsable =
      nullptr != trk && !trk->getTrackData().segs.isEmpty() && trk->getTrackData().segs.first().pts.size() >= 3;
  if (nullptr == main || nullptr == wks || nullptr == canvas || !trackUsable || 0 == wks->topLevelItemCount()) {
    verdict("the fixture has what the cases need: a main window, a map, a project and a track of three points", false);
    return failures;
  }

  // An item's screen options open beside the click; in a narrow map they fall outside it and cannot be clicked.
  main->showNormal();
  main->resize(1600, 1000);
  settle(500);

  {
    CHarness h(ctx, main, wks, canvas, trk);
    for (const group_t& each : allGroups()) {
      if (group.isEmpty() || group == each.name) {
        each.check(h);
      }
    }
  }
  if (group.isEmpty()) {
    checkCoverage();
  } else {
    qWarning().noquote() << "shoot: unreplayed" << CShotHandlers::unreplayed().join(",");
    qWarning().noquote() << "shoot: groups" << groups().join(",");
  }

  qWarning().noquote() << "shoot: self test" << (cases - failures) << "of" << cases << "cases pass";
  return failures;
}

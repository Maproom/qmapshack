/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2017 Norbert Truchsess <norbert.truchsess@t-online.de>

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

#include "CMainWindow.h"

#include <QtGui>
#include <QtSql>
#include <QtWidgets>

#include "CAbout.h"
#include "canvas/CCanvas.h"
#include "canvas/CPanelMover.h"
#include "config.h"
#include "dem/CDemDraw.h"
#include "dem/CDemList.h"
#include "gis/CGisDatabase.h"
#include "gis/CGisWorkspace.h"
#include "gis/CSetupWorkspace.h"
#include "gis/IGisLine.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/rte/router/CRouterBRouter.h"
#include "gis/rte/router/CRouterRoutino.h"
#include "gis/search/CGeoSearchConfig.h"
#include "gis/search/CGeoSearchWeb.h"
#include "gis/search/CSearch.h"
#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CDetailsTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "gis/trk/surface/CSurfaceDbManager.h"
#include "gis/wpt/CGisItemWpt.h"
#include "help/CHelp.h"
#include "helpers/CMapIconSizesSetup.h"
#include "helpers/CProgressDialog.h"
#include "helpers/CSettings.h"
#include "helpers/CShortcutConfig.h"
#include "helpers/CShortcutSetupDialog.h"
#include "helpers/CToolBarConfig.h"
#include "helpers/CToolBarSetupDialog.h"
#include "helpers/CWptIconDialog.h"
#include "helpers/CWptIconManager.h"
#include "map/CMapDraw.h"
#include "map/CMapItem.h"
#include "map/CMapList.h"
#include "misc.h"
#include "plot/CPlotController.h"
#include "poi/CPoiDraw.h"
#include "poi/CPoiFilePOI.h"
#include "poi/CPoiList.h"
#include "print/CScreenshotDialog.h"
#include "realtime/CRtWorkspace.h"
#include "setup/IAppSetup.h"
#include "tool/CImportDatabase.h"
#include "tool/CMapVrtBuilder.h"
#include "tool/CRoutinoDatabaseBuilder.h"
#include "tool/CSurfaceDatabaseBuilder.h"
#include "units/CCoordFormatSetup.h"
#include "units/CTimeZoneSetup.h"
#include "units/CUnitsSetup.h"
#include "units/IUnit.h"
#include "version.h"

#ifdef Q_OS_WIN64
// clang-format off
#include <windows.h>
#include <dbt.h>
#include <guiddef.h>
#include <initguid.h>
#include <usbiodef.h>

#include "device/CDeviceWatcherWindows.h"
// clang-format on
#endif  // Q_OS_WIN64

CMainWindow* CMainWindow::pSelf = nullptr;

QDir CMainWindow::homeDir;
const QString CMainWindow::mapsPath = "Maps";
const QString CMainWindow::poisPath = "POI";
const QString CMainWindow::demPath = "DEM";
const QString CMainWindow::routinoPath = "Routino";
const QString CMainWindow::brouterPath = "BRouter";
const QString CMainWindow::databasePath = "Databases";
const QString CMainWindow::gpxPath = "GPX";
const QString CMainWindow::scenariosPath = CTrkScenarioStore::kFolder;
const QSet<QString> CMainWindow::paths = {mapsPath,    poisPath,     demPath, routinoPath,
                                          brouterPath, databasePath, gpxPath, scenariosPath};

QMutex CMainWindow::mutex;

CMainWindow::CMainWindow() : id(QRandomGenerator::global()->generate()) {
  qDebug() << "Application ID:" << id;
  SETTINGS;
  homeDir.setPath(cfg.value("Paths/homePath", "").toString());

  pSelf = this;
  setupUi(this);

  qApp->installEventFilter(this);

#ifdef DEVELOPMENT
  setWindowTitle(WHAT_STR ".develop");
#else
  setWindowTitle(WHAT_STR);
#endif

  dockRealtime->toggleViewAction()->setChecked(false);

  CSearch::init();

  IPoiFile::init();
  CPoiFilePOI::init();

  IGisItem::init();
  CGisItemWpt::init();
  wptIconManager = new CWptIconManager(this);

  IUnit::setUnitType((IUnit::type_e)cfg.value("MainWindow/units", IUnit::eTypeMetric).toInt(), this);
  IUnit::setSlopeMode((IUnit::slope_mode_e)cfg.value("Units/slopeMode", IUnit::eSlopeDegrees).toInt());

  QByteArray tz;
  IUnit::tz_mode_e tzmode;
  bool useShortFormat;
  tz = cfg.value("Units/timezone", "UTC").toByteArray();
  tzmode = (IUnit::tz_mode_e)cfg.value("Units/timezone/mode", IUnit::eTZUtc).toInt();
  useShortFormat = cfg.value("Units/time/useShortFormat", false).toBool();
  IUnit::setTimeZoneSetup(tzmode, tz, useShortFormat);

  IUnit::coord_format_e coordFormat;
  coordFormat = (IUnit::coord_format_e)cfg.value("Units/coordFormat", IUnit::eCoordFormat1).toInt();
  IUnit::setCoordFormat(coordFormat);

  CKnownExtension::init(IUnit::self());
  CActivityTrk::init();
  // scans the surface databases now, not while the first track loads under IGisItem::mutexItems
  CSurfaceDbManager::self();

  widgetGisWorkspace = new CGisWorkspace(menuProject, this);
  dockWorkspace->setWidget(widgetGisWorkspace);

  widgetGisDatabase = new CGisDatabase(this);
  dockDatabase->setWidget(widgetGisDatabase);

  widgetRtWorkspace = new CRtWorkspace(this);
  dockRealtime->setWidget(widgetRtWorkspace);

  geoSearchWeb = new CGeoSearchWeb(this);

  // start ---- restore window geometry -----
  cfg.beginGroup("MainWindow");
  if (cfg.contains("geometry")) {
    restoreGeometry(cfg.value("geometry").toByteArray());
  } else {
    QTimer::singleShot(500, this, &CMainWindow::showMaximized);
  }

  if (cfg.contains("state")) {
    restoreState(cfg.value("state").toByteArray());
  }

  if (cfg.contains("dockstate")) {
    dockStates = cfg.value("dockstate").toByteArray();
  }

  menuVisible = cfg.value("menuvisible", false).toBool();

  if (windowState() & Qt::WindowFullScreen) {
    setWindowState(windowState() | Qt::WindowMaximized);
    displayRegular();
  }
  cfg.endGroup();
  // end ---- restore window geometry -----

  connect(actionAbout, &QAction::triggered, this, &CMainWindow::slotAbout);
  connect(actionWiki, &QAction::triggered, this, &CMainWindow::slotWiki);
  connect(actionHelp, &QAction::triggered, this, &CMainWindow::slotHelp);
  connect(actionQuickstart, &QAction::triggered, this, &CMainWindow::slotQuickstart);
  connect(actionAddMapView, &QAction::triggered, this, &CMainWindow::slotAddMapView);
  connect(actionCloneMapView, &QAction::triggered, this, &CMainWindow::slotCloneCanvas);
  connect(actionShowGrid, &QAction::changed, this, [this]() { this->update(); });
  connect(actionShowScale, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionPOIText, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionMapToolTip, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionNightDay, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowMinMaxTrackLabels, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowMinMaxSummary, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackInfoTable, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackInfoPoints, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackSummary, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackProfile, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackHighlight, &QAction::changed, this, &CMainWindow::slotUpdateTabWidgets);
  connect(actionShowTrackInfoPoints, &QAction::triggered, actionShowTrackInfoTable, &QAction::setEnabled);
  connect(actionShowTrackProfile, &QAction::triggered, actionProfileIsWindow, &QAction::setEnabled);
  connect(actionProfileIsWindow, &QAction::triggered, this, &CMainWindow::slotSetProfileMode);
  connect(actionResetPanelPositions, &QAction::triggered, this, []() {
    CPanelMover::resetAll();
    CCanvas::updatePanels();
  });
  connect(actionSetupMapFont, &QAction::triggered, this, &CMainWindow::slotSetupMapFont);
  connect(actionSetupMapIconSizes, &QAction::triggered, this, &CMainWindow::slotSetupMapIconSizes);
  connect(actionSetupMapBackground, &QAction::triggered, this, &CMainWindow::slotSetupMapBackground);
  connect(actionSetupGrid, &QAction::triggered, this, &CMainWindow::slotSetupGrid);
  connect(actionSetupMapPaths, &QAction::triggered, this, &CMainWindow::slotSetupMapPath);
  connect(actionSetupDEMPaths, &QAction::triggered, this, &CMainWindow::slotSetupDemPath);
  connect(actionSetupPOIPaths, &QAction::triggered, this, &CMainWindow::slotSetupPoiPath);
  connect(actionSetupMapView, &QAction::triggered, this, &CMainWindow::slotSetupMapView);
  connect(actionSetupTimeZone, &QAction::triggered, this, &CMainWindow::slotSetupTimeZone);
  connect(actionSetupUnits, &QAction::triggered, this, &CMainWindow::slotSetupUnits);
  connect(actionSetupWorkspace, &QAction::triggered, this, &CMainWindow::slotSetupWorkspace);
  connect(actionSetupCoordFormat, &QAction::triggered, this, &CMainWindow::slotSetupCoordFormat);
  connect(actionSetupToolbar, &QAction::triggered, this, &CMainWindow::slotSetupToolbar);
  connect(actionSetupShortcuts, &QAction::triggered, this, &CMainWindow::slotSetupShortcuts);
  connect(actionImportDatabase, &QAction::triggered, this, &CMainWindow::slotImportDatabase);
  connect(actionSaveGISData, &QAction::triggered, widgetGisWorkspace, &CGisWorkspace::slotSaveAll);
  connect(actionLoadGISData, &QAction::triggered, this, &CMainWindow::slotLoadGISData);
  connect(actionVrtBuilder, &QAction::triggered, this, &CMainWindow::slotBuildVrt);
  connect(actionStoreView, &QAction::triggered, this, &CMainWindow::slotStoreView);
  connect(actionLoadView, &QAction::triggered, this, &CMainWindow::slotLoadView);
  connect(actionClose, &QAction::triggered, this, &CMainWindow::close);
  connect(actionCreateRoutinoDatabase, &QAction::triggered, this, &CMainWindow::slotCreateRoutinoDatabase);
  connect(actionCreateSurfaceDatabase, &QAction::triggered, this, &CMainWindow::slotCreateSurfaceDatabase);
  connect(actionPrintMap, &QAction::triggered, this, &CMainWindow::slotPrintMap);
  connect(actionTakeScreenshot, &QAction::triggered, this, &CMainWindow::slotTakeScreenshot);
  connect(actionCloseTab, &QAction::triggered, this, &CMainWindow::slotCloseTab);
  connect(actionToggleDocks, &QAction::triggered, this, &CMainWindow::slotToggleDocks);
  connect(actionFullScreen, &QAction::triggered, this, &CMainWindow::slotFullScreen);
  connect(actionStartQMapTool, &QAction::triggered, this, &CMainWindow::slotStartQMapTool);
  connect(actionRenameView, &QAction::triggered, this, &CMainWindow::slotRenameView);
  connect(tabWidget, &QTabWidget::tabCloseRequested, this, &CMainWindow::slotTabCloseRequest);
  connect(tabWidget, &QTabWidget::tabBarDoubleClicked, this, &CMainWindow::slotRenameView);

  // to keep tab order in sync with map, dem and poi tab widgets
  connect(tabWidget, &QTabWidget::currentChanged, this, &CMainWindow::slotCurrentTabCanvas);
  connect(tabMaps, &QTabWidget::currentChanged, this, &CMainWindow::slotCurrentTabMaps);
  connect(tabDem, &QTabWidget::currentChanged, this, &CMainWindow::slotCurrentTabDem);
  connect(tabPoi, &QTabWidget::currentChanged, this, &CMainWindow::slotCurrentTabPoi);

  connect(tabWidget->tabBar(), &QTabBar::tabMoved, this, [this](int from, int to) {
    CCanvas* canvasFrom = dynamic_cast<CCanvas*>(tabWidget->widget(from));
    if (canvasFrom == nullptr) return;
    CCanvas* canvasTo = dynamic_cast<CCanvas*>(tabWidget->widget(to));
    if (canvasTo == nullptr) return;
    const QString& keyFrom = canvasFrom->getKey();
    const QString& keyTo = canvasTo->getKey();
    for (int i = 0; i < tabMaps->count(); i++) {
      CMapList* mapList = dynamic_cast<CMapList*>(tabMaps->widget(i));
      if (mapList == nullptr) {
        continue;
      } else if (mapList->getCanvasKey() == keyFrom) {
        from = i;
      } else if (mapList->getCanvasKey() == keyTo) {
        to = i;
      }
    }
    tabMaps->tabBar()->moveTab(from, to);
    tabDem->tabBar()->moveTab(from, to);
    tabPoi->tabBar()->moveTab(from, to);
  });

  if (IAppSetup::getPlatformInstance()->findExecutable("qmaptool").isEmpty()) {
    actionStartQMapTool->setVisible(false);
  }

  cfg.beginGroup("Canvas");
  CMapDraw::loadMapPath(cfg);
  CDemDraw::loadDemPath(cfg);
  CPoiDraw::loadPoiPath(cfg);

  QStringList keys = cfg.value("canvasOrder").toStringList();

  cfg.beginGroup("Views");
  if (keys.isEmpty()) {
    keys = cfg.childGroups();
  }

  for (const QString& key : keys) {
    CCanvas* view = createCanvas(key);
    cfg.beginGroup(key);
    view->loadConfig(cfg);
    cfg.endGroup();  // key
  }
  if (keys.isEmpty()) {
    // keep for new installations without config
    CCanvas* view = createCanvas("");
    // call just to setup default values
    cfg.beginGroup(view->objectName());
    view->loadConfig(cfg);
    cfg.endGroup();
  }
  cfg.endGroup();  // Views

  testForNoView();

  CCanvas::gisLayerOpacity = cfg.value("gisLayerOpacity", 1.0).toFloat();
  widgetGisWorkspace->setOpacity(CCanvas::gisLayerOpacity);

  actionGeoSearch->setChecked(cfg.value("isGeosearchVisible", false).toBool());
  actionShowScale->setChecked(cfg.value("isScaleVisible", true).toBool());
  actionShowGrid->setChecked(cfg.value("isGridVisible", false).toBool());
  actionPOIText->setChecked(cfg.value("POIText", true).toBool());
  actionMapToolTip->setChecked(cfg.value("MapToolTip", true).toBool());
  actionNightDay->setChecked(cfg.value("isNight", false).toBool());
  actionShowMinMaxTrackLabels->setChecked(cfg.value("MinMaxTrackValues", false).toBool());
  actionShowMinMaxSummary->setChecked(cfg.value("ShowMinMaxInformation", true).toBool());
  actionShowTrackInfoTable->setChecked(cfg.value("ShowTrackInfoTable", true).toBool());
  actionShowTrackInfoPoints->setChecked(cfg.value("ShowTrackInfoPoints", true).toBool());
  actionShowTrackSummary->setChecked(cfg.value("ShowTrackSummary", true).toBool());
  actionShowTrackProfile->setChecked(cfg.value("ShowTrackProfile", true).toBool());
  actionShowTrackHighlight->setChecked(cfg.value("ShowTrackHighlight", true).toBool());
  actionFlipMouseWheel->setChecked(cfg.value("flipMouseWheel", false).toBool());
  actionProfileIsWindow->setChecked(cfg.value("profileIsWindow", false).toBool());
  actionLinkMapViews->setChecked(cfg.value("linkMapViews", false).toBool());
  mapFont = cfg.value("mapFont", font()).value<QFont>();
  tabWidget->setCurrentIndex(getTabIndexForCanvasKey(cfg.value("visibleCanvas", "").toString()));
  cfg.endGroup();  // Canvas

  QStatusBar* status = statusBar();
  lblPosWGS84 = new QLabel(status);
  status->addPermanentWidget(lblPosWGS84);

  lblElevation = new QLabel(status);
  status->addPermanentWidget(lblElevation);

  lblSlope = new QLabel(status);
  status->addPermanentWidget(lblSlope);

  lblPosGrid = new QLabel(status);
  status->addPermanentWidget(lblPosGrid);

  docks = {dockMaps, dockDem, dockPoi, dockWorkspace, dockDatabase, dockRte, dockRealtime};

  if (cfg.contains("MainWindow/activedocks")) {
    const QStringList& dockNames = cfg.value("MainWindow/activedocks").toStringList();
    for (QDockWidget* const& dock : std::as_const(docks)) {
      if (dockNames.contains(dock->objectName())) {
        activeDocks << dock;
      }
    }
  }

  for (QDockWidget* const& dock : std::as_const(docks)) {
    connect(dock, &QDockWidget::visibilityChanged, this, &CMainWindow::slotDockVisibilityChanged);
    connect(dock, &QDockWidget::topLevelChanged, this, &CMainWindow::slotDockFloating);
  }

#if defined(Q_OS_MAC)
  const QProxyStyle* qmsStyle = (QProxyStyle*)qApp->style();
  if (QString::compare(qmsStyle->baseStyle()->name(), "macOS", Qt::CaseInsensitive) == 0) {
    // we must get rid of style sheet file due to dark mode awareness:
    // adjust toolbar height and icon size of default style "macOS"
    // to toolbar height and icon size of style "Fusion" instead
    toolBar->setFixedHeight(38);
    toolBar->setIconSize(QSize(24, 24));
    toolBar->setStyleSheet("QToolBar { spacing: 2px; }");
  }
#endif  // defined(Q_OS_MAC)

  QAction* actionToggleToolBar = toolBar->toggleViewAction();
  actionToggleToolBar->setObjectName("actionToggleToolBar");
  actionToggleToolBar->setIcon(QIcon(":/icons/ToolBar.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleToolBar);

  QAction* actionToggleMaps = dockMaps->toggleViewAction();
  actionToggleMaps->setObjectName("actionToggleMaps");
  actionToggleMaps->setIcon(QIcon(":/icons/ToggleMaps.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleMaps);

  QAction* actionToggleDem = dockDem->toggleViewAction();
  actionToggleDem->setObjectName("actionToggleDem");
  actionToggleDem->setIcon(QIcon(":/icons/ToggleDem.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleDem);

  QAction* actionTogglePoi = dockPoi->toggleViewAction();
  actionTogglePoi->setObjectName("actionTogglePoi");
  actionTogglePoi->setIcon(QIcon(":/icons/TogglePoi.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionTogglePoi);

  QAction* actionToggleWorkspace = dockWorkspace->toggleViewAction();
  actionToggleWorkspace->setObjectName("actionToggleWorkspace");
  actionToggleWorkspace->setIcon(QIcon(":/icons/ToggleGis.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleWorkspace);

  QAction* actionToggleRealtime = dockRealtime->toggleViewAction();
  actionToggleRealtime->setObjectName("actionToggleRealtime");
  actionToggleRealtime->setIcon(QIcon(":/icons/ToggleRealTime.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleRealtime);

  QAction* actionToggleDatabase = dockDatabase->toggleViewAction();
  actionToggleDatabase->setObjectName("actionToggleDatabase");
  actionToggleDatabase->setIcon(QIcon(":/icons/ToggleDatabase.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleDatabase);

  QAction* actionToggleRte = dockRte->toggleViewAction();
  actionToggleRte->setObjectName("actionToggleRte");
  actionToggleRte->setIcon(QIcon(":/icons/ToggleRouter.svgt"));
  menuWindow->insertAction(actionSetupToolbar, actionToggleRte);

  menuWindow->insertSeparator(actionSetupToolbar);

  QMenu* menu = new QMenu(this);
  menu->addAction(actionShowTrackHighlight);
  menu->addAction(actionShowMinMaxTrackLabels);
  menu->addAction(actionShowMinMaxSummary);
  menu->addAction(actionShowTrackSummary);
  menu->addAction(actionShowTrackInfoPoints);
  menu->addAction(actionShowTrackInfoTable);
  menu->addAction(actionShowTrackProfile);
  menu->addAction(actionProfileIsWindow);
  menu->addSeparator();
  menu->addAction(actionResetPanelPositions);
  connect(menu, &QMenu::aboutToShow, this,
          [this]() { actionResetPanelPositions->setEnabled(CPanelMover::hasAnyUserPlace()); });
  actionTrackInfo->setMenu(menu);

  QAction* separator = new QAction("---------------", this);
  separator->setSeparator(true);
  separator->setObjectName("separator");

  QList<QAction*> availableActions;
  availableActions = {separator,
                      actionAddMapView,
                      actionShowScale,
                      actionSetupMapFont,
                      actionSetupMapIconSizes,
                      actionShowGrid,
                      actionSetupGrid,
                      actionFlipMouseWheel,
                      actionSetupMapPaths,
                      actionSetupPOIPaths,
                      actionPOIText,
                      actionNightDay,
                      actionMapToolTip,
                      actionTrackInfo,
                      actionShowTrackHighlight,
                      actionShowMinMaxSummary,
                      actionShowMinMaxTrackLabels,
                      actionShowTrackInfoPoints,
                      actionShowTrackInfoTable,
                      actionShowTrackSummary,
                      actionShowTrackProfile,
                      actionProfileIsWindow,
                      actionSetupDEMPaths,
                      actionAbout,
                      actionHelp,
                      actionWiki,
                      actionSetupMapView,
                      actionLoadGISData,
                      actionSaveGISData,
                      actionSetupTimeZone,
                      actionAddEmptyProject,
                      actionGeoSearch,
                      actionCloseAllProjects,
                      actionSetupUnits,
                      actionSetupWorkspace,
                      actionImportDatabase,
                      actionVrtBuilder,
                      actionStoreView,
                      actionLoadView,
                      actionClose,
                      actionCloneMapView,
                      actionCreateRoutinoDatabase,
                      actionCreateSurfaceDatabase,
                      actionPrintMap,
                      actionTakeScreenshot,
                      actionSetupCoordFormat,
                      actionSetupMapBackground,
                      actionCloseTab,
                      actionQuickstart,
                      actionSetupToolbar,
                      actionToggleMaps,
                      actionTogglePoi,
                      actionToggleDem,
                      actionToggleWorkspace,
                      actionToggleRealtime,
                      actionToggleDatabase,
                      actionToggleRte,
                      actionToggleDocks,
                      actionToggleToolBar,
                      actionFullScreen,
                      actionStartQMapTool,
                      actionRenameView,
                      actionLinkMapViews,
                      actionSetupShortcuts};

  QAction* separator1 = new QAction("---------------", this);
  separator1->setSeparator(true);
  separator1->setObjectName("separator");

  QList<QAction*> defaultActions;
  defaultActions = {actionGeoSearch,
                    actionAddEmptyProject,
                    actionLoadGISData,
                    actionSaveGISData,
                    separator,
                    actionShowScale,
                    actionShowGrid,
                    actionPOIText,
                    actionNightDay,
                    actionMapToolTip,
                    actionTrackInfo,
                    separator1,
                    actionSetupToolbar,
                    actionToggleMaps,
                    actionToggleDem,
                    actionToggleWorkspace,
                    actionToggleRealtime,
                    actionToggleDatabase,
                    actionToggleRte,
                    actionToggleDocks,
                    actionFullScreen};

  toolBarConfig = new CToolBarConfig(this, toolBar, availableActions, defaultActions);
  toolBarConfig->loadSettings();

  QList<QAction*> shortcutableActions = availableActions;
  shortcutableActions << widgetGisWorkspace->getWksList().shortcutActions();
  shortcutConfig = new CShortcutConfig(this, shortcutableActions);
  shortcutConfig->loadSettings();

  geoSearchConfig = new CGeoSearchConfig(this);
  connect(geoSearchConfig, &CGeoSearchConfig::sigConfigChanged, this, &CMainWindow::slotGeoSearchConfigChanged);
  geoSearchConfig->load();

  prepareMenuForMac();

  addShortcutActions();

  QTimer::singleShot(100, widgetGisWorkspace, &CGisWorkspace::slotLateInit);

  QTimer::singleShot(100, this, &CMainWindow::slotSanityTest);
}

void CMainWindow::addShortcutActions() {
  // makes a shortcut work while menu and toolbar are hidden
  for (QAction* action : shortcutConfig->configurableActions()) {
    if (!action->shortcuts().isEmpty() && action->shortcutContext() == Qt::WindowShortcut) {
      addAction(action);
    }
  }
}

void CMainWindow::prepareMenuForMac() {
  toolBar->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockMaps->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockDem->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockPoi->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockWorkspace->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockRealtime->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockDatabase->toggleViewAction()->setMenuRole(QAction::NoRole);
  dockRte->toggleViewAction()->setMenuRole(QAction::NoRole);
}

CMainWindow::~CMainWindow() {
  // Invalidate stylesheet to avoid crash after destruction (macOS!)
  qApp->setStyleSheet("");

  CActivityTrk::release();

  saveConfig();

  QList<CCanvas*> allViews;
  QList<QWidget*> allOtherTabs;
  for (int i = 0; i < tabWidget->count(); i++) {
    CCanvas* view = dynamic_cast<CCanvas*>(tabWidget->widget(i));
    if (nullptr == view) {
      allOtherTabs << tabWidget->widget(i);
    } else {
      allViews << view;
    }
  }

  /*
      Delete all widgets in the tab widget other than views. The plot controllers
      in a track detail dialog give back a range they own on destruction,
      which updates the views. So it is important that these are destroyed first.
   */
  qDeleteAll(allOtherTabs);
  /*
      Delete all canvas objects now to make sure they are destroyed before all
      other objects. This allows children of the canvas to access central objects
      like CGisWorkspace safely upon their destruction. (e.g. CMouseRangeTrk to reset
      it's track's draw mode by key)
   */
  qDeleteAll(allViews);

  // delete icon manager explicitely to make sure temporary icon files are
  // removed upon destruction
  delete wptIconManager;

  // make sure to delete the workspace before the database as
  // closing the workspace will send a couple of events to the
  // database widget.
  delete widgetGisWorkspace;
  delete widgetGisDatabase;
}

void CMainWindow::saveConfig() {
  SETTINGS;
  cfg.beginGroup("MainWindow");
  cfg.setValue("state", saveState());
  cfg.setValue("geometry", saveGeometry());
  cfg.setValue("units", IUnit::self().type);
  QStringList activeDockNames;
  for (QDockWidget* const& dock : std::as_const(activeDocks)) {
    activeDockNames << dock->objectName();
  }
  cfg.setValue("activedocks", activeDockNames);

  cfg.setValue("dockstate", dockStates);
  cfg.setValue("menuvisible", menuVisible);
  cfg.endGroup();

  /*
     The "Canvas" section will hold all settings global to all views
     and "Views" section containing a subsection for each view.
   */
  cfg.beginGroup("Canvas");
  QStringList allViewKeys;

  // save setup of all views
  cfg.beginGroup("Views");
  // remove all previous setups in this section first
  cfg.remove(QString());

  // Views
  for (int i = 0; i < tabWidget->count(); i++) {
    CCanvas* view = dynamic_cast<CCanvas*>(tabWidget->widget(i));

    if (nullptr == view) {
      continue;
    }

    // save views
    allViewKeys << view->getKey();
    cfg.beginGroup(view->getKey());
    view->saveConfig(cfg);
    cfg.endGroup();
  }
  cfg.endGroup();  // Views

  cfg.setValue("canvasOrder", allViewKeys);
  cfg.setValue("gisLayerOpacity", CCanvas::gisLayerOpacity);
  const CCanvas* canvas = getVisibleCanvas();
  cfg.setValue("visibleCanvas", canvas != nullptr ? canvas->getKey() : "");
  cfg.setValue("isGeosearchVisible", actionGeoSearch->isChecked());
  cfg.setValue("isScaleVisible", actionShowScale->isChecked());
  cfg.setValue("isGridVisible", actionShowGrid->isChecked());
  cfg.setValue("POIText", actionPOIText->isChecked());
  cfg.setValue("MapToolTip", actionMapToolTip->isChecked());
  cfg.setValue("isNight", actionNightDay->isChecked());
  cfg.setValue("MinMaxTrackValues", actionShowMinMaxTrackLabels->isChecked());
  cfg.setValue("ShowMinMaxInformation", actionShowMinMaxSummary->isChecked());
  cfg.setValue("ShowTrackInfoTable", actionShowTrackInfoTable->isChecked());
  cfg.setValue("ShowTrackInfoPoints", actionShowTrackInfoPoints->isChecked());
  cfg.setValue("ShowTrackSummary", actionShowTrackSummary->isChecked());
  cfg.setValue("ShowTrackProfile", actionShowTrackProfile->isChecked());
  cfg.setValue("ShowTrackHighlight", actionShowTrackHighlight->isChecked());
  cfg.setValue("flipMouseWheel", actionFlipMouseWheel->isChecked());
  cfg.setValue("profileIsWindow", actionProfileIsWindow->isChecked());
  cfg.setValue("linkMapViews", actionLinkMapViews->isChecked());
  cfg.setValue("mapFont", mapFont);
  CMapDraw::saveMapPath(cfg);
  CDemDraw::saveDemPath(cfg);
  CPoiDraw::savePoiPath(cfg);
  cfg.endGroup();  // Canvas

  QByteArray tz;
  IUnit::tz_mode_e tzmode;
  bool useShortFormat;
  IUnit::getTimeZoneSetup(tzmode, tz, useShortFormat);

  cfg.setValue("Units/timezone", tz);
  cfg.setValue("Units/timezone/mode", tzmode);
  cfg.setValue("Units/time/useShortFormat", useShortFormat);
  cfg.setValue("Units/coordFormat", IUnit::getCoordFormat());
  cfg.setValue("Units/slopeMode", IUnit::getSlopeMode());

  toolBarConfig->saveSettings();
  geoSearchConfig->save();
}

void CMainWindow::setupHomePath() {
  SETTINGS;
  homeDir.setPath(cfg.value("Paths/homePath", QDir::homePath()).toString());
  const QString& homePath = QFileDialog::getExistingDirectory(this, tr("Select folder..."), homeDir.absolutePath());
  if (homePath.isEmpty()) {
    return;
  }

  homeDir.setPath(homePath);
  for (const QString& path : paths) {
    if (!homeDir.exists(path)) {
      homeDir.mkpath(path);
    }
  }

  CMapDraw::setupMapPath(homeDir.absoluteFilePath(mapsPath));
  CPoiDraw::setupPoiPath(homeDir.absoluteFilePath(poisPath));
  CDemDraw::setupDemPath(homeDir.absoluteFilePath(demPath));
  CRouterRoutino::self().setupPath(homeDir.absoluteFilePath(routinoPath));
  CRouterBRouter::self().setupLocalDir(homeDir.absoluteFilePath(brouterPath));
  cfg.setValue("Database/lastDatabasePath", homeDir.absoluteFilePath(databasePath));
  cfg.setValue("Paths/lastGisPath", homeDir.absoluteFilePath(gpxPath));
  cfg.setValue("Paths/homePath", homeDir.absolutePath());
  // the folder of the main path, like for all the others
  CTrkScenarioStore::self().setFolder({});
}

CCanvas* CMainWindow::createCanvas(const QString& key) {
  CCanvas* view = new CCanvas(tabWidget, key);
  tabWidget->addTab(view, view->getName());
  connect(view, &CCanvas::sigMousePosition, this, &CMainWindow::slotMousePosition);
  connect(view, &CCanvas::sigMoveAndZoom, this, &CMainWindow::slotMapMoveAndZoom);
  connect(actionShowTrackHighlight, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(false); });
  connect(actionShowMinMaxSummary, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(false); });
  connect(actionShowTrackInfoTable, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(false); });
  connect(actionShowTrackInfoPoints, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(true); });
  connect(actionShowTrackSummary, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(false); });
  connect(actionShowTrackProfile, &QAction::changed, view, [view] { view->slotUpdateTrackInfo(false); });

  connect(view, &CCanvas::sigNameChanged, this, [this](const CCanvas& canvas) {
    int idx = tabWidget->indexOf(&canvas);
    tabWidget->setTabText(idx, canvas.getName());
  });

  return view;
}

QWidget* CMainWindow::getBestWidgetForParent() {
  QWidget* w = CProgressDialog::self();
  if (w) {
    return w;
  }

  // this is a workaround for unittesting
  if (nullptr == pSelf) {
    return nullptr;
  }

  w = self().getVisibleCanvas();
  if (w) {
    return w;
  }

  return &self();
}

QString CMainWindow::getUser() {
  QString user = qEnvironmentVariable("USER");
  if (user.isEmpty()) {
    user = qEnvironmentVariable("USERNAME");  // for windows
    if (user.isEmpty()) {
      user = "QMapShack";
    }
  }

  return user;
}

bool CMainWindow::isScaleVisible() const { return actionShowScale->isChecked(); }

bool CMainWindow::isGridVisible() const { return actionShowGrid->isChecked(); }

bool CMainWindow::isNight() const { return actionNightDay->isChecked(); }

bool CMainWindow::isPoiText() const { return actionPOIText->isChecked(); }

bool CMainWindow::isMapToolTip() const { return actionMapToolTip->isChecked(); }

bool CMainWindow::isShowMinMaxTrackLabels() const { return actionShowMinMaxTrackLabels->isChecked(); }

bool CMainWindow::isShowMinMaxSummary() const { return actionShowMinMaxSummary->isChecked(); }

bool CMainWindow::isShowTrackSummary() const { return actionShowTrackSummary->isChecked(); }

bool CMainWindow::isShowTrackInfoTable() const {
  return actionShowTrackInfoTable->isChecked() && actionShowTrackInfoPoints->isChecked();
}

bool CMainWindow::isShowTrackInfoPoints() const { return actionShowTrackInfoPoints->isChecked(); }

bool CMainWindow::isShowTrackProfile() const { return actionShowTrackProfile->isChecked(); }

bool CMainWindow::isShowTrackHighlight() const { return actionShowTrackHighlight->isChecked(); }

bool CMainWindow::flipMouseWheel() const { return actionFlipMouseWheel->isChecked(); }

bool CMainWindow::profileIsWindow() const { return actionProfileIsWindow->isChecked(); }

void CMainWindow::addMapList(CMapList* list) { list->addToTabWidget(tabMaps); }

void CMainWindow::addDemList(CDemList* list) { list->addToTabWidget(tabDem); }

void CMainWindow::addPoiList(CPoiList* list) { list->addToTabWidget(tabPoi); }

void CMainWindow::hideListsOf(const CCanvas& canvas) {
  auto hide = [&canvas](QTabWidget* tab, auto* type) {
    for (int i = tab->count() - 1; i >= 0; i--) {
      auto* list = dynamic_cast<decltype(type)>(tab->widget(i));
      if (list != nullptr && list->getCanvasKey() == canvas.getKey()) {
        tab->removeTab(i);
        // a change must not be saved to the settings
        disconnect(list, &std::remove_pointer_t<decltype(type)>::sigChanged, nullptr, nullptr);
      }
    }
  };
  hide(tabMaps, static_cast<CMapList*>(nullptr));
  hide(tabDem, static_cast<CDemList*>(nullptr));
  hide(tabPoi, static_cast<CPoiList*>(nullptr));
}

void CMainWindow::addWidgetToTab(QWidget* w) {
  if (tabWidget->indexOf(w) == NOIDX) {
    tabWidget->addTab(w, w->objectName().replace("&", "&&"));
  }
  tabWidget->setCurrentWidget(w);

  CDetailsTrk* detailsTrk = dynamic_cast<CDetailsTrk*>(w);
  if (detailsTrk != nullptr) {
    connect(this, &CMainWindow::sigCanvasChange, detailsTrk, &CDetailsTrk::updateData, Qt::UniqueConnection);
  }
}

CCanvas* CMainWindow::getVisibleCanvas() const {
  int n = tabMaps->currentIndex();
  CMapList* mapList = dynamic_cast<CMapList*>(tabMaps->widget(n));
  n = mapList != nullptr ? getTabIndexForCanvasKey(mapList->getCanvasKey()) : -1;
  return dynamic_cast<CCanvas*>(tabWidget->widget(n));
}

QList<CCanvas*> CMainWindow::getCanvas() const {
  QList<CCanvas*> result;
  const int N = tabWidget->count();
  for (int n = 0; n < N; n++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
    if (canvas != nullptr) {
      result << canvas;
    }
  }

  return result;
}

int CMainWindow::getTabIndexForCanvasKey(const QString& key) const {
  for (int i = 0; i < tabWidget->count(); i++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
    if (canvas != nullptr && canvas->getKey() == key) {
      return i;
    }
  }
  return -1;
}

void CMainWindow::zoomCanvasTo(const QRectF rect) {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    canvas->zoomTo(rect);
  }
}

void CMainWindow::resetMouse() {
  const QList<CCanvas*>& allCanvas = getCanvas();
  for (CCanvas* canvas : allCanvas) {
    canvas->resetMouse();
  }
}

qreal CMainWindow::getElevationAt(const QPointF& pos, bool checkScale) const {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    return canvas->getElevationAt(pos, checkScale);
  } else {
    for (int i = 0; i < tabWidget->count(); i++) {
      canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
      if (canvas) {
        return canvas->getElevationAt(pos, checkScale);
      }
    }
  }
  return NOFLOAT;
}

void CMainWindow::getElevationAt(SGisLine& line) const {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    canvas->getElevationAt(line);
  } else {
    for (int i = 0; i < tabWidget->count(); i++) {
      canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
      if (canvas) {
        canvas->getElevationAt(line);
        return;
      }
    }

    for (int i = 0; i < line.size(); i++) {
      line[i].resetElevation();
    }
  }
}

void CMainWindow::getElevationAt(const QPolygonF& pos, QPolygonF& ele) const {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    canvas->getElevationAt(pos, ele);
  } else {
    for (int i = 0; i < tabWidget->count(); i++) {
      canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
      if (canvas) {
        canvas->getElevationAt(pos, ele);
        return;
      }
    }
    ele.clear();
  }
}

qreal CMainWindow::getSlopeAt(const QPointF& pos) const {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    return canvas->getSlopeAt(pos);
  } else {
    for (int i = 0; i < tabWidget->count(); i++) {
      canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
      if (canvas) {
        return canvas->getSlopeAt(pos);
      }
    }
  }
  return NOFLOAT;
}

void CMainWindow::getSlopeAt(const QPolygonF& pos, QPolygonF& slope) const {
  CCanvas* canvas = getVisibleCanvas();
  if (canvas) {
    canvas->getSlopeAt(pos, slope);
  } else {
    for (int i = 0; i < tabWidget->count(); i++) {
      canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
      if (canvas) {
        canvas->getSlopeAt(pos, slope);
        return;
      }
    }
    slope.clear();
  }
}

void CMainWindow::slotAbout() {
  CAbout dlg(this);
  dlg.exec();
}

void CMainWindow::slotWiki() { QDesktopServices::openUrl(QUrl("https://github.com/Maproom/qmapshack/wiki/DocMain")); }

void CMainWindow::slotQuickstart() {
  // The local page in the GUI's language, else the wiki's quick start for that language.
  const QString& language = IAppSetup::getPlatformInstance()->language();
  if (QFileInfo::exists(helpRoot().absoluteFilePath(language + "/pages/quickstart.html"))) {
    showHelp("pages/quickstart.html");
  } else if (language == "de") {
    QDesktopServices::openUrl(QUrl("https://github.com/Maproom/qmapshack/wiki/DocQuickStartGerman"));
  } else if (language == "ru") {
    QDesktopServices::openUrl(QUrl("https://github.com/Maproom/qmapshack/wiki/DocQuickStartRussian"));
  } else if (language == "es") {
    QDesktopServices::openUrl(QUrl("https://github.com/Maproom/qmapshack/wiki/DocQuickStartSpanish"));
  } else {
    QDesktopServices::openUrl(QUrl("https://github.com/Maproom/qmapshack/wiki/DocQuickStartEnglish"));
  }
}

CCanvas* CMainWindow::addCanvas(const QString& key) {
  CCanvas* canvas = createCanvas(key);
  tabWidget->setCurrentWidget(canvas);
  testForNoView();
  emit sigCanvasChange();
  return canvas;
}

void CMainWindow::slotCloneCanvas() {
  CCanvas* source = getVisibleCanvas();
  if (nullptr == source) {
    return;
  }

  QTemporaryFile temp;
  openFileCheckSuccess(QIODevice::ReadWrite, temp);
  QSettings view(temp.fileName(), QSettings::IniFormat);
  view.clear();

  source->saveConfig(view);

  CCanvas* canvas = addCanvas("");
  if (nullptr == canvas) {
    return;
  }

  canvas->loadConfig(view);
  canvas->slotTriggerCompleteUpdate(CCanvas::redraw_e::eRedrawGis);

  SETTINGS;
  cfg.beginGroup("Canvas");
  cfg.beginGroup("Views");
  cfg.beginGroup(canvas->objectName());
  canvas->saveConfig(cfg);
  cfg.endGroup();
  cfg.endGroup();
  cfg.endGroup();

  testForNoView();
}

void CMainWindow::testForNoView() {
  if (tabWidget->count() == 0) {
    QLabel* label = new QLabel(tabWidget);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setText(
        tr("Use <b>Menu->View->Add Map View</b> to open a new view. Or <b>Menu->File->Load Map View</b> to restore a "
           "saved one. Or click <a href='NewView'>here</a>."));
    label->setObjectName("NoViewInfo");
    connect(label, &QLabel::linkActivated, this,
            static_cast<void (CMainWindow::*)(const QString&)>(&CMainWindow::slotLinkActivated));
    tabWidget->addTab(label, "*");
    return;
  }

  QLabel* label = tabWidget->findChild<QLabel*>("NoViewInfo");

  if (label && tabWidget->count() > 1) {
    delete label;
  }
}

/** @return false if the tab has to stay, or is gone already */
static bool askCloseTab(QWidget* widget) {
  CDetailsTrk* details = dynamic_cast<CDetailsTrk*>(widget);
  return (nullptr == details) || details->askUnsavedScenario();
}

void CMainWindow::slotTabCloseRequest(int i) {
  QWidget* widget = tabWidget->widget(i);
  if (!askCloseTab(widget)) {
    return;
  }
  // other tabs can be gone meanwhile
  i = tabWidget->indexOf(widget);

  QMutexLocker lock(&CMapItem::mutexActiveMaps);
  if (dynamic_cast<CCanvas*>(tabWidget->widget(i)) == nullptr) {
    // the project details wait for a thread that needs the mutex
    lock.unlock();
  }

  int current = tabWidget->currentIndex();
  // current tab is closing
  if (i == current) {
    if ((current + 1) == tabWidget->count()) {
      current--;
    } else {
      current++;
    }
    // would next current tab be any canvas?
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(current));
    if (canvas != nullptr) {
      // yes -> force "visible" canvas as current
      canvas = getVisibleCanvas();
      if (canvas != nullptr) {
        tabWidget->setCurrentIndex(tabWidget->indexOf(canvas));
      }
    }
  }

  delete tabWidget->widget(i);

  testForNoView();
  emit sigCanvasChange();
}

void CMainWindow::slotCurrentTabCanvas(int i) {
  CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
  if (canvas == nullptr) {
    return;
  }
  emit canvas->sigCanvasIsCurrent();

  for (int n = 0; n < tabMaps->count(); n++) {
    CMapList* mapList = dynamic_cast<CMapList*>(tabMaps->widget(n));
    if (mapList == nullptr) {
      continue;
    }
    bool isMapView = canvas->getKey() == mapList->getCanvasKey();
    actionSetupGrid->setEnabled(isMapView);
    actionSetupMapBackground->setEnabled(isMapView);
    actionSetupMapView->setEnabled(isMapView);
    if (isMapView) {
      break;
    }
  }

  for (int n = 0; n < tabWidget->count(); n++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
    if (canvas) {
      if (n == i) {
        canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
        canvas->showProfile(true);
      } else {
        canvas->showProfile(false);
      }
    }
  }
}

void CMainWindow::slotCurrentTabMaps(int i) {
  CMapList* list = dynamic_cast<CMapList*>(tabMaps->widget(i));
  if (list == nullptr) {
    return;
  }

  for (int n = 0; n < tabWidget->count(); n++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
    if (canvas == nullptr) {
      continue;
    }
    if (list->getCanvasKey() == canvas->getKey()) {
      tabWidget->setCurrentIndex(n);
      break;
    }
  }
}

void CMainWindow::slotCurrentTabDem(int i) {
  CDemList* list = dynamic_cast<CDemList*>(tabDem->widget(i));
  if (list == nullptr) {
    return;
  }

  for (int n = 0; n < tabWidget->count(); n++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
    if (canvas == nullptr) {
      continue;
    }
    if (list->getCanvasKey() == canvas->getKey()) {
      tabWidget->setCurrentIndex(n);
      break;
    }
  }
}

void CMainWindow::slotCurrentTabPoi(int i) {
  CPoiList* list = dynamic_cast<CPoiList*>(tabPoi->widget(i));
  if (list == nullptr) {
    return;
  }

  for (int n = 0; n < tabWidget->count(); n++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
    if (canvas == nullptr) {
      continue;
    }
    if (list->getCanvasKey() == canvas->getKey()) {
      tabWidget->setCurrentIndex(n);
      break;
    }
  }
}

void CMainWindow::slotMousePosition(const QPointF& pos, qreal ele, qreal slope) {
  QString str;
  IUnit::degToStr(pos.x(), pos.y(), str);
  lblPosWGS84->setText(str);

  if (ele != NOFLOAT) {
    QString val, unit;
    IUnit::self().meter2elevation(ele, val, unit);
    lblElevation->setText(tr("Ele.: %1%2").arg(val, unit));
    lblElevation->show();
  } else {
    lblElevation->hide();
  }

  if (slope != NOFLOAT) {
    QString val;
    QString unit;
    IUnit::self().slope2string(slope, val, unit);
    lblSlope->setText(tr("Slope: %1%2", "terrain").arg(val, unit));
    lblSlope->show();
  } else {
    lblSlope->hide();
  }

  if (actionShowGrid->isChecked()) {
    CCanvas* canvas = getVisibleCanvas();
    if (canvas) {
      QString str;
      lblPosGrid->show();
      canvas->convertGridPos2Str(pos, str, false);
      lblPosGrid->setText(tr("[Grid: %1]").arg(str));
    }
  } else {
    lblPosGrid->hide();
  }
}

void CMainWindow::slotUpdateTabWidgets() {
  const int N = tabWidget->count();
  for (int n = 0; n < N; n++) {
    QWidget* w = tabWidget->widget(n);
    if (w == nullptr) {
      continue;
    }

    CCanvas* canvas = dynamic_cast<CCanvas*>(w);
    if (canvas != nullptr) {
      canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawAll);
      continue;
    }

    CDetailsTrk* trkDetails = dynamic_cast<CDetailsTrk*>(w);
    if (trkDetails != nullptr) {
      trkDetails->updateData();
      continue;
    }

    w->update();
  }
}

void CMainWindow::slotSetupMapFont() {
  bool ok = false;
  QFont f = QFontDialog::getFont(&ok, mapFont, this);
  if (ok) {
    mapFont = f;
    // a plot outside the track details, e.g. the map's profile, takes the font with its data
    const QList<CPlotController*>& controllers = findChildren<CPlotController*>();
    for (CPlotController* controller : controllers) {
      controller->updateData();
    }
    const QList<CCanvas*>& canvases = findChildren<CCanvas*>();
    for (CCanvas* canvas : canvases) {
      canvas->slotUpdateTrackInfo(false);
    }
    slotUpdateTabWidgets();
  }
}

void CMainWindow::slotSetupMapIconSizes() {
  CMapIconSizesSetup dlg(this);
  dlg.exec();
  if (QDialog::Accepted == dlg.result()) {
    slotUpdateTabWidgets();
  }
}

void CMainWindow::slotSetupMapBackground() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr == canvas) {
    return;
  }
  canvas->setupBackgroundColor();
}

void CMainWindow::slotSetupGrid() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr == canvas) {
    return;
  }
  canvas->setupGrid();
}

void CMainWindow::slotSetupMapPath() { CMapDraw::setupMapPath(); }

void CMainWindow::slotSetupPoiPath() { CPoiDraw::setupPoiPath(); }

void CMainWindow::slotSetupDemPath() { CDemDraw::setupDemPath(); }

void CMainWindow::slotSetupMapView() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr == canvas) {
    return;
  }
  canvas->setup();

  slotLinkMapViews(actionLinkMapViews->isChecked());
}

void CMainWindow::slotSetupTimeZone() {
  CTimeZoneSetup dlg(this);
  dlg.exec();
}

void CMainWindow::slotSetupUnits() {
  CUnitsSetup dlg(this);
  dlg.exec();

  if (QDialog::Accepted == dlg.result()) {
    CKnownExtension::init(IUnit::self());
  }
}

void CMainWindow::slotSetupWorkspace() {
  CSetupWorkspace* dlg = new CSetupWorkspace(widgetGisWorkspace, widgetGisDatabase, this);
  dlg->resize(0, 0);
  dlg->show();
}

void CMainWindow::slotSetupCoordFormat() {
  CCoordFormatSetup dlg(this);
  dlg.exec();
}

void CMainWindow::slotSetupToolbar() {
  CToolBarSetupDialog dlg(this, toolBarConfig);
  dlg.exec();
}

void CMainWindow::slotSetupShortcuts() {
  CShortcutSetupDialog dlg(this, shortcutConfig);
  if (dlg.exec() == QDialog::Accepted) {
    addShortcutActions();
  }
}

void CMainWindow::slotImportDatabase() {
  CImportDatabase* widget = new CImportDatabase(this);
  addWidgetToTab(widget);
}

void CMainWindow::slotBuildVrt() {
  CMapVrtBuilder* widget = new CMapVrtBuilder(this);
  addWidgetToTab(widget);
}

void CMainWindow::slotCreateRoutinoDatabase() {
  CRoutinoDatabaseBuilder* widget = new CRoutinoDatabaseBuilder(this);
  addWidgetToTab(widget);
}

void CMainWindow::slotCreateSurfaceDatabase() {
  // one tab is enough, it also lists the databases
  for (qint32 i = 0; i < tabWidget->count(); i++) {
    if (dynamic_cast<CSurfaceDatabaseBuilder*>(tabWidget->widget(i)) != nullptr) {
      tabWidget->setCurrentIndex(i);
      return;
    }
  }
  CSurfaceDatabaseBuilder* widget = new CSurfaceDatabaseBuilder(this);
  addWidgetToTab(widget);
}

void CMainWindow::slotLoadGISData() {
  SETTINGS;
  QString path = cfg.value("Paths/lastGisPath", QDir::homePath()).toString();
  QString filter = cfg.value("Paths/lastGisFilter", IGisProject::filedialogAllSupported).toString();

  QStringList filenames =
      QFileDialog::getOpenFileNames(this, tr("Load GIS Data..."), path, IGisProject::filedialogLoadFilters, &filter);

  if (filenames.isEmpty()) {
    return;
  }

  loadGISData(filenames);

  path = QFileInfo(filenames.first()).absolutePath();
  cfg.setValue("Paths/lastGisPath", path);
  cfg.setValue("Paths/lastGisFilter", filter);
}

void CMainWindow::loadGISData(const QStringList& filenames) {
  for (const QString& filename : filenames) {
    widgetGisWorkspace->loadGisProject(filename);
  }
}

void CMainWindow::slotStoreView() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr == canvas) {
    return;
  }

  SETTINGS;
  QString path = cfg.value("Paths/lastViewPath", QDir::homePath()).toString();
  QString filename = QFileDialog::getSaveFileName(this, tr("Select output file"), path, tr("QMapShack View (*.view)"));

  if (filename.isEmpty()) {
    return;
  }

  QFileInfo fi(filename);
  if (fi.suffix().toLower() != "view") {
    filename += ".view";
  }

  QSettings view(filename, QSettings::IniFormat);
  view.clear();

  canvas->saveConfig(view);
  view.setValue("key", canvas->objectName());

  path = fi.absolutePath();
  cfg.setValue("Paths/lastViewPath", path);
}

void CMainWindow::slotLoadView() {
  SETTINGS;
  QString path = cfg.value("Paths/lastViewPath", QDir::homePath()).toString();
  QString filename = QFileDialog::getOpenFileName(this, tr("Select file to load"), path, tr("QMapShack View (*.view)"));

  if (filename.isEmpty()) {
    return;
  }

  QSettings view(filename, QSettings::IniFormat);
  const QString& key = view.value("key", QString()).toString();

  // check of view is already loaded.
  for (int i = 0; i < tabWidget->count(); i++) {
    CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(i));
    if (canvas && canvas->getKey() == key) {
      QMessageBox::information(this, tr("Can not add view..."),
                               tr("The view is already loaded as '%1'. You have to close it before loading it again.")
                                   .arg(canvas->getName()),
                               QMessageBox::Abort);
      return;
    }
  }

  // view is unique, add it
  CCanvas* canvas = addCanvas(key);
  if (nullptr == canvas) {
    return;
  }
  canvas->loadConfig(view);

  // save new view in main config.
  cfg.beginGroup("Canvas");
  cfg.beginGroup("Views");
  cfg.beginGroup(canvas->objectName());
  canvas->saveConfig(cfg);
  cfg.endGroup();  // objectName
  cfg.endGroup();  // "Views"
  cfg.endGroup();  // "Canvas"

  // remember path of loaded view as last view's path
  QFileInfo fi(filename);
  path = fi.absolutePath();
  cfg.setValue("Paths/lastViewPath", path);
}

void CMainWindow::slotSetProfileMode(bool /*on*/) {
  for (int i = 0; i < tabWidget->count(); i++) {
    CCanvas* view = dynamic_cast<CCanvas*>(tabWidget->widget(i));
    if (nullptr != view) {
      view->showProfileAsWindow();
    }
  }
}

void CMainWindow::slotPrintMap() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr != canvas) {
    canvas->setMousePrint();
  }
}

void CMainWindow::slotTakeScreenshot() {
  CCanvas* canvas = getVisibleCanvas();
  if (nullptr != canvas) {
    CScreenshotDialog dlg(*canvas, this);
    dlg.exec();
  }
}

void CMainWindow::slotLinkActivated(const QString& link) {
  if (link == "NewView") {
    actionAddMapView->trigger();
  } else if (link == "ShowWiki") {
    slotWiki();
  } else if (link == "ShowQuickStart") {
    slotQuickstart();
  } else if (link == "SetupHome") {
    setupHomePath();
    const int N = tabMaps->count();
    for (int n = 0; n < N; n++) {
      CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->widget(n));
      if (canvas != nullptr) {
        canvas->buildHelpText();
      }
    }
  } else if (link == "GetMaps") {
    CMapList* list = dynamic_cast<CMapList*>(tabMaps->currentWidget());
    if (list == nullptr) {
      return;
    }
    list->slotMapHonk();
  } else if (link == "MapFolders") {
    slotSetupMapPath();
  } else if (link == "PoiFolders") {
    slotSetupPoiPath();
  } else if (link == "VrtBuilder") {
    slotBuildVrt();
  } else if (link == "DemFolders") {
    slotSetupDemPath();
  } else if (link == "CreateRoutino") {
    slotCreateRoutinoDatabase();
  } else if (link == "BRouterSetup") {
    CRouterBRouter::self().slotToolSetupClicked();
  } else if (link == "LoadData") {
    slotLoadGISData();
  } else if (link == "CreateDB") {
    widgetGisDatabase->createDatabase();
  }
}

void CMainWindow::slotLinkActivated(const QUrl& url) {
  const QString& link = url.toString();
  if (link.startsWith("http")) {
    QDesktopServices::openUrl(url);
    return;
  }

  slotLinkActivated(link);
}

void CMainWindow::slotCloseTab() {
  CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->currentWidget());
  if (canvas == nullptr) {
    QWidget* widget = tabWidget->currentWidget();
    if (widget != nullptr && askCloseTab(widget)) {
      widget->deleteLater();
    }
  }
}

void CMainWindow::slotToggleDocks() {
  if (docksVisible()) {
    dockStates = saveState();
    hideDocks();
  } else {
    showDocks();
    if (!dockStates.isEmpty()) {
      restoreState(dockStates);
    }
  }
}

bool CMainWindow::docksVisible() const {
  for (QDockWidget* const& dock : docks) {
    if (!dock->isHidden()) {
      return true;
    }
  }
  return false;
}

void CMainWindow::showDocks() const {
  if (activeDocks.isEmpty()) {
    for (QDockWidget* const& dock : docks) {
      dock->show();
    }
  } else {
    const QList<QDockWidget*> docksToShow(activeDocks);
    for (QDockWidget* const& dock : docksToShow) {
      dock->show();
    }
  }
}

void CMainWindow::hideDocks() {
  activeDocks.clear();
  for (QDockWidget* const& dock : std::as_const(docks)) {
    if (!dock->isHidden()) {
      dock->hide();
      activeDocks << dock;
    }
  }
}

void CMainWindow::slotDockFloating(bool floating) {
  if (floating) {
    QDockWidget* dock = qobject_cast<QDockWidget*>(sender());
    if (dock != nullptr) {
      dock->setWindowFlags(dock->windowFlags() & ~Qt::CustomizeWindowHint);
      dock->show();
    }
  }
}

void CMainWindow::slotDockVisibilityChanged(bool visible) {
  if (visible) {
    activeDocks.clear();
  } else {
    for (QDockWidget* const& dock : std::as_const(docks)) {
      if (!dock->isHidden()) {
        visible = true;
        break;
      }
    }
  }
  actionToggleDocks->setChecked(visible);
}

void CMainWindow::slotFullScreen() {
  QMutexLocker lock(&CMainWindow::mutex);

  if (windowState() & Qt::WindowFullScreen) {
    displayRegular();
  } else {
    displayFullscreen();
  }
}

void CMainWindow::slotStartQMapTool() {
  QStringList arguments;
  if (qlOpts->nosplash) {
    arguments << "--no-splash";
  }
  if (qlOpts->debug) {
    arguments << "--debug";
  }
  if (qlOpts->locale != "") {
    arguments << "--locale" << qlOpts->locale;
  }
  if (qlOpts->fontfamily != "") {
    arguments << "--font-family" << qlOpts->fontfamily;
  }
  if (qlOpts->fontsize != "") {
    arguments << "--font-size" << qlOpts->fontsize;
  }
  if (!qlOpts->colorscheme.isEmpty()) {
    arguments << "--color-scheme" << qlOpts->colorscheme;
  }
  arguments << "--style" << ((QProxyStyle*)qApp->style())->baseStyle()->name();
  QProcess::startDetached("qmaptool", arguments);
}

void CMainWindow::slotGeoSearchConfigChanged() { actionGeoSearch->setIcon(geoSearchConfig->getCurrentIcon()); }

void CMainWindow::slotRenameView() {
  CCanvas* canvas = dynamic_cast<CCanvas*>(tabWidget->currentWidget());
  if (canvas == nullptr) {
    return;
  }
  QString name = canvas->getName();
  name = QInputDialog::getText(this, tr("Rename View..."), tr("Enter new name for view"), QLineEdit::Normal, name);
  if (name.isEmpty()) {
    return;
  }
  canvas->setName(name);
}

void CMainWindow::displayRegular() {
  if (!dockStates.isEmpty()) {
    restoreState(dockStates);
  }
  tabWidget->tabBar()->setVisible(true);
  statusBar()->setVisible(true);
  if (menuVisible) {
    menuBar()->setVisible(true);
  }
  actionFullScreen->setIcon(QIcon(":/icons/FullScreen.svgt"));
  // Windows leaves fullscreen by un-maximizing, applying the saved normal geometry and re-maximizing,
  // all synchronously. Suppress the repaint at that intermediate size.
  setUpdatesEnabled(false);
  setWindowState(windowState() ^ Qt::WindowFullScreen);
  setUpdatesEnabled(true);
}

void CMainWindow::displayFullscreen() {
  dockStates = saveState();
  setWindowState(windowState() | Qt::WindowFullScreen);
  statusBar()->setVisible(false);
  menuVisible = menuBar()->isVisible();
  // menu is handled dynamically as on some platforms (e.g. ubuntu with unity)
  // the menu is not visible but it's actions are active nevertheless
  if (menuVisible) {
    menuBar()->setVisible(false);
  }
  if (docksVisible()) {
    hideDocks();
  }
  if (!toolBarConfig->visibleInFullscreen()) {
    toolBar->setVisible(false);
  }
  tabWidget->tabBar()->setVisible(false);
  actionFullScreen->setIcon(QIcon(":/icons/RegularScreen.svgt"));
}

#ifdef Q_OS_WIN64

static void sendDeviceEvent(DWORD unitmask, bool add) {
  for (char i = 0; i < 26; ++i) {
    if (unitmask & 0x1) {
      QString path = QString::number(i) + "A:/";
      qDebug() << "sendDeviceEvent" << path << add;
      CEventDevice* event = new CEventDevice(path, add);
      QCoreApplication::postEvent(CDeviceWatcherWindows::self(), event);
      // qDebug() << "postEvent";
    }
    unitmask = unitmask >> 1;
  }
}

bool CMainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
  MSG* msg = (MSG*)message;
  // qDebug() << "nativeEvent" << eventType << msg->message << msg->lParam << msg->wParam;

  if (WM_DEVICECHANGE == msg->message) {
    // qDebug() << "WM_DEVICECHANGE";
    PDEV_BROADCAST_HDR pHdr = (PDEV_BROADCAST_HDR)msg->lParam;
    switch (msg->wParam) {
      case DBT_DEVICEARRIVAL: {
        qDebug() << "DBT_DEVICEARRIVAL" << pHdr->dbch_devicetype;
        if (pHdr->dbch_devicetype == DBT_DEVTYP_VOLUME) {
          PDEV_BROADCAST_VOLUME pHdrv = (PDEV_BROADCAST_VOLUME)pHdr;
          sendDeviceEvent(pHdrv->dbcv_unitmask, true);
        }
        break;
      }

      case DBT_DEVICEREMOVECOMPLETE: {
        qDebug() << "DBT_DEVICEREMOVECOMPLETE" << pHdr->dbch_devicetype;
        if (pHdr->dbch_devicetype == DBT_DEVTYP_VOLUME) {
          PDEV_BROADCAST_VOLUME pHdrv = (PDEV_BROADCAST_VOLUME)pHdr;
          sendDeviceEvent(pHdrv->dbcv_unitmask, false);
        }
        break;
      }

      default: {
        break;
      }
    }
  }

  return QWidget::nativeEvent(eventType, message, result);
}
#endif  // Q_OS_WIN64

void CMainWindow::dragEnterEvent(QDragEnterEvent* event) {
  if (event->mimeData()->hasUrls()) {
    QList<QUrl> urls = event->mimeData()->urls();
    QFileInfo fi(urls[0].path());
    QString ext = fi.suffix().toUpper();

    if ((ext == "QMS") || (ext == "GPX") || (ext == "SLF") || (ext == "FIT") || (ext == "TCX") || (ext == "SML") ||
        (ext == "LOG")) {
      event->acceptProposedAction();
    }
  }
}

void CMainWindow::dropEvent(QDropEvent* event) {
  const QList<QUrl>& urls = event->mimeData()->urls();

  QStringList filenames;
  for (const QUrl& url : urls) {
    filenames << url.toLocalFile();
  }

  loadGISData(filenames);

  event->acceptProposedAction();
}

void CMainWindow::slotSanityTest() {
  try {
    CProj proj;
    proj.init("EPSG:4326", "EPSG:32661");

    if (!proj.isValid()) {
      throw QException();
    }

    QPointF pt(11 * DEG_TO_RAD, 80 * DEG_TO_RAD);

    proj.transform(pt, PJ_FWD);
    if ((qFloor(pt.x()) != 2212361) || (qFloor(pt.y()) != 907496)) {
      throw QException();
    }

    proj.transform(pt, PJ_INV);
    if ((qRound(pt.x() * RAD_TO_DEG) != 11) || (qRound(pt.y() * RAD_TO_DEG) != 80)) {
      throw QException();
    }
    qDebug() << "Sanity test passed.";
  } catch (const QException& /*e*/) {
    QMessageBox::critical(this, tr("Fatal..."),
                          tr("QMapShack detected a badly installed Proj library. Please contact the package maintainer "
                             "of your distribution to fix it."),
                          QMessageBox::Close);
    deleteLater();
  }
}

void CMainWindow::slotHelp() { showHelp("index.html"); }

QDir CMainWindow::helpRoot() {
  // The source tree's pages match the code this binary was built from; an installed package has no source tree.
  QDir root(QString::fromUtf8(QMS_SOURCE_DOC_HTML));
  if (!QFileInfo::exists(root.absoluteFilePath("en/index.html"))) {
    root = QFileInfo(IAppSetup::getPlatformInstance()->helpFile()).absoluteDir();
  }
  return root;
}

void CMainWindow::showHelp(const QString& page) {
  // The GUI's language, else English: each language is a folder of its own.
  const QDir& root = helpRoot();
  QString file = root.absoluteFilePath(IAppSetup::getPlatformInstance()->language() + "/" + page);
  if (!QFileInfo::exists(file)) {
    file = root.absoluteFilePath("en/" + page);
  }
  qDebug() << "help page" << file;
  if (!QFileInfo::exists(file)) {
    QMessageBox::warning(this, tr("Help"),
                         tr("The help pages are missing (%1). Please reinstall QMapShack.").arg(file));
    return;
  }

  if (help.isNull()) {
    help = new CHelp(file, this);
    help->place(this);
  } else {
    help->setPage(file);
  }

  help->setVisible(true);
  help->setWindowState(help->windowState() & ~Qt::WindowMinimized);
  help->raise();
  help->activateWindow();
}

void CMainWindow::slotMapMoveAndZoom(int idx, const QPointF& focus) {
  if (!actionLinkMapViews->isChecked()) {
    return;
  }

  CCanvas* canvasSrc = qobject_cast<CCanvas*>(sender());
  if (nullptr == canvasSrc) {
    return;
  }

  const int N = tabWidget->count();
  for (int n = 0; n < N; n++) {
    CCanvas* canvasTar = qobject_cast<CCanvas*>(tabWidget->widget(n));
    if ((nullptr == canvasTar) || (canvasSrc == canvasTar)) {
      continue;
    }

    canvasTar->zoom(idx);
    canvasTar->moveTo(focus);
  }
}

void CMainWindow::slotLinkMapViews(bool on) {
  if (!on) {
    return;
  }

  const int N = tabWidget->count();
  int n = 0;
  CCanvas* canvas = nullptr;
  for (; n < N; n++) {
    canvas = qobject_cast<CCanvas*>(tabWidget->widget(n));
    if (nullptr != canvas) {
      break;
    }
  }

  if (nullptr == canvas) {
    return;
  }

  const QString& projection = canvas->getProjection();
  CCanvas::scales_type_e scaletype = canvas->getScalesType();

  for (; n < N; n++) {
    canvas = qobject_cast<CCanvas*>(tabWidget->widget(n));
    if (nullptr == canvas) {
      break;
    }

    if (canvas->getProjection() != projection || canvas->getScalesType() != scaletype) {
      const QString& msg =
          tr("To link map views all map views must have "
             "the same projection and scale type. The function "
             "'Link Map Views' will be switched off, now.");
      QMessageBox::warning(this, tr("Link Map Views..."), msg, QMessageBox::Ok);
      actionLinkMapViews->setChecked(false);
      return;
    }
  }

  if (nullptr == canvas) {
    return;
  }

  CCanvas* current = getVisibleCanvas();
  if (nullptr == current) {
    canvas->linkMapViewEnabled();
  } else {
    current->linkMapViewEnabled();
  }
}

void CMainWindow::slotAddMapView() {
  // call with empty name to get a unique default name
  CCanvas* canvas = addCanvas("");
  if (nullptr == canvas) {
    return;
  }

  SETTINGS;
  cfg.beginGroup("Canvas");
  cfg.beginGroup("Views");
  cfg.beginGroup(canvas->objectName());
  canvas->loadConfig(cfg);
  cfg.endGroup();
  cfg.endGroup();
  cfg.endGroup();
}

bool CMainWindow::eventFilter(QObject* obj, QEvent* event) {
  if (event->type() == QEvent::FileOpen) {
    QFileOpenEvent* openEvent = static_cast<QFileOpenEvent*>(event);
    qDebug() << "load GIS file:" << openEvent->file();
    widgetGisWorkspace->loadGisProject(openEvent->file());
  }
  return QMainWindow::eventFilter(obj, event);
}

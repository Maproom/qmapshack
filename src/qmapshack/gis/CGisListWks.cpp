/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2017 Norbert Truchsess <norbert.truchsess@t-online.de>
    Copyright (C) 2019 Henri Hornburg <hrnbg@t-online.de>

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

#if defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)
#include "device/CDeviceWatcherLinux.h"
#endif
#ifdef Q_OS_WIN
#include "device/CDeviceWatcherWindows.h"
#endif
#ifdef Q_OS_MAC
#include "device/CDeviceWatcherMac.h"
#endif
#include <QApplication>
#include <QScopeGuard>
#include <QtSql>
#include <QtWidgets>

#include "canvas/CCanvas.h"
#include "device/IDevice.h"
#include "gis/CGisDatabase.h"
#include "gis/CGisListWks.h"
#include "gis/CGisWorkspace.h"
#include "gis/CSelDevices.h"
#include "gis/CWksItemDelegate.h"
#include "gis/IGisItem.h"
#include "gis/db/CDBProject.h"
#include "gis/db/CLostFoundProject.h"
#include "gis/db/CSelectDBFolder.h"
#include "gis/db/CSetupFolder.h"
#include "gis/db/macros.h"
#include "gis/fit2/CFit2Project.h"
#include "gis/gpx/CGpxProject.h"
#include "gis/ovl/CGisItemOvlArea.h"
#include "gis/prj/IGisProject.h"
#include "gis/qlb/CQlbProject.h"
#include "gis/qms/CQmsProject.h"
#include "gis/rte/CGisItemRte.h"
#include "gis/search/CGeoSearch.h"
#include "gis/search/CGeoSearchWeb.h"
#include "gis/slf/CSlfProject.h"
#include "gis/suunto/CSmlProject.h"
#include "gis/tcx/CTcxProject.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CProgressDialog.h"
#include "helpers/CSelectCopyAction.h"
#include "helpers/CSelectProjectDialog.h"
#include "helpers/CSettings.h"
#include "helpers/CWptIconManager.h"
#include "setup/IAppSetup.h"

#undef DB_VERSION
#define DB_VERSION 5

class CGisListWksEditLock {
 public:
  CGisListWksEditLock(bool waitCursor, QRecursiveMutex& mutex) : mutex(mutex), waitCursor(waitCursor) {
    if (waitCursor) {
      // Only switch to wait cursor if there is no progress dialog allready started.
      if (CProgressDialog::self() == nullptr) {
        CCanvas::setOverrideCursor(Qt::WaitCursor, "CGisListWksEditLock");
      } else {
        // set to false to stop dtor from removing the wait cursor.
        this->waitCursor = false;
      }
    }
    mutex.lock();
  }
  ~CGisListWksEditLock() {
    if (waitCursor) {
      CCanvas::restoreOverrideCursor("~CGisListWksEditLock");
    }
    mutex.unlock();
  }

 private:
  QRecursiveMutex& mutex;
  bool waitCursor;
};

CGisListWks::CGisListWks(QWidget* parent) : QTreeWidget(parent) {
  CWksItemDelegate* delegate = new CWksItemDelegate(this);
  connect(delegate, &CWksItemDelegate::sigUpdateCanvas, this, &CGisListWks::sigChanged);
  setItemDelegate(delegate);

  setEditTriggers(DoubleClicked | AnyKeyPressed | CurrentChanged | SelectedClicked);
  header()->setSectionResizeMode(0, QHeaderView::Stretch);

  db = QSqlDatabase::addDatabase("QSQLITE", "Workspace1");
  const QString& config = databasePathOverride.isEmpty()
                              ? QDir(IAppSetup::getPlatformInstance()->userDataPath()).filePath("workspace.db")
                              : databasePathOverride;
  db.setDatabaseName(config);
  db.open();
  configDB();

  // workspace project related actions
  actionShowOnMap = addAction("actionShowOnMap", QIcon("://icons/ShowAll.svgt"), tr("Show on Map"), this,
                              &CGisListWks::slotShowOnMap, eCategoryProject);
  actionHideFrMap = addAction("actionHideFrMap", QIcon("://icons/ShowNone.svgt"), tr("Hide from Map"), this,
                              &CGisListWks::slotHideFrMap, eCategoryProject);
  actionGroupSort = new QActionGroup(this);
  actionGroupSort->setExclusive(true);
  actionSortByTime = addSortAction("actionSortByTime", this, actionGroupSort, "://icons/Time.svgt", tr("Sort by Time"),
                                   IGisProject::eSortFolderTime, eCategoryProject);
  actionSortByName = addSortAction("actionSortByName", this, actionGroupSort, "://icons/SortName.svgt",
                                   tr("Sort by Name"), IGisProject::eSortFolderName, eCategoryProject);
  actionSortByRating = addSortAction("actionSortByRating", this, actionGroupSort, "://icons/Tag.svgt",
                                     tr("Sort by Rating"), IGisProject::eSortFolderRating, eCategoryProject);
  actionFilterProject = addAction("actionFilterProject", QIcon("://icons/Filter.svgt"), tr("Filter Project"), this,
                                  &CGisListWks::slotAddProjectFilter, eCategoryProject);
  actionFilterProject->setCheckable(true);
  actionAutoSave = addAction("actionAutoSave", QIcon("://icons/AutoSaveNoA.svgt"), tr("Autom. Save"), this,
                             &CGisListWks::slotAutoSaveProject, eCategoryProject);
  actionAutoSave->setCheckable(true);
  actionUserFocusPrj = addAction("actionUserFocusPrj", QIcon("://icons/Focus.svgt"), tr("Active Project"), this,
                                 &CGisListWks::slotUserFocusPrj, eCategoryProject);
  actionUserFocusPrj->setCheckable(true);
  actionAutoSyncToDev =
      addAction("actionAutoSyncToDev", QIcon("://icons/DeviceNoSync.svgt"), tr("Autom. Sync. w. Device"), this,
                &CGisListWks::slotAutoSyncProject, eCategoryProject);
  actionAutoSyncToDev->setCheckable(true);

  actionSave = addAction("actionSave", QIcon("://icons/SaveGIS.svgt"), tr("Save"), this, &CGisListWks::slotSaveProject,
                         eCategoryProject);
  actionSaveAs = addAction("actionSaveAs", QIcon("://icons/SaveGISAs.svgt"), tr("Save as..."), this,
                           &CGisListWks::slotSaveAsProject, eCategoryProject);
  actionSaveAsStrict =
      addAction("actionSaveAsStrict", QIcon("://icons/SaveGISAsGpx11.svgt"), tr("Save as GPX 1.1 w/o ext..."), this,
                &CGisListWks::slotSaveAsStrictGpx11Project, eCategoryProject);
  actionSyncWksDev = addAction("actionSyncWksDev", QIcon("://icons/Device.svgt"), tr("Send to Devices"), this,
                               &CGisListWks::slotSyncWksDev, eCategoryProject);
  actionSyncDB = addAction("actionSyncDB", QIcon("://icons/DatabaseSync.svgt"), tr("Sync. with Database"), this,
                           &CGisListWks::slotSyncDB, eCategoryProject);
  actionCloseProj = addAction("actionCloseProj", QIcon("://icons/Close.svgt"), tr("Close"), this,
                              &CGisListWks::slotCloseProject, eCategoryProject);

  // device project related actions
  actionSyncDevWks = addAction("actionSyncDevWks", QIcon("://icons/Device.svgt"), tr("Update Project on Device"), this,
                               &CGisListWks::slotSyncDevWks, eCategoryProject);

  // common to all items actions
  actionEditDetails = addAction("actionEditDetails", QIcon("://icons/EditDetails.svgt"), tr("Edit..."), this,
                                &CGisListWks::slotEdit, eCategoryItem);
  actionTagItem = addAction("actionTagItem", QIcon("://icons/Tag.svgt"), tr("Set Tags"), this,
                            &CGisListWks::slotTagItem, eCategoryItem);
  actionCopyItem = addAction("actionCopyItem", QIcon("://icons/Copy.svgt"), tr("Copy to..."), this,
                             &CGisListWks::slotCopy, eCategoryItem);
  actionDelete = addAction("actionDelete", QIcon("://icons/DeleteOne.svgt"), tr("Delete"), this,
                           &CGisListWks::slotDelete, eCategoryItem);

  // track related actions
  actionFocusTrk = addAction("actionFocusTrk", QIcon("://icons/TrkProfile.svgt"), tr("Track Information"), this,
                             &CGisListWks::slotFocusTrk, eCategoryTrack);
  actionFocusTrk->setCheckable(true);
  actionRangeTrk = addAction("actionRangeTrk", QIcon("://icons/SelectRange.svgt"), tr("Select Range"), this,
                             &CGisListWks::slotRangeTrk, eCategoryTrack);
  actionEditTrk = addAction("actionEditTrk", QIcon("://icons/LineMove.svgt"), tr("Edit Track Points"), this,
                            &CGisListWks::slotEditTrk, eCategoryTrack);
  actionReverseTrk = addAction("actionReverseTrk", QIcon("://icons/Reverse.svgt"), tr("Reverse Track"), this,
                               &CGisListWks::slotReverseTrk, eCategoryTrack);
  actionCombineTrk = addAction("actionCombineTrk", QIcon("://icons/Combine.svgt"), tr("Combine Tracks"), this,
                               &CGisListWks::slotCombineTrk, eCategoryTrack);
  actionEleWptTrk = addAction("actionEleWptTrk", QIcon("://icons/SetEle.svgt"), tr("Replace Elevation by DEM"), this,
                              &CGisListWks::slotEleWptTrk, eCategoryItem);
  actionCopyTrkWithWpt =
      addAction("actionCopyTrkWithWpt", QIcon("://icons/CopyTrkWithWpt.svgt"), tr("Copy Track with Waypoints"), this,
                &CGisListWks::slotCopyTrkWithWpt, eCategoryTrack);
  actionToRoute = addAction("actionToRoute", QIcon("://icons/Route.svgt"), tr("Convert to Route"), this,
                            &CGisListWks::slotToRoute, eCategoryTrack);
  actionToArea = addAction("actionToArea", QIcon("://icons/Area.svgt"), tr("Convert to Area"), this,
                           &CGisListWks::slotToArea, eCategoryTrack);
  actionNogoTrk = addAction("actionNogoTrk", QIcon("://icons/NoGo.svgt"), tr("Toggle Nogo-Line"), this,
                            &CGisListWks::slotNogoItem, eCategoryItem);
  actionNogoTrk->setCheckable(true);

  // waypoint related actions
  actionBubbleWpt = addAction("actionBubbleWpt", QIcon("://icons/Bubble.svgt"), tr("Show Bubble"), this,
                              &CGisListWks::slotBubbleWpt, eCategoryWaypoint);
  actionBubbleWpt->setCheckable(true);
  actionMoveWpt = addAction("actionMoveWpt", QIcon("://icons/WptMove.svgt"), tr("Move Waypoint"), this,
                            &CGisListWks::slotMoveWpt, eCategoryWaypoint);
  actionProjWpt = addAction("actionProjWpt", QIcon("://icons/WptProj.svgt"), tr("Proj. Waypoint..."), this,
                            &CGisListWks::slotProjWpt, eCategoryWaypoint);
  actionEditRadiusWpt = addAction("actionEditRadiusWpt", QIcon("://icons/WptEditProx.svgt"), tr("Change Radius"), this,
                                  &CGisListWks::slotEditRadiusWpt, eCategoryWaypoint);
  actionDelRadiusWpt = addAction("actionDelRadiusWpt", QIcon("://icons/WptDelProx.svgt"), tr("Delete Radius"), this,
                                 &CGisListWks::slotDelRadiusWpt, eCategoryWaypoint);
  actionCopyCoordWpt = addAction("actionCopyCoordWpt", QIcon("://icons/CopyCoord.svgt"), tr("Copy position"), this,
                                 &CGisListWks::slotCopyCoordWpt, eCategoryWaypoint);

  // route related actions
  actionFocusRte = addAction("actionFocusRte", QIcon("://icons/RteInstr.svgt"), tr("Route Instructions"), this,
                             &CGisListWks::slotFocusRte, eCategoryRoute);
  actionFocusRte->setCheckable(true);
  actionCalcRte = addAction("actionCalcRte", QIcon("://icons/Apply.svgt"), tr("Calculate Route"), this,
                            &CGisListWks::slotCalcRte, eCategoryRoute);
  actionResetRte = addAction("actionResetRte", QIcon("://icons/Reset.svgt"), tr("Reset Route"), this,
                             &CGisListWks::slotResetRte, eCategoryRoute);
  actionEditRte = addAction("actionEditRte", QIcon("://icons/LineMove.svgt"), tr("Edit Route"), this,
                            &CGisListWks::slotEditRte, eCategoryRoute);
  actionReverseRte = addAction("actionReverseRte", QIcon("://icons/Reverse.svgt"), tr("Reverse Route"), this,
                               &CGisListWks::slotReverseRte, eCategoryRoute);
  actionRte2Trk = addAction("actionRte2Trk", QIcon("://icons/Track.svgt"), tr("Convert to Track"), this,
                            &CGisListWks::slotRte2Trk, eCategoryRoute);

  // area related actions
  actionEditArea = addAction("actionEditArea", QIcon("://icons/AreaMove.svgt"), tr("Edit Area Points"), this,
                             &CGisListWks::slotEditArea, eCategoryArea);
  actionNogoArea = addAction("actionNogoArea", QIcon("://icons/NoGo.svgt"), tr("Toggle Nogo-Area"), this,
                             &CGisListWks::slotNogoItem, eCategoryItem);
  actionNogoArea->setCheckable(true);

  // several GIS items related actions
  actionRteFromWpt = addAction("actionRteFromWpt", QIcon("://icons/Route.svgt"), tr("Create Route..."), this,
                               &CGisListWks::slotRteFromWpt, eCategoryWaypoint);
  actionEditPrxWpt = addAction("actionEditPrxWpt", QIcon("://icons/WptEditProx.svgt"), tr("Change Proximity..."), this,
                               &CGisListWks::slotEditPrxWpt, eCategoryWaypoint);
  actionChangeIconWpt = addAction("actionChangeIconWpt", QIcon("://icons/waypoints/PinBlue.svg"), tr("Change Icon..."),
                                  this, &CGisListWks::slotSymWpt, eCategoryWaypoint);

  connect(qApp, &QApplication::aboutToQuit, this, &CGisListWks::slotSaveWorkspace);
  connect(this, &CGisListWks::customContextMenuRequested, this, &CGisListWks::slotContextMenu);
  connect(this, &CGisListWks::itemDoubleClicked, this, &CGisListWks::slotItemDoubleClicked);
  connect(this, &CGisListWks::itemChanged, this, &CGisListWks::slotItemChanged);
  timerActionState = new QTimer(this);
  timerActionState->setSingleShot(true);
  timerActionState->setInterval(0);
  connect(timerActionState, &QTimer::timeout, this, &CGisListWks::updateActionState);

  connect(this, &CGisListWks::itemSelectionChanged, this, &CGisListWks::scheduleActionStateUpdate);
  connect(model(), &QAbstractItemModel::rowsInserted, this, &CGisListWks::scheduleActionStateUpdate);
  connect(model(), &QAbstractItemModel::rowsRemoved, this, &CGisListWks::scheduleActionStateUpdate);

  updateActionState();

  SETTINGS;
  saveOnExit = cfg.value("Database/saveOnExit", saveOnExit).toBool();
  saveEvery = cfg.value("Database/saveEvery", saveEvery).toInt();

  if (saveOnExit && (saveEvery > 0)) {
    QTimer::singleShot(saveEvery * 60000, this, &CGisListWks::slotSaveWorkspace);
  }

  if (cfg.value("Database/device support", true).toBool()) {
    qDebug() << "Device support enabled";
#ifdef Q_OS_MAC
    deviceWatcher = new CDeviceWatcherMac(this);
#else
#ifdef Q_OS_WIN
    deviceWatcher = new CDeviceWatcherWindows(this);
#else
#ifdef HAVE_DBUS
    deviceWatcher = new CDeviceWatcherLinux(this);
#endif  // HAVE_DBUS
#endif  // Q_OS_WIN
#endif  // Q_OS_MAC

    if (deviceWatcher) {
      connect(deviceWatcher, &IDeviceWatcher::sigChanged, this, &CGisListWks::sigChanged);
      connect(deviceWatcher, &IDeviceWatcher::sigChanged, this, &CGisListWks::slotNewDevice);
    }
  }
}

CGisListWks::~CGisListWks() {}

QString CGisListWks::databasePathOverride;

void CGisListWks::setDatabasePath(const QString& path) { databasePathOverride = path; }

void CGisListWks::configDB() {
  QSqlQuery query(db);

  QUERY_RUN("PRAGMA locking_mode=EXCLUSIVE", return)
  QUERY_RUN("PRAGMA synchronous=OFF", return)
  QUERY_RUN("PRAGMA temp_store=MEMORY", return)
  QUERY_RUN("PRAGMA default_cache_size=50", return)
  QUERY_RUN("PRAGMA page_size=8192", return)

  // When migrating the database these tables are used.
  // Due to caching they can't be dropped right after the
  // migration. That is why we look for them on startup.
  // And delete them as a second chance.
  if (query.exec("select * from tmp_workspace")) {
    QUERY_RUN("DROP TABLE tmp_workspace;", return);
  }

  if (!query.exec("SELECT version FROM versioninfo")) {
    initDB();
  } else if (query.next()) {
    int version = query.value(0).toInt();
    if (version != DB_VERSION) {
      migrateDB(version);
    }
  } else {
    initDB();
  }
}

void CGisListWks::initDB() {
  QSqlQuery query(db);

  if (query.exec("CREATE TABLE versioninfo ( version TEXT )")) {
    query.prepare("INSERT INTO versioninfo (version) VALUES(:version)");
    query.bindValue(":version", DB_VERSION);
    QUERY_EXEC();
  }

  QUERY_RUN(
      "CREATE TABLE workspace ("
      "id             INTEGER PRIMARY KEY AUTOINCREMENT,"
      "type           INTEGER NOT NULL,"
      "name           TEXT NOT NULL,"
      "keyqms         TEXT NOT NULL,"
      "changed        BOOLEAN DEFAULT FALSE,"
      "visible        BOOLEAN DEFAULT TRUE,"
      "data           BLOB NOT NULL"
      ")",
      NO_CMD)

  if (query.exec("CREATE TABLE userfocus ( focus TEXT )")) {
    query.prepare("INSERT INTO userfocus (focus) VALUES(:focus)");
    query.bindValue(":focus", "");
    QUERY_EXEC();
  }
}

void CGisListWks::migrateDB(int version) {
  qDebug() << "workspace.db has version " << version << ", migration to version " << DB_VERSION << " required";

  // try to migrate between the database versions step by step (as soon as applicable)
  if (version < 2) {
    migrateDB1to2();
  }
  if (version < 3) {
    migrateDB2to3();
  }
  if (version < 4) {
    migrateDB3to4();
  }
  if (version < 5) {
    migrateDB4to5();
  }

  // save the new version to the database
  QSqlQuery query(db);
  query.prepare("UPDATE versioninfo set version=:version");
  query.bindValue(":version", DB_VERSION);
  QUERY_EXEC();
}

void CGisListWks::migrateDB1to2() {
  qDebug() << "migrating workspace.db from version 1 to version 2";
  // add a new column `visible` to the database
  // the default value is `true`, as - by default in older versions of QMS - all saved projects
  // have been loaded and shown on the map directly after starting
  QSqlQuery query(db);
  QUERY_RUN("ALTER TABLE workspace ADD COLUMN visible BOOLEAN DEFAULT TRUE;", NO_CMD)
}

void CGisListWks::migrateDB2to3() {
  QSqlQuery query(db);

  QUERY_RUN("BEGIN TRANSACTION;", return)
  QUERY_RUN("ALTER TABLE workspace RENAME TO tmp_workspace;", return)
  QUERY_RUN(
      "CREATE TABLE workspace ("
      "id             INTEGER PRIMARY KEY AUTOINCREMENT,"
      "type           INTEGER NOT NULL,"
      "name           TEXT NOT NULL,"
      "keyqms         TEXT NOT NULL,"
      "changed        BOOLEAN DEFAULT FALSE,"
      "visible        BOOLEAN DEFAULT TRUE,"
      "data           BLOB NOT NULL"
      ")",
      return);
  QUERY_RUN("INSERT INTO workspace(id,type,name,keyqms,changed,visible,data) SELECT * FROM tmp_workspace;", return)
  QUERY_RUN("COMMIT;", return)
  QUERY_RUN("DROP TABLE tmp_workspace;", return)
}

void CGisListWks::migrateDB3to4() {
  QSqlQuery query(db);

  if (query.exec("CREATE TABLE userfocus ( focus TEXT )")) {
    query.prepare("INSERT INTO userfocus (focus) VALUES(:focus)");
    query.bindValue(":focus", "");
    QUERY_EXEC();
  }
}

void CGisListWks::migrateDB4to5() {
  // old enum types
  // enum type_e {
  //   eTypeGeoSearch,   --> 0
  //   eTypeQms,
  //   eTypeGpx,
  //   eTypeDb,
  //   eTypeLostFound,
  //   eTypeTwoNav,
  //   eTypeSlf,
  //   eTypeFit,
  //   eTypeTcx,
  //   eTypeSml,
  //   eTypeLog,
  //   eTypeQlb         --> 11
  // };

  IWksItem::type_e newTypes[12] = {
      IWksItem::eTypeGeoSearch, IWksItem::eTypeQms,    IWksItem::eTypeGpx, IWksItem::eTypeDb,
      IWksItem::eTypeLostFound, IWksItem::eTypeTwoNav, IWksItem::eTypeSlf, IWksItem::eTypeFit,
      IWksItem::eTypeTcx,       IWksItem::eTypeSml,    IWksItem::eTypeLog, IWksItem::eTypeQlb,
  };

  QSqlQuery query(db);
  // do it backward as the lower type numbers are in both enumerations
  for (int typeOld = 11; typeOld >= 0; typeOld--) {
    query.prepare("UPDATE workspace SET type=:type_new WHERE type=:type_old;");
    query.bindValue(":type_old", typeOld);
    query.bindValue(":type_new", newTypes[typeOld]);
    QUERY_EXEC();
  }
}

void CGisListWks::setExternalMenu(QMenu* project) {
  menuNone = project;
  connect(CMainWindow::self().findChild<QAction*>("actionAddEmptyProject"), &QAction::triggered, this,
          &CGisListWks::slotAddEmptyProject);
  connect(CMainWindow::self().findChild<QAction*>("actionCloseAllProjects"), &QAction::triggered, this,
          &CGisListWks::slotCloseAllProjects);
  connect(CMainWindow::self().findChild<QAction*>("actionGeoSearch"), &QAction::triggered, this,
          &CGisListWks::slotGeoSearch);
}

QAction* CGisListWks::addSortAction(const char* id, QObject* parent, QActionGroup* actionGroup, const QString& icon,
                                    const QString& text, IGisProject::sorting_folder_e mode, category_e category) {
  QAction* action = new QAction(QIcon(icon), text, parent);
  action->setObjectName(QString::fromLatin1(id));
  action->setCheckable(true);
  QWidget::addAction(action);

  connect(action, &QAction::toggled, this, [this, mode](bool checked) { slotSetSortMode(mode, checked); });

  actionGroup->addAction(action);
  tagCategory(action, category);

  return action;
}

QString CGisListWks::categoryName(category_e category) const {
  switch (category) {
    case eCategoryProject:
      return tr("Workspace: Project");
    case eCategoryItem:
      return tr("Workspace: Item");
    case eCategoryTrack:
      return tr("Workspace: Track");
    case eCategoryWaypoint:
      return tr("Workspace: Waypoint");
    case eCategoryRoute:
      return tr("Workspace: Route");
    case eCategoryArea:
      return tr("Workspace: Area");
  }
  return QString();
}

void CGisListWks::tagCategory(QAction* action, category_e category) {
  action->setProperty("shortcutCategory", categoryName(category));
  categoryActions[category] << action;
}

QList<QAction*> CGisListWks::shortcutActions() const { return actions(); }

/** @return true if @p target is a project or an item on a device; only the device itself takes a drop */
static bool isOnDevice(const QTreeWidgetItem* target) {
  const IWksItem* item = dynamic_cast<const IWksItem*>(target);
  return item != nullptr && dynamic_cast<const IDevice*>(target) == nullptr && item->isOnDevice();
}

void CGisListWks::dragMoveEvent(QDragMoveEvent* e) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  setDragDropMode(QAbstractItemView::DragDrop);

  QTreeWidgetItem* item1 = currentItem();
  QTreeWidgetItem* item2 = itemAt(e->position().toPoint());

  if (isOnDevice(item2)) {
    e->setDropAction(Qt::IgnoreAction);
    QTreeWidget::dragMoveEvent(e);
    return;
  }

  // changing the item order is only valid for single selected items
  if (selectedItems().count() == 1) {
    /*
        What's happening here?

        1) Cast current item and item under cursor to GIS item type
        2) If type matches for both test for common parent
        2.1) common parent->  move
        2.1) different parent -> copy
        3) go on with dragMoveEvent();

     */
    CGisItemTrk* trk1 = dynamic_cast<CGisItemTrk*>(item1);
    CGisItemTrk* trk2 = dynamic_cast<CGisItemTrk*>(item2);

    if (trk1 && trk2) {
      e->setDropAction(trk1->parent() == trk2->parent() ? Qt::IgnoreAction : Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }

    CGisItemWpt* wpt1 = dynamic_cast<CGisItemWpt*>(item1);
    CGisItemWpt* wpt2 = dynamic_cast<CGisItemWpt*>(item2);

    if (wpt1 && wpt2) {
      e->setDropAction(wpt1->parent() == wpt2->parent() ? Qt::IgnoreAction : Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }

    CGisItemRte* rte1 = dynamic_cast<CGisItemRte*>(item1);
    CGisItemRte* rte2 = dynamic_cast<CGisItemRte*>(item2);

    if (rte1 && rte2) {
      e->setDropAction(rte1->parent() == rte2->parent() ? Qt::IgnoreAction : Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }

    CGisItemOvlArea* area1 = dynamic_cast<CGisItemOvlArea*>(item1);
    CGisItemOvlArea* area2 = dynamic_cast<CGisItemOvlArea*>(item2);

    if (area1 && area2) {
      e->setDropAction(area1->parent() == area2->parent() ? Qt::IgnoreAction : Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }

    /*
        Never move/copy projects on devices. Data has to be removed or changed
        to store a project and it's items on a device. Moving it back to the
        workspace would conflict with the original project. To much hassle to
        resolve this properly.
     */
    IGisProject* proj1 = dynamic_cast<IGisProject*>(item1);
    if (proj1 && proj1->isOnDevice()) {
      e->setDropAction(Qt::IgnoreAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }
  }

  /*
      Test for other project, to change project order. But if other project
      is on a device block the request. A project has to be copied to the
      device via it's device item.
   */
  IGisProject* proj2 = dynamic_cast<IGisProject*>(item2);
  if (proj2) {
    IGisProject* proj1 = dynamic_cast<IGisProject*>(item1);
    if (proj1) {
      setDragDropMode(QAbstractItemView::InternalMove);
      e->setDropAction(proj2->isOnDevice() ? Qt::IgnoreAction : Qt::MoveAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }

    IGisItem* gisItem1 = dynamic_cast<IGisItem*>(item1);
    if (gisItem1) {
      e->setDropAction(Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }
  }

  /*
      Test for device as drop target. A device will copy the project into
      it's own supported format.
   */
  IDevice* device = dynamic_cast<IDevice*>(item2);
  if (device) {
    IGisProject* proj1 = dynamic_cast<IGisProject*>(item1);
    if (proj1 && !proj1->isOnDevice()) {
      e->setDropAction(Qt::CopyAction);
      QTreeWidget::dragMoveEvent(e);
      return;
    }
  }

  e->setDropAction(Qt::IgnoreAction);
  QTreeWidget::dragMoveEvent(e);
}

void CGisListWks::dropEvent(QDropEvent* e) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  const QList<QTreeWidgetItem*>& items = selectedItems();
  if (items.isEmpty() || isOnDevice(itemAt(e->position().toPoint()))) {
    return;
  }

  CSelectCopyAction::result_e lastResult = CSelectCopyAction::eResultNone;

  // go on with item insertion
  /*
      What's happening here?

      for single selected items do:
      1) Test if item will be inserted above ore below item under cursor.
      2) Cast current item and item under cursor to GIS item type
      3) If type matches for both test for common parent
      3.1) common parent-> go on with default drop event
      3.1) different parent -> create a copy and insert it index
      4) signal change of project

      for single and multiple selected items, do:
      5) Test if item under cursor is a project
      6) If project and project is not item's project create a copy

   */
  if (items.size() == 1) {
    // calc. index offset (below/above item)
    QRect r = visualItemRect(itemAt(e->position().toPoint()));
    int y1 = r.top() + r.height() / 2;
    int y2 = e->position().toPoint().y();
    int off = y2 > y1 ? 1 : 0;

    IGisProject* prj1 = dynamic_cast<IGisProject*>(currentItem());
    IGisProject* prj2 = dynamic_cast<IGisProject*>(itemAt(e->position().toPoint()));
    if (prj1 && prj2) {
      prj2->setFlags(prj2->flags() & ~Qt::ItemIsDropEnabled);
      QTreeWidget::dropEvent(e);
      prj2->setFlags(prj2->flags() | Qt::ItemIsDropEnabled);
      emit sigChanged();
      return;
    }

    CGisItemWpt* wpt1 = dynamic_cast<CGisItemWpt*>(currentItem());
    CGisItemWpt* wpt2 = dynamic_cast<CGisItemWpt*>(itemAt(e->position().toPoint()));

    if (wpt1 && wpt2) {
      if (wpt1->parent() == wpt2->parent()) {
        QTreeWidget::dropEvent(e);
      } else {
        IGisProject* project = dynamic_cast<IGisProject*>(wpt2->parent());
        if (project) {
          project->insertCopyOfItem(wpt1, off, lastResult);
        }
      }
      emit sigChanged();
      return;
    }

    CGisItemTrk* trk1 = dynamic_cast<CGisItemTrk*>(currentItem());
    CGisItemTrk* trk2 = dynamic_cast<CGisItemTrk*>(itemAt(e->position().toPoint()));

    if (trk1 && trk2) {
      if (trk1->parent() == trk2->parent()) {
        QTreeWidget::dropEvent(e);
      } else {
        IGisProject* project = dynamic_cast<IGisProject*>(trk2->parent());
        if (project) {
          project->insertCopyOfItem(trk1, off, lastResult);
        }
      }
      emit sigChanged();
      return;
    }

    CGisItemRte* rte1 = dynamic_cast<CGisItemRte*>(currentItem());
    CGisItemRte* rte2 = dynamic_cast<CGisItemRte*>(itemAt(e->position().toPoint()));

    if (rte1 && rte2) {
      if (rte1->parent() == rte2->parent()) {
        QTreeWidget::dropEvent(e);
      } else {
        IGisProject* project = dynamic_cast<IGisProject*>(rte2->parent());
        if (project) {
          project->insertCopyOfItem(rte1, off, lastResult);
        }
      }
      emit sigChanged();
      return;
    }

    CGisItemOvlArea* area1 = dynamic_cast<CGisItemOvlArea*>(currentItem());
    CGisItemOvlArea* area2 = dynamic_cast<CGisItemOvlArea*>(itemAt(e->position().toPoint()));

    if (area1 && area2) {
      if (area1->parent() == area2->parent()) {
        QTreeWidget::dropEvent(e);
      } else {
        IGisProject* project = dynamic_cast<IGisProject*>(area2->parent());
        if (project) {
          project->insertCopyOfItem(area1, off, lastResult);
        }
      }
      emit sigChanged();
      return;
    }
  }

  // check if item at position is a project and insert a copy of all selected items
  IGisProject* project = dynamic_cast<IGisProject*>(itemAt(e->position().toPoint()));
  if (project) {
    project->blockUpdateItems(true);

    int cnt = 1;
    int N = items.size();
    PROGRESS_SETUP(tr("Drop items..."), 0, N, this);

    for (QTreeWidgetItem* item : items) {
      PROGRESS(cnt++, break);

      IGisItem* gisItem = dynamic_cast<IGisItem*>(item);
      if (gisItem) {
        project->insertCopyOfItem(gisItem, NOIDX, lastResult);
      }
    }

    project->blockUpdateItems(false);
  }

  IDevice* device = dynamic_cast<IDevice*>(itemAt(e->position().toPoint()));
  if (device) {
    const QList<QTreeWidgetItem*>& items = selectedItems();
    for (QTreeWidgetItem* item : items) {
      IGisProject* project = dynamic_cast<IGisProject*>(item);
      if (project == nullptr) {
        continue;
      }
      syncPrjToDevices(project, {device->getKey()});
    }
  }

  emit sigChanged();
}

void CGisListWks::scrollTo(const QModelIndex& index, ScrollHint hint) {
  QTreeView::scrollTo(index, hint);
  horizontalScrollBar()->setValue(0);
}

void CGisListWks::addProject(IGisProject* proj) {
  if (!proj->isValid()) {
    return;
  }

  addTopLevelItem(proj);

  // move project up the list until there a re only projects, no devices
  int newIdx = NOIDX;
  const int myIdx = topLevelItemCount() - 1;
  for (int i = myIdx - 1; i >= 0; i--) {
    IDevice* device = dynamic_cast<IDevice*>(topLevelItem(i));
    if (nullptr == device) {
      break;
    }

    newIdx = i;
  }

  if (newIdx != NOIDX) {
    takeTopLevelItem(myIdx);
    insertTopLevelItem(newIdx, proj);
  }
}

void CGisListWks::removeDevice(const QString& key) {
  for (int i = 0; i < topLevelItemCount(); i++) {
    IDevice* device = dynamic_cast<IDevice*>(topLevelItem(i));
    if (device && device->getKey() == key) {
      if (!device->stopLoading()) {
        QTimer::singleShot(1000, this, [this, key]() { removeDevice(key); });
        return;
      }

      CGisListWksEditLock lock(true, IGisItem::mutexItems);
      delete device;
      emit sigChanged();
      return;
    }
  }
}

IGisProject* CGisListWks::getDuplicateProject(IGisProject* project) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  QString key = project->getKey();

  for (int i = 0; i < topLevelItemCount(); i++) {
    IGisProject* item = dynamic_cast<IGisProject*>(topLevelItem(i));
    if (item && item->getKey() == key && item != project) {
      return item;
    }
  }
  return nullptr;
}

IGisProject* CGisListWks::getProjectByKey(const QString& key) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  for (int i = 0; i < topLevelItemCount(); i++) {
    IGisProject* item = dynamic_cast<IGisProject*>(topLevelItem(i));
    if (item && item->getKey() == key) {
      return item;
    }
  }
  return nullptr;
}

CDBProject* CGisListWks::getProjectById(quint64 id, const QString& db) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  for (int i = 0; i < topLevelItemCount(); i++) {
    CDBProject* item = dynamic_cast<CDBProject*>(topLevelItem(i));
    if (item && item->getId() == id && item->getDBName() == db) {
      return item;
    }
  }
  return nullptr;
}

void CGisListWks::slotSaveWorkspace() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  if (!saveOnExit) {
    return;
  }

  qDebug() << "slotSaveWorkspace()";

  // No progress dialog and no other event loop spinning in here: this runs from
  // QApplication::aboutToQuit, where processEvents() delivers a still queued quit event and
  // re-enters QCoreApplication::exit().
  db.transaction();

  QSqlQuery query(db);
  QUERY_RUN("DELETE FROM workspace", db.rollback(); return)

  bool complete = true;
  const int total = topLevelItemCount();
  for (int i = 0; i < total; i++) {
    IGisProject* project = dynamic_cast<IGisProject*>(topLevelItem(i));
    if (nullptr == project) {
      continue;
    }

    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_2);
    stream.setByteOrder(QDataStream::LittleEndian);

    project->IGisProject::operator>>(stream);
    if (project->getName() == "") {
      continue;
    }

    query.prepare(
        "INSERT INTO workspace (type, keyqms, name, changed, visible, data) VALUES (:type, :keyqms, :name, :changed, "
        ":visible, :data)");
    query.bindValue(":type", project->getType());
    query.bindValue(":keyqms", project->getKey());
    query.bindValue(":name", project->getName());
    query.bindValue(":changed", project->isChanged());
    query.bindValue(":visible", project->isVisible());
    query.bindValue(":data", data);
    QUERY_EXEC(complete = false; continue);
  }

  query.prepare("UPDATE userfocus set focus=:focus");
  query.bindValue(":focus", IGisProject::getUserFocus());
  QUERY_EXEC();

  // The delete and the re-insert must land together, else an abort leaves the workspace empty.
  // A rollback keeps the previously saved workspace, which beats storing an incomplete one.
  if (!complete) {
    qWarning() << "Workspace incompletely written. Keeping the previously saved one.";
    db.rollback();
  } else if (!db.commit()) {
    qWarning() << "Failed to commit workspace:" << db.lastError();
    db.rollback();
  }

  if (saveEvery) {
    QTimer::singleShot(saveEvery * 60000, this, &CGisListWks::slotSaveWorkspace);
  }
}

void CGisListWks::slotLoadWorkspace() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);
  const auto markLoaded = qScopeGuard([this]() { workspaceLoaded = true; });

  QSqlQuery query(db);

  QUERY_RUN("SELECT type, keyqms, name, changed, visible, data FROM workspace", return)

  while (query.next()) {
    int type = query.value(0).toInt();
    QString name = query.value(2).toString();
    bool changed = query.value(3).toBool();
    bool visible = query.value(4).toBool();
    QByteArray data = query.value(5).toByteArray();

    QDataStream stream(&data, QIODevice::ReadOnly);
    stream.setVersion(QDataStream::Qt_5_2);
    stream.setByteOrder(QDataStream::LittleEndian);

    IGisProject* project = nullptr;
    switch (type) {
      case IGisProject::eTypeQms: {
        project = new CQmsProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeQlb: {
        project = new CQlbProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeGpx: {
        project = new CGpxProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeDb: {
        CDBProject* dbProject;
        project = dbProject = new CDBProject(IGisProject::eTypeDb, this);
        project->setVisibility(visible);

        project->IGisProject::operator<<(stream);

        if (!project->isValid()) {
          project->destroyLater();
          project = nullptr;
        } else {
          dbProject->postStatus(false);
        }
        break;
      }

      case IGisProject::eTypeSlf: {
        project = new CSlfProject(name, false);
        project->setVisibility(visible);
        *project << stream;

        // the CSlfProject does not - as the other C*Project - register itself in the list
        // of currently opened projects. This is done manually here.
        addProject(project);
        break;
      }

      case IGisProject::eTypeFit: {
        project = new CFit2Project(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeTcx: {
        project = new CTcxProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeSml: {
        project = new CSmlProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }

      case IGisProject::eTypeLog: {
        project = new CSmlProject(name, this);
        project->setVisibility(visible);
        *project << stream;
        break;
      }
    }

    if (nullptr != project) {
      // Hiding the individual projects from the map (1a, 1b, 1c) could be done here within a single statement,
      // but this results in a visible `the checkbox is being unchecked`, especially in case the project
      // is large and takes some time to load.
      // When done directly after construction there is no `blinking` of the check mark
      if (changed) {
        project->setChanged();
      }
    }
  }

  slotGeoSearch(static_cast<QAction*>(CMainWindow::self().findChild<QAction*>("actionGeoSearch"))->isChecked());

  for (const QString& filename : qlOpts->arguments) {
    CGisWorkspace::self().loadGisProject(filename);
  }

  QUERY_RUN("SELECT focus FROM userfocus", );
  if (query.next()) {
    QString key = query.value(0).toString();
    IGisProject* project = getProjectByKey(key);
    if (project != nullptr) {
      project->gainUserFocus(true);
    }
  }

  emit sigChanged();
}

void CGisListWks::showMenuProjectWks(const QPoint& p) {
  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionCopyItem);
  menu.addAction(actionShowOnMap);
  menu.addAction(actionHideFrMap);
  menu.addSeparator();
  menu.addAction(actionSortByTime);
  menu.addAction(actionSortByName);
  menu.addAction(actionSortByRating);
  menu.addAction(actionFilterProject);
  menu.addSeparator();
  menu.addAction(actionAutoSave);
  menu.addAction(actionUserFocusPrj);
  menu.addSeparator();
  menu.addAction(actionSave);
  menu.addAction(actionSaveAs);
  menu.addAction(actionSaveAsStrict);
  menu.addSeparator();
  menu.addAction(actionSyncWksDev);
  menu.addAction(actionAutoSyncToDev);
  menu.addAction(actionSyncDB);
  menu.addSeparator();
  menu.addAction(actionCloseProj);
  menu.exec(p);
}

void CGisListWks::showMenuProjectDev(const QPoint& p) {
  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionCopyItem);
  menu.addAction(actionShowOnMap);
  menu.addAction(actionHideFrMap);
  menu.addSeparator();
  menu.addAction(actionSyncDevWks);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

void CGisListWks::showMenuProjectTrash(const QPoint& p) {
  QMenu menu(this);
  menu.addAction(actionSaveAs);
  menu.addAction(actionSaveAsStrict);
  menu.addAction(actionCloseProj);
  menu.exec(p);
}

void CGisListWks::showMenuItemTrk(const QPoint& p, const IGisItem::key_t& key, bool isOnDevice) {
  CGisWorkspace::self().slotWksItemSelectionReset();

  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionTagItem);
  menu.addAction(actionCopyItem);
  menu.addSeparator();
  menu.addAction(actionFocusTrk);
  menu.addAction(actionRangeTrk);
  menu.addAction(actionEditTrk);
  menu.addAction(actionReverseTrk);
  menu.addAction(actionCombineTrk);
  menu.addMenu(CActivityTrk::getMenu(key, &menu))->setDisabled(isOnDevice);
  menu.addMenu(IGisItem::getColorMenu(tr("Set Track Color"), this, SLOT(slotColorTrk()), &menu))
      ->setDisabled(isOnDevice);
  menu.addAction(actionEleWptTrk);
  menu.addAction(actionCopyTrkWithWpt);
  menu.addAction(actionToRoute);
  menu.addAction(actionToArea);
  menu.addAction(actionNogoTrk);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

void CGisListWks::showMenuItemWpt(const QPoint& p, CGisItemWpt* wpt) {
  CGisWorkspace::self().slotWksItemSelectionReset();

  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionTagItem);
  menu.addAction(actionCopyItem);
  menu.addSeparator();
  menu.addAction(actionBubbleWpt);
  menu.addAction(actionMoveWpt);
  menu.addAction(actionProjWpt);
  menu.addAction(actionEleWptTrk);
  menu.addSeparator();
  menu.addAction(actionEditRadiusWpt);
  menu.addAction(actionDelRadiusWpt);
  menu.addAction(actionNogoArea);
  menu.addSeparator();
  menu.addMenu(CGeoSearchWeb::self().getMenu(wpt->getPosition(), &menu));
  menu.addAction(actionCopyCoordWpt);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

void CGisListWks::showMenuItemRte(const QPoint& p) {
  CGisWorkspace::self().slotWksItemSelectionReset();

  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionTagItem);
  menu.addAction(actionCopyItem);
  menu.addSeparator();
  menu.addAction(actionFocusRte);
  menu.addAction(actionCalcRte);
  menu.addAction(actionResetRte);
  menu.addAction(actionEditRte);
  menu.addAction(actionReverseRte);
  menu.addAction(actionRte2Trk);
  menu.addAction(actionNogoTrk);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

void CGisListWks::showMenuItemOvl(const QPoint& p) {
  CGisWorkspace::self().slotWksItemSelectionReset();

  QMenu menu(this);
  menu.addAction(actionEditDetails);
  menu.addAction(actionTagItem);
  menu.addAction(actionCopyItem);
  menu.addSeparator();
  menu.addAction(actionEditArea);
  menu.addAction(actionNogoArea);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

void CGisListWks::showMenuItem(const QPoint& p, const QList<IGisItem::key_t>& keysTrks,
                               const QList<IGisItem::key_t>& keysWpts, bool hasItemOnDevice) {
  CGisWorkspace::self().slotWksItemSelectionReset();
  QAction* action;

  QMenu menu(this);
  menu.addAction(actionTagItem);
  menu.addAction(actionCopyItem);
  menu.addSection(tr("Waypoints"));
  menu.addAction(actionRteFromWpt);
  menu.addAction(actionEditPrxWpt);
  menu.addAction(actionChangeIconWpt);
  menu.addSection(tr("Wayp. & Tracks"));
  menu.addAction(actionEleWptTrk);
  menu.addSection(tr("Tracks"));
  menu.addAction(actionCombineTrk);
  action = menu.addMenu(CActivityTrk::getMenu(keysTrks, &menu));
  action->setEnabled(!keysTrks.isEmpty() && !hasItemOnDevice);
  action = menu.addMenu(IGisItem::getColorMenu(tr("Set Track Color"), this, SLOT(slotColorTrk()), &menu));
  action->setEnabled(!keysTrks.isEmpty() && !hasItemOnDevice);
  menu.addSeparator();
  menu.addAction(actionDelete);
  menu.exec(p);
}

QList<QTreeWidgetItem*> CGisListWks::actionItems() const {
  QList<QTreeWidgetItem*> items = selectedItems();
  if (menuScope != eMenuScopeAll) {
    const bool onProjects = menuScope == eMenuScopeProjects;
    items.removeIf(
        [onProjects](QTreeWidgetItem* item) { return (dynamic_cast<IGisProject*>(item) != nullptr) != onProjects; });
  }
  return items;
}

CGisListWks::selection_e CGisListWks::selectionType() const {
  const QList<QTreeWidgetItem*>& items = actionItems();
  if (items.isEmpty()) {
    return eSelectionNone;
  }

  qsizetype numProjects = 0;
  for (QTreeWidgetItem* item : items) {
    if (dynamic_cast<IGisProject*>(item) != nullptr) {
      numProjects++;
    }
  }

  if (numProjects == 0) {
    return eSelectionItems;
  }

  return numProjects == items.count() ? eSelectionProjects : eSelectionMixed;
}

QTreeWidgetItem* CGisListWks::singleSelectedItem() const {
  const QList<QTreeWidgetItem*>& items = actionItems();
  return items.count() == 1 ? items.first() : nullptr;
}

bool CGisListWks::hasSelectedItemOnDevice() const {
  const QList<QTreeWidgetItem*>& items = actionItems();
  for (QTreeWidgetItem* item : items) {
    IGisItem* gisItem = dynamic_cast<IGisItem*>(item);
    if (gisItem != nullptr && gisItem->isOnDevice()) {
      return true;
    }
  }
  return false;
}

void CGisListWks::enableActionsOnly(const std::initializer_list<QAction*>& enabled) {
  const QList<QAction*>& allActions = actions();
  for (QAction* action : allActions) {
    action->setEnabled(false);
  }

  for (QAction* action : enabled) {
    action->setEnabled(true);
  }
}

void CGisListWks::disableActionsOutside(const std::initializer_list<category_e>& categories) {
  QSet<category_e> keep(categories);
  keep << eCategoryProject;

  for (auto it = categoryActions.constBegin(); it != categoryActions.constEnd(); ++it) {
    if (keep.contains(it.key())) {
      continue;
    }

    const QList<QAction*>& actionsOfCategory = it.value();
    for (QAction* action : actionsOfCategory) {
      action->setEnabled(false);
    }
  }
}

QList<QAction*> CGisListWks::projectActions() const { return categoryActions.value(eCategoryProject); }

QList<IGisProject*> CGisListWks::targetProjects() const {
  QList<IGisProject*> projects;

  const QList<QTreeWidgetItem*>& items = actionItems();
  for (QTreeWidgetItem* item : items) {
    IGisProject* project = dynamic_cast<IGisProject*>(item);
    if (project == nullptr) {
      IGisItem* gisItem = dynamic_cast<IGisItem*>(item);
      if (gisItem != nullptr) {
        project = gisItem->getParentProject();
      }
    }

    if (project != nullptr && !projects.contains(project)) {
      projects << project;
    }
  }

  return projects;
}

IGisProject* CGisListWks::singleTargetProject() const {
  const QList<IGisProject*>& projects = targetProjects();
  return projects.count() == 1 ? projects.first() : nullptr;
}

CGisListWks::menu_e CGisListWks::updateProjectActions(const QList<IGisProject*>& projects) {
  const QList<QAction*>& projectOnly = projectActions();
  for (QAction* action : projectOnly) {
    action->setEnabled(false);
  }

  if (projects.isEmpty()) {
    return eMenuNone;
  }

  // check whether all projects are checked or unchecked...
  bool allChecked = true;
  bool allUnchecked = true;
  bool allCantSave = true;
  bool allOnDevice = true;
  bool anyLostFound = false;

  for (IGisProject* project : projects) {
    // as soon as we find an unchecked element, not all elements are checked (and vice versa)
    if (project->isVisible() == false) {
      allChecked = false;
    } else {
      allUnchecked = false;
    }

    if (project->canSave()) {
      allCantSave = false;
    }

    if (!project->isOnDevice()) {
      allOnDevice = false;
    }

    if (project->getType() == IGisProject::eTypeLostFound) {
      anyLostFound = true;
    }
  }

  // a context menu on several entries takes the clicked project's menu, never the trash menu
  IGisProject* clicked = dynamic_cast<IGisProject*>(currentItem());
  const bool menuOnSeveral = menuScope == eMenuScopeProjects && selectedItems().count() > 1 && clicked != nullptr;
  if (menuOnSeveral) {
    anyLostFound = false;
    allOnDevice = clicked->isOnDevice();
  }

  if (anyLostFound) {
    actionSaveAs->setEnabled(true);
    actionSaveAsStrict->setEnabled(true);
    actionCloseProj->setEnabled(true);
    return eMenuProjectTrash;
  }

  // ...and disable entries without any effect
  actionShowOnMap->setEnabled(!allChecked);
  actionHideFrMap->setEnabled(!allUnchecked);

  if (allOnDevice) {
    actionSyncDevWks->setEnabled(projects.count() == 1);
    return eMenuProjectDev;
  }

  IGisProject* firstProject = projects.first();
  actionSave->setEnabled(!allCantSave);
  actionSaveAs->setEnabled(true);
  actionSaveAsStrict->setEnabled(true);
  actionSyncDB->setEnabled(firstProject->getType() == IGisProject::eTypeDb);

  if (projects.count() > 1 || menuOnSeveral) {
    // a state toggle needs one project to read the state from
    actionSyncWksDev->setEnabled(IDevice::count());
    actionCloseProj->setEnabled(true);
    actionAutoSyncToDev->setVisible(false);
    actionAutoSave->setVisible(false);
    actionUserFocusPrj->setVisible(false);
    return eMenuProjectWks;
  }

  bool autoSyncToDev = firstProject->isAutoSyncToDev();
  actionAutoSyncToDev->setEnabled(hasDeviceSupport());
  actionAutoSyncToDev->setChecked(autoSyncToDev);
  actionAutoSyncToDev->setIcon(autoSyncToDev ? QIcon("://icons/DeviceSync.svgt") : QIcon("://icons/DeviceNoSync.svgt"));

  actionSyncWksDev->setEnabled(IDevice::count() && !autoSyncToDev);
  actionCloseProj->setEnabled(!autoSyncToDev);

  const QList<QAction*>& sortActions = actionGroupSort->actions();
  for (QAction* action : sortActions) {
    action->setEnabled(true);
  }

  blockSorting = true;
  switch (firstProject->getSortingFolder()) {
    case IGisProject::eSortFolderName:
      actionSortByName->setChecked(true);
      break;

    case IGisProject::eSortFolderTime:
      actionSortByTime->setChecked(true);
      break;

    case IGisProject::eSortFolderRating:
      actionSortByRating->setChecked(true);
      break;
  }
  blockSorting = false;

  actionFilterProject->setEnabled(true);
  actionFilterProject->setChecked(firstProject->getProjectFilterItem() != nullptr);

  bool isAutoSave = firstProject->isAutoSave();
  actionAutoSave->setEnabled(firstProject->canSave());
  actionAutoSave->setChecked(isAutoSave);
  actionAutoSave->setIcon(isAutoSave ? QIcon("://icons/AutoSaveA.svgt") : QIcon("://icons/AutoSaveNoA.svgt"));

  bool hasUserFocus = firstProject->hasUserFocus();
  actionUserFocusPrj->setEnabled(true);
  actionUserFocusPrj->setChecked(hasUserFocus);
  actionUserFocusPrj->setIcon(hasUserFocus ? QIcon("://icons/Focus.svgt") : QIcon("://icons/UnFocus.svgt"));

  return eMenuProjectWks;
}

CGisListWks::menu_e CGisListWks::updateActionState() {
  const QList<QAction*>& allActions = actions();
  for (QAction* action : allActions) {
    action->setVisible(true);
    action->setEnabled(true);
  }

  // a selection mixing projects and items has no common operation
  const selection_e selection = selectionType();
  if (selection == eSelectionNone || selection == eSelectionMixed) {
    enableActionsOnly({});
    return eMenuNone;
  }

  const menu_e projectMenu = updateProjectActions(targetProjects());

  if (selection == eSelectionProjects) {
    disableActionsOutside({});

    if (projectMenu != eMenuProjectTrash) {
      actionEditDetails->setEnabled(singleSelectedItem() != nullptr);
      actionCopyItem->setEnabled(true);
      actionDelete->setEnabled(projectMenu == eMenuProjectDev);
    }

    return projectMenu;
  }

  const QList<QTreeWidgetItem*>& items = actionItems();
  // a context menu counts the whole selection, also the entries of the other kind
  if (selectedItems().count() > 1) {
    disableActionsOutside({eCategoryItem});
    actionEditDetails->setEnabled(false);
    actionNogoTrk->setEnabled(false);
    actionNogoArea->setEnabled(false);

    const QList<IGisItem::key_t>& keysTrk = selectedItems2Keys<CGisItemTrk>();
    const QList<IGisItem::key_t>& keysWpt = selectedItems2Keys<CGisItemWpt>();

    bool hasWpts = !keysWpt.isEmpty();
    bool hasTrks = !keysTrk.isEmpty();

    bool hasItemOnDevice = hasSelectedItemOnDevice();

    actionRteFromWpt->setEnabled(keysWpt.count() > 1);
    actionEditPrxWpt->setEnabled(hasWpts && !hasItemOnDevice);
    actionChangeIconWpt->setEnabled(hasWpts && !hasItemOnDevice);
    actionCombineTrk->setEnabled(keysTrk.count() > 1);
    actionEleWptTrk->setEnabled((hasWpts | hasTrks) && !hasItemOnDevice);
    actionTagItem->setDisabled(hasItemOnDevice);
    actionDelete->setDisabled(hasItemOnDevice);
    return eMenuItemMulti;
  }

  IGisItem* gisItem = dynamic_cast<IGisItem*>(items.first());
  if (nullptr != gisItem) {
    bool isOnDevice = gisItem->isOnDevice();
    IGisProject* parentProject = gisItem->getParentProject();
    bool isProjectVisible = parentProject == nullptr ? false : parentProject->isVisible();

    actionEditDetails->setDisabled(isOnDevice);
    actionTagItem->setDisabled(isOnDevice);
    actionEleWptTrk->setDisabled(isOnDevice);
    actionDelete->setDisabled(isOnDevice);

    switch (gisItem->type()) {
      case IGisItem::eTypeTrk: {
        CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(gisItem);
        if (trk == nullptr) {
          break;
        }

        disableActionsOutside({eCategoryItem, eCategoryTrack});
        actionNogoArea->setEnabled(false);

        if (parentProject != nullptr) {
          actionCombineTrk->setEnabled(parentProject->getItemCountByType(IGisItem::eTypeTrk) > 1);
        } else {
          actionCombineTrk->setEnabled(false);
        }
        actionRangeTrk->setEnabled(isProjectVisible && !isOnDevice);
        actionReverseTrk->setDisabled(isOnDevice);
        actionEditTrk->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoTrk->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoTrk->setChecked(gisItem->isNogo());
        actionCopyTrkWithWpt->setEnabled(trk->getNumberOfAttachedWpt() != 0);
        actionFocusTrk->setChecked(gisItem->hasUserFocus());
        actionFocusTrk->setEnabled(isProjectVisible);
        return eMenuItemTrk;
      }

      case IGisItem::eTypeWpt: {
        CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(gisItem);
        if (wpt == nullptr) {
          break;
        }

        disableActionsOutside({eCategoryItem, eCategoryWaypoint});
        actionNogoTrk->setEnabled(false);
        actionRteFromWpt->setEnabled(false);

        actionBubbleWpt->setChecked(wpt->hasBubble());
        actionBubbleWpt->setEnabled(isProjectVisible && !isOnDevice);
        actionEditRadiusWpt->setEnabled(isProjectVisible && !isOnDevice);
        bool radius = wpt->hasRadius();
        actionDelRadiusWpt->setEnabled(isProjectVisible && radius && !isOnDevice);
        actionNogoArea->setEnabled(isProjectVisible && radius && !isOnDevice);
        actionNogoArea->setChecked(radius && wpt->isNogo());
        actionMoveWpt->setEnabled(isProjectVisible && !isOnDevice);
        actionProjWpt->setDisabled(isOnDevice);
        return eMenuItemWpt;
      }

      case IGisItem::eTypeRte: {
        CGisItemRte* rte = dynamic_cast<CGisItemRte*>(gisItem);
        if (rte == nullptr) {
          break;
        }

        disableActionsOutside({eCategoryItem, eCategoryRoute});
        actionNogoArea->setEnabled(false);
        actionEleWptTrk->setEnabled(false);

        actionFocusRte->setChecked(rte->hasUserFocus());
        actionFocusRte->setEnabled(isProjectVisible && rte->isCalculated());
        actionCalcRte->setEnabled(isProjectVisible && !isOnDevice);
        actionEditRte->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoTrk->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoTrk->setChecked(gisItem->isNogo());
        actionResetRte->setEnabled(isProjectVisible && !isOnDevice);
        actionReverseRte->setDisabled(isOnDevice);
        return eMenuItemRte;
      }

      case IGisItem::eTypeOvl:
        disableActionsOutside({eCategoryItem, eCategoryArea});
        actionNogoTrk->setEnabled(false);
        actionEleWptTrk->setEnabled(false);

        actionEditArea->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoArea->setEnabled(isProjectVisible && !isOnDevice);
        actionNogoArea->setChecked(gisItem->isNogo());
        return eMenuItemOvl;
    }
  }

  enableActionsOnly({});
  return eMenuNone;
}

void CGisListWks::scheduleActionStateUpdate() { timerActionState->start(); }

void CGisListWks::slotContextMenu(const QPoint& point) {
  const QPoint p = mapToGlobal(point);

  // the menu applies to the selected items of the clicked item's kind, shortcuts to the whole selection
  if (currentItem() != nullptr) {
    menuScope = dynamic_cast<IGisProject*>(currentItem()) != nullptr ? eMenuScopeProjects : eMenuScopeItems;
  }
  const auto restoreScope = qScopeGuard([this]() {
    menuScope = eMenuScopeAll;
    scheduleActionStateUpdate();
  });

  switch (updateActionState()) {
    case eMenuNone:
      if (selectedItems().isEmpty() && menuNone != nullptr) {
        menuNone->exec(p);
      }
      break;

    case eMenuProjectWks:
      showMenuProjectWks(p);
      break;

    case eMenuProjectDev:
      showMenuProjectDev(p);
      break;

    case eMenuProjectTrash:
      showMenuProjectTrash(p);
      break;

    case eMenuItemTrk: {
      CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
      if (trk != nullptr) {
        showMenuItemTrk(p, trk->getKey(), trk->isOnDevice());
      }
      break;
    }

    case eMenuItemWpt: {
      CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
      if (wpt != nullptr) {
        showMenuItemWpt(p, wpt);
      }
      break;
    }

    case eMenuItemRte:
      showMenuItemRte(p);
      break;

    case eMenuItemOvl:
      showMenuItemOvl(p);
      break;

    case eMenuItemMulti:
      showMenuItem(p, selectedItems2Keys<CGisItemTrk>(), selectedItems2Keys<CGisItemWpt>(), hasSelectedItemOnDevice());
      break;
  }
}

void CGisListWks::setVisibilityOnMap(bool visible) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);
  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* project : projects) {
    project->setVisibility(visible);
  }
  emit sigChanged();
}

void CGisListWks::slotShowOnMap() { setVisibilityOnMap(true); }

void CGisListWks::slotHideFrMap() { setVisibilityOnMap(false); }

static void closeProjects(const QList<IGisProject*>& projects) {
  for (IGisProject* project : projects) {
    if (project->isAutoSyncToDev()) {
      continue;
    }

    if (project->askBeforClose()) {
      break;
    }

    if (IGisProject::eTypeGeoSearch == project->getType()) {
      CMainWindow::self().findChild<QAction*>("actionGeoSearch")->setChecked(false);
    }
    project->destroyLater();
  }
}

void CGisListWks::slotCloseProject() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  closeProjects(targetProjects());
  emit sigChanged();
}

void CGisListWks::slotCloseAllProjects() {
  int res =
      QMessageBox::question(this, tr("Close all projects..."), tr("This will remove all projects from the workspace."),
                            QMessageBox::Ok | QMessageBox::Abort, QMessageBox::Ok);
  if (res != QMessageBox::Ok) {
    return;
  }

  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  QList<IGisProject*> projects;
  const QList<QTreeWidgetItem*>& items = findItems("*", Qt::MatchWildcard);
  for (QTreeWidgetItem* item : items) {
    IGisProject* project = dynamic_cast<IGisProject*>(item);
    if (project != nullptr) {
      projects << project;
    }
  }
  closeProjects(projects);

  CGisWorkspace::self().slotWksItemSelectionReset();

  emit sigChanged();
}

void CGisListWks::slotDeleteProject() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  const QList<QTreeWidgetItem*>& items = actionItems();
  for (QTreeWidgetItem* item : items) {
    IGisProject* project = dynamic_cast<IGisProject*>(item);
    if (nullptr != project) {
      // the question's event loop delivers an unplug
      IDevice::CRunningCall call(dynamic_cast<IDevice*>(project->parent()));
      {
        CCanvasCursorLock cursorLock(Qt::ArrowCursor, __func__);
        int res = QMessageBox::question(CMainWindow::getBestWidgetForParent(), tr("Delete project..."),
                                        tr("Do you really want to delete %1?").arg(project->getFilename()),
                                        QMessageBox::Ok | QMessageBox::No, QMessageBox::No);

        if (res != QMessageBox::Ok) {
          continue;
        }
      }

      if (project->remove()) {
        project->destroyLater();
      }
    }
  }
  emit sigChanged();
}

void CGisListWks::slotSaveProject() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* project : projects) {
    if (project->canSave()) {
      project->save();
    } else {
      project->saveAs();
    }
  }
}

void CGisListWks::slotSaveAsProject() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* project : projects) {
    project->saveAs();
  }
}

void CGisListWks::slotSaveAsStrictGpx11Project() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* project : projects) {
    project->saveAsStrictGpx11();
  }
}

void CGisListWks::slotAutoSaveProject(bool on) {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  IGisProject* project = singleTargetProject();
  if (project != nullptr) {
    project->setAutoSave(on);
  }
}

void CGisListWks::slotUserFocusPrj(bool yes) {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  QString key;
  IGisProject* project = singleTargetProject();
  if (project != nullptr) {
    key = project->getKey();
  }

  setUserFocus(key, yes);
}

void CGisListWks::setUserFocus(const QString& key, bool yes) {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);
  const int N = topLevelItemCount();
  IGisProject* projectNewFocus = nullptr;
  for (int n = 0; n < N; n++) {
    IGisProject* project = dynamic_cast<IGisProject*>(topLevelItem(n));
    if (project != nullptr) {
      project->gainUserFocus(false);
      if (project->getKey() == key) {
        projectNewFocus = project;
      }
    }
  }
  if (projectNewFocus != nullptr && yes) {
    projectNewFocus->gainUserFocus(yes);
  }
}

void CGisListWks::slotAutoSyncProject(bool yes) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  IGisProject* project = singleTargetProject();
  if (project != nullptr) {
    project->setAutoSyncToDev(yes);
    if (yes) {
      syncPrjToDevices(project, getAllDeviceKeys());
    }
  }
}

void CGisListWks::slotEditPrj() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  IGisProject* project = dynamic_cast<IGisProject*>(singleSelectedItem());
  if (project != nullptr) {
    project->edit();
  }
}

void CGisListWks::slotItemDoubleClicked(QTreeWidgetItem* item, int) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  IGisItem* gisItem = dynamic_cast<IGisItem*>(item);
  if (gisItem != nullptr) {
    CGisWorkspace::self().slotWksItemSelectionReset();
    IGisProject* project = gisItem->getParentProject();
    if (project != nullptr && project->isVisible()) {
      CMainWindow::self().resetMouse();
      CMainWindow::self().zoomCanvasTo(gisItem->getBoundingRect());
      CGisWorkspace::self().focusTrkByKey(true, gisItem->getKey());
    }
  }
}

void CGisListWks::slotItemChanged(QTreeWidgetItem* item, int /*column*/) {
  // a change to an unselected item matters too: hiding the project of a selected track enables "Show on Map"
  scheduleActionStateUpdate();

  // Check if the project or the item's project is flagged for no update.
  // First try to derive the pointer to the project
  IGisProject* itemPrj = dynamic_cast<IGisProject*>(item);
  if (itemPrj == nullptr) {
    IGisItem* itemGis = dynamic_cast<IGisItem*>(item);
    if (itemGis != nullptr) {
      itemPrj = dynamic_cast<IGisProject*>(itemGis->parent());
    }
  }
  // If successfull check for the no update flag.
  if (itemPrj != nullptr && (itemPrj->isNoUpdate() || !itemPrj->isVisible())) {
    return;
  }

  CGisListWksEditLock lock(true, IGisItem::mutexItems);
  CGisWorkspace::self().slotWksItemSelectionReset();
  emit sigChanged();
}

void CGisListWks::slotEditItem() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  IGisItem* gisItem = dynamic_cast<IGisItem*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().editItemByKey(gisItem->getKey());
  }
}

void CGisListWks::slotEdit() {
  switch (selectionType()) {
    case eSelectionProjects:
      slotEditPrj();
      break;

    case eSelectionItems:
      slotEditItem();
      break;

    default:
      break;
  }
}

void CGisListWks::slotTagItem() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);
  CGisWorkspace::self().tagItemsByKey(selectedItems2Keys<IGisItem>());
}

void CGisListWks::slotDeleteItem() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);
  CGisWorkspace::self().delItemsByKey(selectedItems2Keys<IGisItem>());
}

void CGisListWks::slotDelete() {
  switch (selectionType()) {
    case eSelectionProjects:
      slotDeleteProject();
      break;

    case eSelectionItems:
      slotDeleteItem();
      break;

    default:
      break;
  }
}

void CGisListWks::slotCopyItem() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  /*
   * Item selection is reset when the target project is a new database
   * project. Additionally the list of selected items pointers seems
   * to get invalid, causing a segfault when used.
   *
   * As a fix the keys of the selected items are stored temporarily and
   * later used to retrieve the item on the workspace via CGisWorkspace::getItemByKey()
   * again. This is always safe.
   */
  CGisWorkspace::self().copyItemsByKey(selectedItems2Keys<IGisItem>());
}

void CGisListWks::slotCopy() {
  switch (selectionType()) {
    case eSelectionProjects:
      slotCopyProject();
      break;

    case eSelectionItems:
      slotCopyItem();
      break;

    default:
      break;
  }
}

void CGisListWks::slotProjWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().projWptByKey(gisItem->getKey());
  }
}

void CGisListWks::slotBubbleWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().toggleWptBubble(gisItem->getKey());
  }
}

void CGisListWks::slotNogoItem() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  IGisItem* gisItem = dynamic_cast<IGisItem*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().toggleNogoItem(gisItem->getKey());
  }
}

void CGisListWks::slotDelRadiusWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().deleteWptRadius(gisItem->getKey());
  }
}

void CGisListWks::slotEditRadiusWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().editWptRadius(gisItem->getKey());
  }
}

void CGisListWks::slotMoveWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().moveWptByKey(gisItem->getKey());
  }
}

void CGisListWks::slotCopyCoordWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);
  CGisItemWpt* gisItem = dynamic_cast<CGisItemWpt*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().copyWptCoordByKey(gisItem->getKey());
  }
}

void CGisListWks::slotFocusTrk(bool on) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().focusTrkByKey(on, gisItem->getKey());
  }
}

void CGisListWks::slotEditTrk() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().editTrkByKey(gisItem->getKey());
  }
}

void CGisListWks::slotReverseTrk() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().reverseTrkByKey(gisItem->getKey());
  }
}

void CGisListWks::slotCombineTrk() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QList<IGisItem::key_t>& keys = selectedItems2Keys<CGisItemTrk>();

  if (!keys.isEmpty()) {
    if (keys.size() == 1) {
      CGisWorkspace::self().combineTrkByKey(keys.first());
    } else {
      CGisWorkspace::self().combineTrkByKey(keys, keys);
    }
  }
}

void CGisListWks::slotActivityTrk(trkact_t act) {
  if (CTrackData::trkpt_t::eAct20Bad != act) {
    CGisListWksEditLock lock(true, IGisItem::mutexItems);
    const QList<QTreeWidgetItem*>& items = actionItems();
    for (QTreeWidgetItem* item : items) {
      CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(item);
      if (trk && !trk->isOnDevice()) {
        trk->setActivity(act);
      }
    }
  }
}

void CGisListWks::slotColorTrk() {
  QObject* obj = sender();
  bool ok = false;
  qint32 colorIdx = obj->property("colorIdx").toInt(&ok);
  if (!ok || (colorIdx == NOIDX)) {
    return;
  }

  CGisListWksEditLock lock(true, IGisItem::mutexItems);
  const QList<QTreeWidgetItem*>& items = actionItems();
  for (QTreeWidgetItem* item : items) {
    CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(item);
    if (trk && !trk->isOnDevice()) {
      trk->setColor(colorIdx);
    }
  }
}

void CGisListWks::slotRangeTrk() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().rangeTrkByKey(gisItem->getKey());
  }
}

void CGisListWks::slotCopyTrkWithWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().copyTrkWithWptByKey(gisItem->getKey());
  }
}

void CGisListWks::slotFocusRte(bool on) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().focusRteByKey(on, gisItem->getKey());
  }
}

void CGisListWks::slotCalcRte() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().calcRteByKey(gisItem->getKey());
  }
}

void CGisListWks::slotResetRte() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().resetRteByKey(gisItem->getKey());
  }
}

void CGisListWks::slotEditRte() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().editRteByKey(gisItem->getKey());
  }
}

void CGisListWks::slotReverseRte() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().reverseRteByKey(gisItem->getKey());
  }
}

void CGisListWks::slotRte2Trk() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemRte* gisItem = dynamic_cast<CGisItemRte*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().convertRouteToTrack(gisItem->getKey());
  }
}

void CGisListWks::slotEditArea() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemOvlArea* gisItem = dynamic_cast<CGisItemOvlArea*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().editAreaByKey(gisItem->getKey());
  }
}

void CGisListWks::slotAddEmptyProject() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  QString key, name;
  IGisProject::type_e type;
  CSelectProjectDialog dlg(key, name, type, nullptr);
  if (dlg.exec() == QDialog::Rejected) {
    return;
  }
  if (name.isEmpty() && (type != IGisProject::eTypeDb)) {
    return;
  }

  if (type == IGisProject::eTypeGpx) {
    new CGpxProject(name, this);
  } else if (type == IGisProject::eTypeQms) {
    new CQmsProject(name, this);
  } else if (type == IGisProject::eTypeDb) {
    QList<quint64> ids;
    QString db;
    QString host;
    IDBFolder::type_e type;

    CSelectDBFolder dlg1(ids, db, host, this);
    if ((dlg1.exec() == QDialog::Rejected) || ids.isEmpty()) {
      return;
    }

    CSetupFolder dlg2(type, name, false, this);
    if (dlg2.exec() == QDialog::Rejected) {
      return;
    }

    CEvtW2DCreate* evt = new CEvtW2DCreate(name, type, ids[0], db, host);
    CGisDatabase::self().postEventForDb(evt);
  }
}

void CGisListWks::slotGeoSearch(bool on) {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  delete geoSearch;
  if (on) {
    geoSearch = new CGeoSearch(this);
  }

  CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CGisListWks::slotSyncWksDev() {
  if (IDevice::count() == 0) {
    return;
  }

  IGisProject* project = singleTargetProject();
  if (nullptr == project) {
    return;
  }

  const int N = topLevelItemCount();
  QSet<QString> keys;
  if (IDevice::count() > 1) {
    CSelDevices dlg(project, this);
    if (dlg.exec() != QDialog::Accepted) {
      return;
    }
    dlg.getSlectedDevices(keys);
  } else {
    for (int n = 0; n < N; n++) {
      IDevice* device = dynamic_cast<IDevice*>(topLevelItem(n));
      if (nullptr != device) {
        keys << device->getKey();
        break;
      }
    }
  }
  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* targetProject : projects) {
    syncPrjToDevices(targetProject, keys);
  }
}

void CGisListWks::slotSyncDevWks() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  IGisProject* project = singleTargetProject();
  if (nullptr == project) {
    return;
  }

  IDevice* device = dynamic_cast<IDevice*>(project->parent());
  if (nullptr == device) {
    return;
  }
  // processEvents() below delivers an unplug
  IDevice::CRunningCall call(device);

  QString key = project->getKey();

  project = getProjectByKey(key);
  if (project) {
    CCanvas* canvas = CMainWindow::self().getVisibleCanvas();
    if (canvas) {
      canvas->reportStatus("device",
                           tr("<b>Update devices</b><p>Update %1<br/>Please wait...</p>").arg(device->getName()));
      canvas->update();
      qApp->processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    device->updateProject(project);

    if (canvas) {
      canvas->reportStatus("device", "");
    }
    emit sigChanged();
  }
}

void CGisListWks::slotAddProjectFilter() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  IGisProject* project = singleTargetProject();
  if (project != nullptr) {
    project->filterProject(actionFilterProject->isChecked());
  }
}

void CGisListWks::slotNewDevice() { QTimer::singleShot(200, this, &CGisListWks::slotSyncPrjToDevices); }

void CGisListWks::slotSyncPrjToDevices() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  const QSet<QString>& keys = getAllDeviceKeys();
  const int N = topLevelItemCount();
  for (int n = 0; n < N; n++) {
    IGisProject* project = dynamic_cast<IGisProject*>(topLevelItem(n));
    if (project && project->isAutoSyncToDev()) {
      syncPrjToDevices(project, keys);
    }
  }
}

QSet<QString> CGisListWks::getAllDeviceKeys() const {
  const int N = topLevelItemCount();
  QSet<QString> keys;
  for (int n = 0; n < N; n++) {
    IDevice* device = dynamic_cast<IDevice*>(topLevelItem(n));
    if (nullptr != device) {
      keys << device->getKey();
    }
  }
  return keys;
}

void CGisListWks::syncPrjToDevices(IGisProject* project, const QSet<QString>& keys) {
  const int N = topLevelItemCount();
  CCanvas* canvas = CMainWindow::self().getVisibleCanvas();
  for (int n = 0; n < N; n++) {
    IDevice* device = dynamic_cast<IDevice*>(topLevelItem(n));
    if (nullptr == device || keys.isEmpty() || !keys.contains(device->getKey())) {
      continue;
    }
    // processEvents() below delivers an unplug
    IDevice::CRunningCall call(device);
    if (canvas) {
      canvas->reportStatus("device",
                           tr("<b>Update devices</b><p>Update %1<br/>Please wait...</p>").arg(device->getName()));
      canvas->update();
      qApp->processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    const bool hasFocus = project->hasUserFocus();
    device->updateProject(project);
    if (hasFocus) {
      project->gainUserFocus(true);
    }
  }
  if (canvas) {
    canvas->reportStatus("device", "");
  }
  emit sigChanged();
}

bool CGisListWks::event(QEvent* e) {
  if (e->type() > QEvent::User) {
    const bool doWaitCursor = (eEvtA2WCutTrk != event_types_e(e->type()));
    CGisListWksEditLock lock(doWaitCursor, IGisItem::mutexItems);

    switch (static_cast<event_types_e>(e->type())) {
      case eEvtD2WReqInfo: {
        CEvtD2WReqInfo* evt = (CEvtD2WReqInfo*)e;
        CDBProject* project = getProjectById(evt->id, evt->db);
        if (nullptr != project) {
          project->postStatus(false);
        }
        e->accept();
        emit sigChanged();
        return true;
      }

      case eEvtD2WShowFolder: {
        CEvtD2WShowFolder* evt = (CEvtD2WShowFolder*)e;
        CDBProject* project = getProjectById(evt->id, evt->db);
        if (nullptr == project) {
          if (evt->id == 0) {
            project = new CLostFoundProject(evt->db, this);
          } else {
            project = new CDBProject(evt->db, evt->id, this);
          }
          if (!project->isValid()) {
            project->destroyLater();
            break;
          }
          project->setWorkspaceFilter(CGisWorkspace::self().getCurrentSearch());
        }
        e->accept();
        emit sigChanged();
        return true;
      }

      case eEvtD2WHideFolder: {
        CEvtD2WHideFolder* evt = (CEvtD2WHideFolder*)e;
        CDBProject* project = getProjectById(evt->id, evt->db);
        if (project == nullptr) {
          break;
        }
        if (project->askBeforClose()) {
          /*
              Tell the DB view that we aborted to hide the folder by posting it's
              current status.
           */
          project->postStatus(false);
          return false;
        }
        project->destroyLater();

        e->accept();
        emit sigChanged();
        emit sigItemDeleted();
        return true;
      }

      case eEvtD2WShowItems: {
        CEvtD2WShowItems* evt = (CEvtD2WShowItems*)e;
        CDBProject* project = getProjectById(evt->id, evt->db);
        if (project) {
          project->showItems(evt);
        }
        e->accept();
        emit sigChanged();
        return true;
      }

      case eEvtD2WHideItems: {
        CEvtD2WHideItems* evt = (CEvtD2WHideItems*)e;
        CDBProject* project = getProjectById(evt->id, evt->db);
        if (project) {
          project->hideItems(evt);
        }
        e->accept();
        emit sigChanged();
        emit sigItemDeleted();
        return true;
      }

      case eEvtD2WUpdateLnF: {
        CEvtD2WUpdateLnF* evt = (CEvtD2WUpdateLnF*)e;
        CLostFoundProject* project = dynamic_cast<CLostFoundProject*>(getProjectById(evt->id, evt->db));
        if (project) {
          project->updateFromDb();
        }
        e->accept();
        emit sigChanged();
        return true;
      }

      case eEvtD2WUpdateItems: {
        CEvtD2WUpdateItems* evt = (CEvtD2WUpdateItems*)e;
        IGisProject* project = dynamic_cast<IGisProject*>(getProjectById(evt->id, evt->db));
        if (project) {
          project->blockUpdateItems(false);
        }
        e->accept();
        emit sigChanged();
        return true;
      }

      case eEvtD2WReload: {
        CEvtD2WReload* evt = (CEvtD2WReload*)e;
        QList<CDBProject*> projects;

        const int N = topLevelItemCount();
        for (int i = 0; i < N; i++) {
          CDBProject* project = dynamic_cast<CDBProject*>(topLevelItem(i));

          if (project && (project->getDBName() == evt->db)) {
            project->update();
            projects << project;
          }
        }

        for (CDBProject* project : std::as_const(projects)) {
          project->blockUpdateItems(false);
        }
        e->accept();
        return true;
      }

      case eEvtA2WCutTrk: {
        CEvtA2WCutTrk* evt = (CEvtA2WCutTrk*)e;
        CGisWorkspace::self().cutTrkByKey(evt->key);
        e->accept();
        return true;
      }

      case eEvtA2WSave: {
        CEvtA2WSave* evt = (CEvtA2WSave*)e;

        IGisProject* project = getProjectByKey(evt->key);
        if (project) {
          project->save();
          project->confirmPendingAutoSave();
        }
        e->accept();
        return true;
      }

      case eEvtA2WSync: {
        CEvtA2WSave* evt = (CEvtA2WSave*)e;

        IGisProject* project = getProjectByKey(evt->key);
        if (project) {
          syncPrjToDevices(project, getAllDeviceKeys());
          project->confirmPendingAutoSyncToDev();
        }
        e->accept();
        return true;
      }
    }
  }
  return QTreeWidget::event(e);
}

void CGisListWks::slotRteFromWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QList<IGisItem::key_t>& keys = selectedItems2Keys<CGisItemWpt>();

  if (!keys.isEmpty()) {
    CGisWorkspace::self().makeRteFromWpt(keys);
  }
}

void CGisListWks::slotEditPrxWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QList<IGisItem::key_t>& keys = selectedItems2Keys<CGisItemWpt>();

  if (!keys.isEmpty()) {
    CGisWorkspace::self().editPrxWpt(keys);
  }
}

void CGisListWks::slotSyncDB() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  const QList<IGisProject*>& projects = targetProjects();
  for (IGisProject* project : projects) {
    CDBProject* dbProject = dynamic_cast<CDBProject*>(project);
    if (dbProject != nullptr) {
      dbProject->update();
    }
  }
}

void CGisListWks::slotSetSortMode(IGisProject::sorting_folder_e mode, bool checked) {
  if (!checked || blockSorting) {
    return;
  }

  IGisProject* project = singleTargetProject();
  if (project != nullptr) {
    project->setSortingFolder(mode);
  }
}

void CGisListWks::slotCopyProject() {
  CGisListWksEditLock lock(true, IGisItem::mutexItems);

  QList<IGisItem::key_t> keys;

  const QList<QTreeWidgetItem*>& items = actionItems();
  for (QTreeWidgetItem* item : items) {
    IGisProject* project = dynamic_cast<IGisProject*>(item);
    if (project == nullptr) {
      continue;
    }

    const int N = project->childCount();
    for (int i = 0; i < N; i++) {
      IGisItem* item = dynamic_cast<IGisItem*>(project->child(i));
      if (item != nullptr) {
        keys << item->getKey();
      }
    }
  }

  CGisWorkspace::self().copyItemsByKey(keys);
}

void CGisListWks::slotSymWpt() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  const QString& iconName = CWptIconManager::self().selectWptIcon(this);
  if (!iconName.isEmpty()) {
    CGisWorkspace::self().changeWptSymByKey(selectedItems2Keys<CGisItemWpt>(), iconName);
  }
}

void CGisListWks::slotEleWptTrk() { CGisWorkspace::self().addEleToWptTrkByKey(selectedItems2Keys<IGisItem>()); }

void CGisListWks::slotToRoute() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().convertTrackToRoute(gisItem->getKey());
  }
}

void CGisListWks::slotToArea() {
  CGisListWksEditLock lock(false, IGisItem::mutexItems);

  CGisItemTrk* gisItem = dynamic_cast<CGisItemTrk*>(singleSelectedItem());
  if (gisItem != nullptr) {
    CGisWorkspace::self().convertTrackToArea(gisItem->getKey());
  }
}

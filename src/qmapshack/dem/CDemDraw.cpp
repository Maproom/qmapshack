/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "dem/CDemDraw.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "dem/CDemItem.h"
#include "dem/CDemList.h"
#include "dem/CDemPathSetup.h"
#include "dem/CDemVRT.h"
#include "dem/IDem.h"
#include "gis/IGisLine.h"
#include "helpers/CFolderProbe.h"
#include "helpers/CFolderWatcher.h"
#include "helpers/CSettings.h"
#include "misc.h"
#include "units/IUnit.h"

QList<CDemDraw*> CDemDraw::dems;
QStringList CDemDraw::demPaths;
QStringList CDemDraw::supportedFormats = QString("*.vrt|*.wcs").split('|');

namespace {
/** @brief Watch the DEM folders; a DEM file added, removed or replaced there reloads the DEMs */
void watchDemPaths(const QStringList& paths) {
  static CFolderWatcher* watcher = nullptr;
  if (watcher == nullptr) {
    watcher = new CFolderWatcher(CDemDraw::getSupportedFormats(), qApp);
    QObject::connect(watcher, &CFolderWatcher::sigChanged, qApp, &CDemDraw::reloadDems);
  }
  watcher->setPaths(paths);
}
}  // namespace

CDemDraw::CDemDraw(CCanvas* canvas) : IDrawContext("dem", CCanvas::eRedrawDem, canvas) {
  // sigOverviewAdvisory crosses threads (emitted from the render thread); QPointer<CDemVRT>
  // needs an explicit runtime registration before connect() will queue it, the compile-time
  // Q_DECLARE_METATYPE QPointer already gets via qpointer.h isn't enough on its own
  qRegisterMetaType<QPointer<CDemVRT>>("QPointer<CDemVRT>");

  demList = new CDemList(canvas);
  CMainWindow::self().addDemList(demList);
  connect(canvas, &CCanvas::destroyed, demList, &CDemList::deleteLater);
  connect(demList, &CDemList::sigChanged, this, &CDemDraw::slotChanged);
  dems << this;

  timerDelayedSave = new QTimer(this);
  timerDelayedSave->setInterval(1000);
  timerDelayedSave->setSingleShot(true);
  timerDelayedSave->callOnTimeout([this]() { saveDemList(); });
}

CDemDraw::~CDemDraw() { dems.removeOne(this); }

void CDemDraw::emitOverviewAdvisory(QPointer<CDemVRT> source) { emit sigOverviewAdvisory(source); }

void CDemDraw::slotChanged() {
  emitSigCanvasUpdate();
  demList->updateHelpText();
  timerDelayedSave->start();
}

bool CDemDraw::setProjection(const QString& proj) {
  // --- set the new projection
  bool res = IDrawContext::setProjection(proj);
  // --- now build the dem list from scratch. This will deactivate -> activate all dems
  //     By that everything is restored with the new projection
  if (demList->count()) {
    loadDemList();
  }
  return res;
}

void CDemDraw::setupDemPath() {
  qDebug() << "CDemDraw::setupDemPath()";
  QStringList paths = demPaths;
  CDemPathSetup dlg(paths);
  if (dlg.exec() != QDialog::Accepted) {
    return;
  }

  setupDemPath(paths);
}

void CDemDraw::setupDemPath(const QString& path) {
  qDebug() << "CDemDraw::setupDemPath(path)";
  QStringList paths(demPaths);
  if (!containsPath(demPaths, path)) {
    paths << cleanPath(path);
  }
  setupDemPath(paths);
}

void CDemDraw::setupDemPath(const QStringList& paths) {
  qDebug() << "CDemDraw::setupDemPath(paths)";
  demPaths = paths;
  watchDemPaths(demPaths);

  for (CDemDraw* dem : std::as_const(dems)) {
    dem->saveDemList();
    dem->loadDemList();
  }
}

void CDemDraw::reloadDems() {
  for (CDemDraw* dem : std::as_const(dems)) {
    dem->demList->resetDelegate();
  }
  setupDemPath(demPaths);
}

void CDemDraw::saveDemPath(QSettings& cfg) {
  qDebug() << "CDemDraw::saveDemPath(cfg)";
  cfg.setValue("demPaths", demPaths);
}

void CDemDraw::loadDemPath(QSettings& cfg) {
  qDebug() << "CDemDraw::loadDemPath(cfg)";
  demPaths = cfg.value("demPaths", demPaths).toStringList();
  watchDemPaths(demPaths);
}

void CDemDraw::saveConfig(QSettings& cfg) {
  qDebug() << "CDemDraw::saveConfig(cfg)";
  // -------------------
  saveDemList(cfg);
  cfg.beginGroup("dem2");
  cfg.setValue("zoomIndex", zoomIndex);
  cfg.endGroup();
}

void CDemDraw::loadConfig(QSettings& cfg) /* override */
{
  qDebug() << "CDemDraw::loadConfig(cfg)";
  // -------------------
  loadDemList(cfg);
  cfg.beginGroup("dem2");
  int idx = cfg.value("zoomIndex", zoomIndex).toInt();
  cfg.endGroup();

  zoom(idx);
}

CDemItem* CDemDraw::createDemItem(const QString& filename, const QString& fallbackKey) {
  CDemItem* item = new CDemItem(this);

  QFileInfo fi(filename);
  item->setName(fi.completeBaseName().replace("_", " "));
  item->setFilename(filename, fallbackKey);
  item->updateIcon();
  return item;
}

void CDemDraw::loadDemList() {
  qDebug() << "CDemDraw::loadDemList()";
  SETTINGS;
  cfg.beginGroup("Canvas");
  cfg.beginGroup("Views");
  cfg.beginGroup(canvas->objectName());
  loadDemList(cfg);
  cfg.endGroup();
  cfg.endGroup();
  cfg.endGroup();
}

void CDemDraw::loadDemList(QSettings& cfg) {
  qDebug() << "CDemDraw::loadDemList(cfg)";
  QMutexLocker lock(&CDemItem::mutexActiveDems);
  demList->clear();

  // A DEM belongs to a registered path if both resolve to the same directory. Resolve the
  // registered paths right here: a path that could not be resolved when it was read from the
  // configuration must not lose its DEM once it is back.
  // Each folder is resolved once per load: a share answering again in between would resolve both sides differently.
  QHash<QString, QString> resolvedOnce;
  auto resolve = [&resolvedOnce](const QString& path) {
    const QString& key = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    if (!resolvedOnce.contains(key)) {
      resolvedOnce.insert(key, resolvedPath(path));
    }
    return resolvedOnce.value(key);
  };
  QSet<QString> registeredPaths;
  for (const QString& path : std::as_const(demPaths)) {
    registeredPaths << resolve(path);
  }

  // create a temp list of all dems in the paths
  QMap<QString, CDemItem*> demsFound;
  for (const QString& path : std::as_const(demPaths)) {
    if (!CFolderProbe::isDir(path)) {
      continue;
    }
    QDir dir(path);

    // find available dems
    const QStringList& filenames = dir.entryList(supportedFormats, QDir::Files | QDir::Readable, QDir::Name);
    for (const QString& filename : filenames) {
      CDemItem* item = createDemItem(dir.absoluteFilePath(filename), "");
      demsFound[item->getKey()] = item;
    }
  }

  cfg.beginGroup("dem2");

  // create a list of dems in the same order as the stored keys
  const QStringList& keysKnownDems = cfg.value("keysKnownDems", {}).toStringList();
  for (const QString& key : keysKnownDems) {
    CDemItem* dem = demsFound.take(key);

    // We have a key but no dem found. Either the dem is missing or
    // the dem has a new hash due to changes -> create a new dem item to investigate
    if (dem == nullptr) {
      // Hash algorithm may have changed (1024→4096 bytes): search by short key
      for (auto it = demsFound.begin(); it != demsFound.end(); ++it) {
        if (it.value()->getShortKey() == key) {
          dem = demsFound.take(it.key());
          break;
        }
      }

      if (dem == nullptr) {
        cfg.beginGroup(key);
        const QString& filename = cfg.value("filename", "").toString();
        cfg.endGroup();
        dem = createDemItem(filename, key);
      }
    }

    // If neither the long nor short key matches, the content changed.
    // If the dem path is not part of the dem paths list also delete it.
    QFileInfo fi(dem->getFilename());
    if ((key != dem->getKey() && key != dem->getShortKey()) || !registeredPaths.contains(resolve(fi.absolutePath()))) {
      delete dem;
      continue;
    }

    // If the stored key is the old short key, temporarily use it to read the config
    // so settings are found; the item retains its new long key for future saves (migration).
    const QString longKey = dem->getKey();
    if (key != longKey) {
      dem->overrideKey(key);
    }
    dem->loadConfig(cfg, true);
    if (key != longKey) {
      dem->overrideKey(longKey);
      // Safe to restore before the async activation timer fires: activate()
      // reads only the shadow config (populated above), never the main QSettings.
    }

    demList->addDem(dem);
  }

  cfg.endGroup();  // dem2

  // let's see what's left over in the found dems list. These are all new
  // dem items.
  QList<CDemItem*> demsUnknown = demsFound.values();
  std::sort(demsUnknown.begin(), demsUnknown.end(), &sortByName<CDemItem>);
  for (CDemItem* dem : demsUnknown) {
    demList->addDem(dem);
    dem->setStatus(IMapItem::eStatus::Unused);
  }

  // ------------- stat --------------
  // Apply configuration data from an older version.
  if (cfg.childGroups().contains("dem")) {
    cfg.beginGroup("dem");
    QStringList active = cfg.value("active", {}).toStringList();
    std::reverse(active.begin(), active.end());
    for (const QString& key : active) {
      const int N = demList->count();
      for (int n = 0; n < N; n++) {
        CDemItem* item = demList->item(n);
        if (item && item->getKey() == key) {
          item->loadConfig(cfg, false);
          demList->moveDemToTop(item);
          item->activate();
          break;
        }
      }
    }
    cfg.endGroup();

  }  // ------------- stop --------------

  demList->updateHelpText();
}

void CDemDraw::saveDemList() {
  qDebug() << "CDemDraw::saveDemList()";
  SETTINGS;
  cfg.beginGroup("Canvas");
  cfg.beginGroup("Views");
  cfg.beginGroup(canvas->objectName());
  saveDemList(cfg);
  cfg.endGroup();
  cfg.endGroup();
  cfg.endGroup();
}

void CDemDraw::saveDemList(QSettings& cfg) {
  qDebug() << "CDemDraw::saveDemList(cfg)";
  QMutexLocker lock(&CDemItem::mutexActiveDems);

  cfg.beginGroup("dem2");

  QStringList keys;
  for (int i = 0; i < demList->count(); i++) {
    CDemItem* item = demList->item(i);
    item->saveConfig(cfg);
    keys << item->getKey();
  }
  cfg.setValue("keysKnownDems", keys);
  cfg.endGroup();  // dem2
}

namespace {
// The draw thread holds the lock for a whole draw.
bool lockActiveDems(bool wait) {
  if (wait) {
    CDemItem::mutexActiveDems.lock();
    return true;
  }
  return CDemItem::mutexActiveDems.tryLock();
}
}  // namespace

qreal CDemDraw::getElevationAt(const QPointF& pos, bool checkScale, bool wait) {
  qreal ele = NOFLOAT;
  if (lockActiveDems(wait)) {
    if (demList) {
      for (int i = 0; i < demList->count(); i++) {
        CDemItem* item = demList->item(i);

        if (!item || !item->isActivated()) {
          continue;
        }

        ele = item->getDemFile()->getElevationAt(pos, checkScale);
        if (ele != NOFLOAT) {
          QString val;
          QString unit;
          IUnit::self().meter2elevation(ele, val, unit);
          item->setAccess(val + unit);
          break;
        }
      }
    }
    CDemItem::mutexActiveDems.unlock();
  }
  return ele;
}

qreal CDemDraw::getSlopeAt(const QPointF& pos, bool checkScale, bool wait) {
  qreal slope = NOFLOAT;
  if (lockActiveDems(wait)) {
    if (demList) {
      for (int i = 0; i < demList->count(); i++) {
        CDemItem* item = demList->item(i);

        if (!item || !item->isActivated()) {
          continue;
        }

        slope = item->getDemFile()->getSlopeAt(pos, checkScale);
        if (slope != NOFLOAT) {
          break;
        }
      }
    }
    CDemItem::mutexActiveDems.unlock();
  }
  return slope;
}

void CDemDraw::getElevationAt(const QPolygonF& pos, QPolygonF& ele) {
  // Once for the whole line, so a draw cannot start between two points.
  QMutexLocker lock(&CDemItem::mutexActiveDems);
  for (int i = 0; i < pos.size(); i++) {
    qreal tmp = getElevationAt(pos[i], false);
    ele[i].ry() = (tmp == NOFLOAT) ? NOFLOAT : tmp;
  }
}

void CDemDraw::getSlopeAt(const QPolygonF& pos, QPolygonF& slope) {
  QMutexLocker lock(&CDemItem::mutexActiveDems);
  for (int i = 0; i < pos.size(); i++) {
    slope[i].ry() = getSlopeAt(pos[i]);
  }
}

void CDemDraw::getElevationAt(SGisLine& line) {
  QMutexLocker lock(&CDemItem::mutexActiveDems);
  line.fillMissingElevation(this);
}

void CDemDraw::drawt(buffer_t& currentBuffer) {
  // last in the list first: each DEM erases what is below its data, so where DEMs overlap the first in the list
  // is drawn, as getElevationAt() takes its value
  CDemItem::mutexActiveDems.lock();
  if (demList) {
    for (int i = demList->count() - 1; i >= 0; i--) {
      CDemItem* item = demList->item(i);

      if (!item || !item->isActivated()) {
        continue;
      }

      item->setProcessing(true);
      item->getDemFile()->draw(currentBuffer);
      item->setProcessing(false);
    }
    for (int i = 0; i < demList->count(); i++) {
      CDemItem* item = demList->item(i);
      if (item && item->isActivated()) {
        item->getDemFile()->drawLegend(currentBuffer);
      }
    }
  }
  CDemItem::mutexActiveDems.unlock();
}

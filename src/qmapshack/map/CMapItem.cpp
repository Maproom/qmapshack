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

#include "map/CMapItem.h"

#include <QtGui>
#include <QtWidgets>

#include "helpers/CFolderProbe.h"
#include "map/CMapDraw.h"
#include "map/CMapGEMF.h"
#include "map/CMapIMG.h"
#include "map/CMapItemDelegate.h"
#include "map/CMapJNX.h"
#include "map/CMapMAP.h"
#include "map/CMapRMAP.h"
#include "map/CMapTMS.h"
#include "map/CMapVRT.h"
#include "map/CMapWMTS.h"
#include "map/IMapProp.h"
#include "misc.h"

QRecursiveMutex CMapItem::mutexActiveMaps;

CMapItem::CMapItem(CMapDraw* map) : map(map) {
  setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsDragEnabled);
  connect(map, &CMapDraw::sigScaleChanged, this, &CMapItem::slotScaleChanged);
}

CMapItem::~CMapItem() {}

void CMapItem::activate(bool yes) {
  if (yes) {
    activate();
  } else {
    deactivate();
  }

  emit sigChanged();
}

void CMapItem::setFilename(const QString& name, const QString& fallbackKey) {
  filename = name;

  QFile f(filename);
  if (CFolderProbe::isDir(QFileInfo(filename).absolutePath()) && f.exists() && f.open(QIODevice::ReadOnly)) {
    QCryptographicHash md5(QCryptographicHash::Md5);
    md5.addData(f.read(4096));
    key = md5.result().toHex();
    f.close();
  } else {
    key = fallbackKey;
  }
}

void CMapItem::configToShadowConfig(const QSettings& cfg) {
  shadowConfig.clear();
  const QStringList& keys = cfg.childKeys();
  for (const QString& key : keys) {
    shadowConfig[key] = cfg.value(key);
  }
}

void CMapItem::shadowConfigToConfig(QSettings& cfg) const {
  const QStringList& keys = shadowConfig.keys();
  for (const QString& key : keys) {
    cfg.setValue(key, shadowConfig[key]);
  }
}

void CMapItem::saveConfig(QSettings& cfg) const {
  cfg.beginGroup(key);
  if (mapfile.isNull()) {
    shadowConfigToConfig(cfg);
  } else {
    mapfile->saveConfig(cfg);
    cfg.setValue("isActive", true);
  }
  cfg.setValue("filename", filename);
  cfg.endGroup();  // key
}

void CMapItem::loadConfig(QSettings& cfg, bool triggerActivation) {
  if (!mapfile.isNull()) {
    // map is already active, read the config
    cfg.beginGroup(key);
    configToShadowConfig(cfg);
    mapfile->loadConfig(cfg);
    cfg.endGroup();
    return;
  }

  // let's see what we can do...
  cfg.beginGroup(key);
  bool active = cfg.value("isActive", false).toBool();
  configToShadowConfig(cfg);
  cfg.endGroup();

  if (!CFolderProbe::isDir(QFileInfo(filename).absolutePath()) || !QFile::exists(filename)) {
    setStatus(IMapItem::eStatus::Missing);
    return;
  } else if (noShadowConfig()) {
    setStatus(IMapItem::eStatus::Unused);
  } else {
    setStatus(IMapItem::eStatus::Inactive);
    if (triggerActivation) {
      // Evil hack: If you activate the map directly Qt will crash internally.
      // The owner has to be watched as well as the item: CMapDraw is destroyed with its canvas,
      // while the CMapList holding this item only gets a deleteLater(), so a canvas closed within
      // the delay leaves the item alive with a dangling map.
      QPointer<CMapItem> self(this);
      QPointer<CMapDraw> owner(map);
      QTimer::singleShot(100, this, [self, owner, active]() {
        if (!self.isNull() && !owner.isNull()) {
          self->activate(active);
        }
      });
    }
  }
}

void CMapItem::showChildren(bool yes) {
  if (mapfile.isNull()) {
    return;
  }
  if (yes) {
    QTreeWidget* tw = treeWidget();
    QTreeWidgetItem* item = new QTreeWidgetItem(this);
    item->setFlags(Qt::ItemIsEnabled);
    tw->setItemWidget(item, 0, mapfile->getSetup());
  } else {
    QList<QTreeWidgetItem*> items = takeChildren();
    qDeleteAll(items);
    delete mapfile->getSetup();
  }
}

void CMapItem::updateIcon() {
  if (filename.isEmpty()) {
    return;
  }

  static QHash<QString, QString> icons{{"rmap", "://icons/MimeRMAP.svgt"}, {"jnx", "://icons/MimeJNX.svgt"},
                                       {"vrt", "://icons/MimeVRT.svgt"},   {"img", "://icons/MimeIMG.svgt"},
                                       {"map", "://icons/MimeMAP.svgt"},   {"wmts", "://icons/MimeWMTS.svgt"},
                                       {"tms", "://icons/MimeTMS.svgt"},   {"gemf", "://icons/MimeGEMF.svgt"}};

  const QString& suffix = QFileInfo(filename).suffix().toLower();

  setIcon(/* col */ 0, QIcon(icons.contains(suffix) ? icons[suffix] : "://icons/Map.svgt"));
}

bool CMapItem::isActivated() const {
  QMutexLocker lock(&mutexActiveMaps);
  return !mapfile.isNull();
}

void CMapItem::deactivate() {
  QMutexLocker lock(&mutexActiveMaps);

  if (mapfile.isNull()) {
    return;
  }
  // save current configuration into
  // the shadow configuration
  QTemporaryFile file;
  openFileCheckSuccess(QIODevice::ReadWrite, file);
  QSettings cfg(file.fileName(), QSettings::IniFormat);
  mapfile->saveConfig(cfg);
  configToShadowConfig(cfg);
  // Record the deactivated intent: the map's own saveConfig() writes no isActive key,
  // so without this a reload keeps the stale on-disk isActive=true and re-activates.
  shadowConfig["isActive"] = false;

  // remove mapfile setup dialog as child of this item
  showChildren(false);

  // remove mapfile object
  delete mapfile;

  // maybe used to reflect changes in the icon
  updateIcon();

  setStatus(IMapItem::eStatus::Inactive);
}

bool CMapItem::activate() {
  QMutexLocker lock(&mutexActiveMaps);

  // Activating an already active map has to take the setup widget out of the tree first. It belongs
  // to the map file object, and setItemWidget() registered it with the view: deleting it while the
  // view still holds it leaves a dangling index widget, which the next layout hides. deactivate()
  // does this; activate() has to as well, or a second activation corrupts the view.
  showChildren(false);
  delete mapfile;

  // load map by suffix
  QFileInfo fi(filename);
  if (fi.suffix().toLower() == "rmap") {
    mapfile = new CMapRMAP(filename, map);
  } else if (fi.suffix().toLower() == "jnx") {
    mapfile = new CMapJNX(filename, map);
  } else if (fi.suffix().toLower() == "img") {
    mapfile = new CMapIMG(filename, map);
  } else if (fi.suffix().toLower() == "vrt") {
    mapfile = new CMapVRT(filename, map);
  } else if (fi.suffix().toLower() == "map") {
    mapfile = new CMapMAP(filename, map);
  } else if (fi.suffix().toLower() == "wmts") {
    mapfile = new CMapWMTS(filename, map);
  } else if (fi.suffix().toLower() == "tms") {
    mapfile = new CMapTMS(filename, map);
  } else if (fi.suffix().toLower() == "gemf") {
    mapfile = new CMapGEMF(filename, map);
  }

  updateIcon();

  // no mapfiles loaded? Bad.
  if (mapfile.isNull()) {
    // Present file that failed to load: clear the re-arm flag so it isn't retried
    // (and re-warned) on every restart. The missing-drive case exits earlier via QFile::exists().
    shadowConfig["isActive"] = false;
    setStatus(IMapItem::eStatus::Inactive);
    return false;
  }

  // if map is activated successfully add to the list of map files
  // else delete all previous loaded maps and abort
  if (!mapfile->activated()) {
    delete mapfile;
    shadowConfig["isActive"] = false;
    setStatus(IMapItem::eStatus::Inactive);
    return false;
  }

  IMapItem::toolTip = mapfile->getCopyright();

  // setup map with settings stored in
  // the shadow config
  QTemporaryFile file;
  openFileCheckSuccess(QIODevice::ReadWrite, file);
  QSettings cfg(file.fileName(), QSettings::IniFormat);

  shadowConfigToConfig(cfg);
  mapfile->loadConfig(cfg);
  // On first activation the shadow config is empty. (state *new*)
  // Therfore always read back the config and store it as new
  // shadow config
  mapfile->saveConfig(cfg);
  configToShadowConfig(cfg);

  // Add the mapfile setup dialog as child of this item
  showChildren(true);

  // make sure the delegate is updated
  setStatus(IMapItem::eStatus::Active);
  slotScaleChanged(map->getScale());
  return true;
}

void CMapItem::setProcessing(bool on) {
  const QModelIndex& index = treeWidget()->indexFromItem(this);
  CMapItemDelegate* delegate = dynamic_cast<CMapItemDelegate*>(treeWidget()->itemDelegate());
  if (delegate == nullptr) {
    return;
  }

  delegate->setProcessing(index, on);
}

void CMapItem::slotScaleChanged(const QPointF& scale) {
  if (mapfile.isNull()) {
    return;
  }

  const QModelIndex& index = treeWidget()->indexFromItem(this);
  CMapItemDelegate* delegate = dynamic_cast<CMapItemDelegate*>(treeWidget()->itemDelegate());
  if (delegate == nullptr) {
    return;
  }

  outOfScale = mapfile->isOutOfScale(scale);
  if (outOfScale) {
    delegate->setColor(index, kColorOut);
  } else {
    delegate->setColor(index, kColorIn);
  }
}

bool CMapItem::showsOverviewWarning() const {
  if (status != eStatus::Active || mapfile.isNull()) {
    return false;
  }
  return mapfile->showsOverviewWarning();
}

bool CMapItem::hasOverviewInfo() const {
  if (status != eStatus::Active || mapfile.isNull()) {
    return false;
  }
  return mapfile->hasOverviewInfo();
}

void CMapItem::triggerOverviewAdvisory() {
  if (status != eStatus::Active || mapfile.isNull()) {
    return;
  }
  if (auto* vrt = dynamic_cast<CMapVRT*>(mapfile.data())) {
    map->emitOverviewAdvisory(vrt);
  }
}

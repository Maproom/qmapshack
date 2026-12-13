/**********************************************************************************************
    Copyright (C) 2018 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "gis/trk/CTableTrkInfo.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "gis/CGisWorkspace.h"
#include "gis/prj/IGisProject.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CDraw.h"
#include "units/IUnit.h"

CTableTrkInfo::CTableTrkInfo(QWidget* parent) : QTreeWidget(parent), INotifyTrk(CGisItemTrk::eVisualTrkTable) {
  actionEdit = new QAction(QIcon("://icons/EditText.svgt"), tr("Edit..."), this);
  actionDelete = new QAction(QIcon("://icons/DeleteMultiple.svgt"), tr("Delete"), this);
  actionEdit->setObjectName("actionEdit");
  actionDelete->setObjectName("actionDelete");

  menu = new QMenu(this);
  menu->addAction(actionEdit);
  menu->addAction(actionDelete);

  connect(actionEdit, &QAction::triggered, this, &CTableTrkInfo::slotEdit);
  connect(actionDelete, &QAction::triggered, this, &CTableTrkInfo::slotDelete);

  connect(this, &CTableTrkInfo::customContextMenuRequested, this, &CTableTrkInfo::slotContextMenu);
  connect(this, &CTableTrkInfo::itemChanged, this, &CTableTrkInfo::slotItemChanged);
  connect(this, &CTableTrkInfo::itemSelectionChanged, this, &CTableTrkInfo::slotItemSelectionChanged);
  connect(this, &CTableTrkInfo::itemDoubleClicked, this, &CTableTrkInfo::slotItemDoubleClicked);
}

CTableTrkInfo::~CTableTrkInfo() {
  if (trk != nullptr) {
    trk->unregisterVisual(this);
  }
}

void CTableTrkInfo::setTrack(CGisItemTrk* track) {
  setColumnCount(eColMax);

  QStringList labels;
  labels << "#";
  labels << tr("Distance");
  labels << tr("Elev.");
  labels << tr("Description");
  setHeaderLabels(labels);

  if (trk != nullptr) {
    trk->unregisterVisual(this);
  }

  clear();
  trk = track;

  if (trk != nullptr) {
    trk->registerVisual(this);
    updateData();
  }

  adjustSize();
}

void CTableTrkInfo::updateData() {
  if (trk == nullptr) {
    return;
  }

  const bool isReadOnly = trk->isReadOnly();
  const bool showInfos = CMainWindow::self().isShowTrackInfoPoints();
  IGisProject* project = trk->getParentProject();

  // distance and elevation of the point, the item's index and kind
  auto newItem = [](const CTrackData::trkpt_t& trkpt, bool isWpt) {
    QTreeWidgetItem* item = new QTreeWidgetItem();
    QString val, unit;
    IUnit::self().meter2distance(trkpt.distance, val, unit);
    item->setText(eColDist, val + unit);
    item->setTextAlignment(eColDist, Qt::AlignRight | Qt::AlignVCenter);
    IUnit::self().meter2elevation(trkpt.ele, val, unit);
    item->setText(eColEle, val + unit);
    item->setTextAlignment(eColEle, Qt::AlignRight | Qt::AlignVCenter);
    item->setData(eColDesc, Qt::UserRole, trkpt.idxTotal);
    item->setData(eColDesc, eRoleIsWpt, isWpt);
    return item;
  };

  qint32 cnt = 1;
  bool hasInfo = false;
  QList<QTreeWidgetItem*> items;
  for (const CTrackData::trkpt_t& trkpt : trk->getTrackData()) {
    if (trkpt.isHidden()) {
      continue;
    }

    if (project != nullptr && !trkpt.keyWpt.item.isEmpty()) {
      const CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(project->getItemByKey(trkpt.keyWpt));
      if (wpt != nullptr) {
        QTreeWidgetItem* item = newItem(trkpt, true);
        item->setIcon(eColNum, QIcon(wpt->getDisplayIcon()));
        item->setText(eColDesc, wpt->getName());
        items << item;
      }
    }

    hasInfo = hasInfo || !trkpt.desc.isEmpty();
    if (showInfos && !trkpt.desc.isEmpty()) {
      QTreeWidgetItem* item = newItem(trkpt, false);
      item->setIcon(eColNum, CDraw::number(cnt++, Qt::black));
      item->setText(eColDesc, trkpt.desc);
      item->setFlags(item->flags().setFlag(Qt::ItemIsEditable, !isReadOnly));
      items << item;
    }
  }

  clear();
  addTopLevelItems(items);
  header()->resizeSections(QHeaderView::ResizeToContents);

  // the help is for a track without any entry, not for infos switched off
  emit sigHasTrkPtInfo(hasInfo || !items.isEmpty());
}

void CTableTrkInfo::slotContextMenu(const QPoint& point) {
  if (trk == nullptr) {
    return;
  }

  const QList<QTreeWidgetItem*>& items = selectedItems();
  const bool isReadOnly = trk->isReadOnly();
  const bool isWpt = items.count() == 1 && isWptItem(items.first());
  const bool hasInfo = std::any_of(items.begin(), items.end(), [](QTreeWidgetItem* item) { return !isWptItem(item); });
  // a waypoint has its own read-only mode
  actionEdit->setEnabled(items.count() == 1 && (isWpt || !isReadOnly));
  actionDelete->setEnabled(!isReadOnly && hasInfo);

  const QPoint& p = mapToGlobal(point);
  menu->exec(p);
}

void CTableTrkInfo::slotEdit() {
  if (trk == nullptr) {
    return;
  }

  QTreeWidgetItem* item = currentItem();
  if (item == nullptr) {
    return;
  }

  if (isWptItem(item)) {
    editWpt(item);
  } else {
    editItem(item, eColDesc);
  }
}

void CTableTrkInfo::slotDelete() {
  if (trk == nullptr) {
    return;
  }

  QList<int> indices;
  const QList<QTreeWidgetItem*>& items = selectedItems();
  for (QTreeWidgetItem* item : items) {
    if (!isWptItem(item)) {
      indices << item->data(eColDesc, Qt::UserRole).toInt();
    }
  }

  trk->delTrkPtDesc(indices);
}

void CTableTrkInfo::slotItemChanged(QTreeWidgetItem* item, int column) {
  if ((trk == nullptr) || (column != eColDesc) || isWptItem(item)) {
    return;
  }

  trk->setTrkPtDesc(item->data(eColDesc, Qt::UserRole).toInt(), item->text(eColDesc));
}

void CTableTrkInfo::slotItemSelectionChanged() {
  if (trk == nullptr) {
    return;
  }

  QTreeWidgetItem* item = currentItem();
  if (nullptr != item) {
    trk->setMouseFocusByTotalIndex(item->data(eColDesc, Qt::UserRole).toInt(), CGisItemTrk::eFocusMouseMove,
                                   "CTableTrkInfo");
  }
}

void CTableTrkInfo::slotItemDoubleClicked(QTreeWidgetItem* item) {
  // an info is edited in place by the double-click itself
  if ((trk == nullptr) || !isWptItem(item)) {
    return;
  }

  editWpt(item);
}

bool CTableTrkInfo::isWptItem(const QTreeWidgetItem* item) { return item->data(eColDesc, eRoleIsWpt).toBool(); }

void CTableTrkInfo::editWpt(const QTreeWidgetItem* item) {
  const CTrackData::trkpt_t* trkpt =
      trk->getTrackData().getTrkPtByTotalIndex(item->data(eColDesc, Qt::UserRole).toInt());
  if (trkpt == nullptr || trkpt->keyWpt.item.isEmpty()) {
    return;
  }

  // a copy: the dialog's changes rebuild this list and the track data
  const IGisItem::key_t key = trkpt->keyWpt;
  CGisWorkspace::self().editItemByKey(key);
}

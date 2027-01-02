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

#include "gis/trk/CScrOptTrk.h"

#include <memory>

#include "CMainWindow.h"
#include "gis/CGisWorkspace.h"
#include "gis/prj/IGisProject.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CDraw.h"
#include "mouse/CScrOptSemaphoreLocker.h"
#include "mouse/IMouse.h"

CScrOptTrk::CScrOptTrk(CGisItemTrk* trk, const QPoint& point, IMouse* parent) : IScrOpt(parent), key(trk->getKey()) {
  setupUi(this);
  setOrigin(point);
  label->setFont(CMainWindow::self().getMapFont());
  CDraw::card(*label, trk->getInfoCard(true, false));
  adjustSize();

  toolProfile->setChecked(trk->hasUserFocus());

  bool isOnDevice = trk->isOnDevice();
  toolCut->setDisabled(isOnDevice);
  toolEdit->setDisabled(isOnDevice);
  toolReverse->setDisabled(isOnDevice);
  toolRange->setDisabled(isOnDevice);
  toolDelete->setDisabled(isOnDevice);
  toolEditDetails->setDisabled(isOnDevice);
  toolTags->setDisabled(isOnDevice);
  toolActivity->setDisabled(isOnDevice);
  toolColor->setDisabled(isOnDevice);
  toolScenario->setDisabled(isOnDevice);
  toolNogo->setDisabled(isOnDevice);
  toolAddElevation->setDisabled(isOnDevice);
  toolAddInfo->setDisabled(isOnDevice);
  toolCopyWithWpt->setEnabled(trk->getNumberOfAttachedWpt() != 0);
  toolNogo->setChecked(trk->isNogo());

  IGisProject* project = trk->getParentProject();
  if (project != nullptr) {
    toolCombine->setEnabled(project->getItemCountByType(IGisItem::eTypeTrk) > 1);
  }

  anchor = trk->getPointCloseBy(point);
  if ((anchor - point).manhattanLength() > 50) {
    anchor = point;
    toolCut->setEnabled(false);
  }

  moveTo(anchor.toPoint());
  show();

  connect(toolEditDetails, &QToolButton::clicked, this, &CScrOptTrk::slotEditDetails);
  connect(toolTags, &QToolButton::clicked, this, &CScrOptTrk::slotTags);
  connect(toolDelete, &QToolButton::clicked, this, &CScrOptTrk::slotDelete);
  connect(toolCopy, &QToolButton::clicked, this, &CScrOptTrk::slotCopy);
  connect(toolProfile, &QToolButton::toggled, this, &CScrOptTrk::slotProfile);
  connect(toolCut, &QToolButton::clicked, this, &CScrOptTrk::slotCut);
  connect(toolEdit, &QToolButton::clicked, this, &CScrOptTrk::slotEdit);
  connect(toolReverse, &QToolButton::clicked, this, &CScrOptTrk::slotReverse);
  connect(toolCombine, &QToolButton::clicked, this, &CScrOptTrk::slotCombine);
  connect(toolRange, &QToolButton::clicked, this, &CScrOptTrk::slotRange);
  connect(toolActivity, &QToolButton::clicked, this, &CScrOptTrk::slotActivity);
  connect(toolColor, &QToolButton::clicked, this, &CScrOptTrk::slotColor);
  connect(toolScenario, &QToolButton::clicked, this, &CScrOptTrk::slotScenario);
  connect(toolCopyWithWpt, &QToolButton::clicked, this, &CScrOptTrk::slotCopyWithWpt);
  connect(toolNogo, &QToolButton::clicked, this, &CScrOptTrk::slotNogo);
  connect(toolAddElevation, &QToolButton::clicked, this, &CScrOptTrk::slotAddElevation);
  connect(toolAddInfo, &QToolButton::clicked, this, &CScrOptTrk::slotAddInfo);
  connect(toolToRoute, &QToolButton::clicked, this, &CScrOptTrk::slotToRoute);
  connect(toolToArea, &QToolButton::clicked, this, &CScrOptTrk::slotToArea);

  connect(label, &QLabel::linkActivated, this, &CScrOptTrk::slotLinkActivated);

  // reset user focus if the track has it
  trk->setMouseFocusByPoint(NOPOINT, CGisItemTrk::eFocusMouseMove, "CScrOptTrk");
  trk->setMouseFocusByPoint(point, CGisItemTrk::eFocusMouseClick, "CScrOptTrk");
}

CScrOptTrk::~CScrOptTrk() {}

void CScrOptTrk::slotDelete() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().delItemByKey(key);
  close();
}

void CScrOptTrk::slotCopy() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().copyItemByKey(key);
  close();
}

void CScrOptTrk::slotEditDetails() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().editItemByKey(key);
  close();
}

void CScrOptTrk::slotProfile(bool on) {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().focusTrkByKey(on, key);
  close();
}

void CScrOptTrk::slotCut() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().cutTrkByKey(key);
  close();
}

void CScrOptTrk::slotEdit() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().editTrkByKey(key);
  close();
}

void CScrOptTrk::slotReverse() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().reverseTrkByKey(key);
  close();
}

void CScrOptTrk::slotCombine() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().combineTrkByKey(key);
  close();
}

void CScrOptTrk::slotRange() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  mouse = nullptr;
  CGisWorkspace::self().rangeTrkByKey(key);
  close();
}

void CScrOptTrk::slotActivity() {
  CScrOptSemaphoreLocker lock(*this);
  const std::unique_ptr<QMenu> menu(CActivityTrk::getMenu(key, this));
  if (menu->exec(QCursor::pos()) != nullptr) {
    close();
  }
}

void CScrOptTrk::slotColor() {
  CScrOptSemaphoreLocker lock(*this);
  if (CGisWorkspace::self().colorTrkByKey({key})) {
    close();
  }
}

void CScrOptTrk::slotScenario() {
  CScrOptSemaphoreLocker lock(*this);
  const std::unique_ptr<QMenu> menu(CGisWorkspace::self().getScenarioMenu({key}, this));
  if (menu->exec(QCursor::pos()) != nullptr) {
    close();
  }
}

void CScrOptTrk::slotCopyWithWpt() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().copyTrkWithWptByKey(key);
  close();
}

void CScrOptTrk::slotNogo() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().toggleNogoItem(key);
  close();
}

void CScrOptTrk::slotAddElevation() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().addEleToWptTrkByKey({key});
  close();
}

void CScrOptTrk::slotAddInfo() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().addTrkInfoByKey(key);
  close();
}

void CScrOptTrk::slotToRoute() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().convertTrackToRoute(key);
  close();
}

void CScrOptTrk::slotToArea() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().convertTrackToArea(key);
  close();
}

void CScrOptTrk::slotTags() {
  CScrOptSemaphoreLocker lock(*this);
  hide();
  CGisWorkspace::self().tagItemsByKey({key});
  close();
}

void CScrOptTrk::draw(QPainter& p) {
  IGisItem* item = CGisWorkspace::self().getItemByKey(key);
  if (nullptr == item) {
    // not while a menu is open: its slot still uses this object
    if (isNotLocked()) {
      close();
    }
    return;
  }
  item->drawHighlight(p);

  CDraw::bubble(p, geometry(), anchor.toPoint());
}

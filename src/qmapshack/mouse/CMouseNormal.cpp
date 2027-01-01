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

#include "mouse/CMouseNormal.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "canvas/CPanelMover.h"
#include "gis/CGisDraw.h"
#include "gis/CGisWorkspace.h"
#include "gis/prj/IGisProject.h"
#include "gis/rte/CGisItemRte.h"
#include "gis/search/CGeoSearchWeb.h"
#include "gis/trk/CGisItemTrk.h"
#include "mouse/CMouseAdapter.h"
#include "mouse/CScrOptUnclutter.h"
#include "poi/IPoiFile.h"
#include "realtime/CRtWorkspace.h"
#include "widgets/CFadingIcon.h"

namespace {
constexpr qint32 kMaxHighlights = 8;
}

CMouseNormal::CMouseNormal(CGisDraw* gis, CCanvas* canvas, CMouseAdapter* mouse) : IMouse(gis, canvas, mouse) {
  cursor = QCursor(QPixmap(":/cursors/cursorMoveMap.png"), 0, 0);
  screenUnclutter = new CScrOptUnclutter(this);
}

CMouseNormal::~CMouseNormal() {
  // the canvas deletes it: ~IScrOpt() would call unfocus() of this object
  screenUnclutter->hide();
}

QString CMouseNormal::poiActionName(const IPoiItem& poi) {
  // One arg() call: a chained one would read a %2 in the name as its own marker.
  if (0 != poi.key) {
    return QString("actionAddPoi_%1_%2").arg(poi.file, QString::number(poi.key));
  }
  return QString("actionAddPoi_%1_%2_%3")
      .arg(poi.name, QString::number(poi.pos.y() * RAD_TO_DEG, 'f', 6),
           QString::number(poi.pos.x() * RAD_TO_DEG, 'f', 6));
}

void CMouseNormal::stopTracking() const {
  const IGisItem::key_t& key = CGisItemTrk::getKeyUserFocus();
  if (!key.item.isEmpty()) {
    CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(CGisWorkspace::self().getItemByKey(key));
    if (trk != nullptr) {
      trk->setMouseFocusByPoint(NOPOINT, CGisItemTrk::eFocusMouseMove, "CMouseNormal");
    }
  }
}

void CMouseNormal::unfocus() { resetState(); }

void CMouseNormal::rightButtonDown(const QPoint& point) {
  // right button cancels unclutter and item-options
  if (screenUnclutter->size() > 0 || !screenItemOption.isNull()) {
    resetState();
  }
  showContextMenu(point);
}

void CMouseNormal::longPress(const QPoint& point) {
  // longpress does not simulate right button, it just opens menu if
  // neiterh unclutter nor options are active
  if (screenUnclutter->size() == 0 && screenItemOption.isNull()) {
    showContextMenu(point);
  }
}

void CMouseNormal::mouseMoved(const QPoint& point) {
  switch (stateItemSel) {
    case eStateIdle:
      CGisWorkspace::self().mouseMove(point);
      CRtWorkspace::self().mouseMove(point);

    // break; skip break intentionally
    case eStateHooverSingle:
    case eStateHooverMultiple: {
      const IGisItem::key_t& keyTrk = CGisItemTrk::getKeyUserFocus();
      if (!keyTrk.item.isEmpty()) {
        CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(CGisWorkspace::self().getItemByKey(keyTrk));
        if (trk != nullptr) {
          trk->setMouseFocusByPoint(point, CGisItemTrk::eFocusMouseMove, "CMouseNormal");
        }
      }

      const IGisItem::key_t& keyRte = CGisItemRte::getKeyUserFocus();
      if (!keyRte.item.isEmpty()) {
        CGisItemRte* rte = dynamic_cast<CGisItemRte*>(CGisWorkspace::self().getItemByKey(keyRte));
        if (rte != nullptr) {
          rte->setMouseFocusByPoint(point, CGisItemRte::eFocusMouseMove, "CMouseNormal");
        }
      }
      break;
    }

    default:;
  }

  posPoiHighlight.clear();
  curPois.clear();
  canvas->findPoiCloseBy(point, curPois, posPoiHighlight);

  if (stateItemSel != eStateUnclutterMultiple) {
    // it would cover the list
    canvas->displayInfo(point);
  }
  canvas->update();
}

void CMouseNormal::mouseDragged(const QPoint& start, const QPoint& last, const QPoint& end) {
  // start to block map moving when a previous click
  // has triggered a selection of any kind
  if (stateItemSel < eStateNoMapMovePossible) {
    IMouse::mouseDragged(start, last, end);
  } else {
    mouseMoved(end);
  }
}

void CMouseNormal::leftClicked(const QPoint& point) {
  switch (stateItemSel) {
    case eStateIdle: {
      CGisWorkspace::self().slotWksItemSelectionReset();
      break;
    }

    case eStateHooverSingle: {
      stateItemSel = eStateIdle;

      IGisItem* item = CGisWorkspace::self().getItemByKey(screenUnclutter->getItemKey());
      if (nullptr != item) {
        scrollToItem(item);
        if (setScreenOption(point, item)) {
          stateItemSel = eStateShowItemOptions;
        }
        stopTracking();
      }
      break;
    }

    case eStateHooverMultiple: {
      screenUnclutter->open(point);
      timeListOpen.start();
      stateItemSel = eStateUnclutterMultiple;
      stopTracking();
      break;
    }

    case eStateUnclutterMultiple: {
      if (timeListOpen.elapsed() < QApplication::doubleClickInterval() &&
          (point - screenUnclutter->getOrigin()).manhattanLength() <=
              QGuiApplication::styleHints()->mouseDoubleClickDistance()) {
        // second click of a double click, the list can be below the mouse
        break;
      }
      const CScrOptUnclutter::item_t* scrOpt = screenUnclutter->selectItem(point);
      if (scrOpt != nullptr) {
        IGisItem* item = CGisWorkspace::self().getItemByKey(scrOpt->key);
        screenUnclutter->clear();  // CAUTION!! this will delete the object scrOpt is pointing to.
        scrOpt = nullptr;
        if (item) {
          scrollToItem(item);
          if (setScreenOption(screenUnclutter->getOrigin(), item)) {
            stateItemSel = eStateShowItemOptions;
            break;
          }
        }
      }
      resetState();
      CGisWorkspace::self().slotWksItemSelectionReset();
      break;
    }

    case eStateShowItemOptions: {
      resetState();
      CGisWorkspace::self().slotWksItemSelectionReset();
      break;
    }
  }

  canvas->update();
}

void CMouseNormal::doubleClicked(const QPoint& point) {
  if (stateItemSel == eStateIdle) {
    const IGisItem::key_t& keyTrk = CGisItemTrk::getKeyUserFocus();
    CGisWorkspace::self().focusTrkByKey(false, keyTrk);

    const IGisItem::key_t& keyRte = CGisItemRte::getKeyUserFocus();
    CGisWorkspace::self().focusRteByKey(false, keyRte);
  }
}

void CMouseNormal::scaleChanged() { resetState(); }

void CMouseNormal::wheelZoomed() { resetState(); }

void CMouseNormal::resetState() {
  screenUnclutter->clear();
  if (!screenItemOption.isNull() && screenItemOption->isNotLocked()) {
    screenItemOption->close();
  }
  stateItemSel = eStateIdle;
  canvas->update();
}

void CMouseNormal::scrollToItem(IGisItem* item) {
  QTreeWidget* treeWidget = item->treeWidget();
  // block signals as this is an internal
  // change and no user interaction with
  // the tree widget
  treeWidget->blockSignals(true);
  treeWidget->collapseAll();
  treeWidget->setCurrentItem(item);
  treeWidget->scrollToItem(item, QAbstractItemView::PositionAtCenter);
  treeWidget->blockSignals(false);
}

bool CMouseNormal::setScreenOption(const QPoint& pt, IGisItem* item) {
  CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(item);
  if (trk && trk->setMouseFocusByPoint(pt, CGisItemTrk::eFocusMouseClick, "CMouseNormal") == NOPOINTF) {
    new CFadingIcon(pt, "://icons/48x48/NotPossible.png", canvas);
    return false;
  }

  delete screenItemOption;
  screenItemOption = item->getScreenOptions(pt, this);

  return !screenItemOption.isNull();
}

void CMouseNormal::draw(QPainter& p, CCanvas::redraw_e needsRedraw, const QRect& rect) {
  // no mouse interaction while gis thread is running
  if (gis->isRunning()) {
    return;
  }

  switch (stateItemSel) {
    case eStateIdle:
    case eStateHooverSingle:
    case eStateHooverMultiple: {
      const QImage& iconHighlight = IPoiFile::iconHighlight();
      for (QPointF pos : posPoiHighlight) {
        gis->convertRad2Px(pos);
        QRectF r = iconHighlight.rect();
        r.moveCenter(pos);
        p.drawImage(r, iconHighlight);
      }

      /*
          Collect and draw items close to the last mouse position in the draw method.

          This might be a bit odd but there are two reasons:

          1) Multiple update events are combined by the event loop. Thus multiple mouse move
             events are reduced to a single paint event. As getItemsByPos() is quite cycle
             intense this seems like a good idea.

          2) The list of items passed back by getItemsByPos() must not be stored. That is why
             the list has to be generated within the draw handler to access the item's drawHighlight()
             method.

       */
      screenUnclutter->clear();

      QList<IGisItem*> items;
      CGisWorkspace::self().getItemsByPos(mouse->getPoint(), items);

      if (items.empty()) {
        stateItemSel = eStateIdle;
        break;
      }

      for (IGisItem* item : std::as_const(items)) {
        // many tracks on the same road would slow down the mouse
        if (screenUnclutter->size() < kMaxHighlights) {
          item->drawHighlight(p);
        }
        screenUnclutter->addItem(item);
      }

      stateItemSel = (screenUnclutter->size() == 1) ? eStateHooverSingle : eStateHooverMultiple;
      break;
    }

    case eStateUnclutterMultiple: {
      screenUnclutter->draw(p);
      break;
    }

    case eStateShowItemOptions: {
      if (screenItemOption.isNull()) {
        stateItemSel = eStateIdle;
        break;
      }

      // the screen option might not be destroyed yet, but already hidden
      if (screenItemOption->isVisible()) {
        screenItemOption->draw(p);
      }
      break;
    }

    default:;
  }
}

void CMouseNormal::slotAddPoi(const IPoiItem& poi) const {
  CGisWorkspace::self().addPoiAsWpt(poi);
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotAddWpt() const {
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);
  pt *= RAD_TO_DEG;

  CGisWorkspace::self().addWptByPos(pt);
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotAddTrk() const {
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  canvas->setMouseEditTrk(pt);
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotAddRte() const {
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  canvas->setMouseEditRte(pt);
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotAddArea() const {
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  canvas->setMouseEditArea(pt);
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotRuler() const {
  canvas->setMouseRuler();
  canvas->slotTriggerCompleteUpdate(CCanvas::eRedrawGis);
}

void CMouseNormal::slotCopyPosition() const {
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  QString position;
  IUnit::degToStr(pt.x() * RAD_TO_DEG, pt.y() * RAD_TO_DEG, position);

  QClipboard* clipboard = QApplication::clipboard();
  clipboard->setText(position);
}

void CMouseNormal::slotCopyPositionGrid() const {
  QString position;
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  canvas->convertGridPos2Str(pt * RAD_TO_DEG, position, true);

  QClipboard* clipboard = QApplication::clipboard();
  clipboard->setText(position);
}

void CMouseNormal::slotSelectArea() const { canvas->setMouseSelect(); }

void CMouseNormal::showContextMenu(const QPoint& point) {
  QMenu menu(canvas);
  if (curPois.count() > 0 && curPois.count() <= 5) {
    for (IPoiItem poi : curPois) {
      menu.addAction(QIcon("://icons/AddWpt.svgt"), tr("Add POI %1 as Waypoint").arg(poi.name), this,
                     [this, poi] { slotAddPoi(poi); })
          ->setObjectName(poiActionName(poi));
    }
  } else if (curPois.count() > 5) {
    menu.addAction(QIcon("://icons/AddWpt.svgt"), tr("Zoom in to add POIs as Waypoints"))
        ->setObjectName("actionZoomInForPois");
  }
  QPointF pt = mouse->getPoint();
  gis->convertPx2Rad(pt);

  menu.addAction(QIcon("://icons/AddWpt.svgt"), tr("Add Waypoint"), this, &CMouseNormal::slotAddWpt)
      ->setObjectName("actionAddWpt");
  menu.addAction(QIcon("://icons/AddTrk.svgt"), tr("Add Track"), this, &CMouseNormal::slotAddTrk)
      ->setObjectName("actionAddTrk");
  menu.addAction(QIcon("://icons/AddRte.svgt"), tr("Add Route"), this, &CMouseNormal::slotAddRte)
      ->setObjectName("actionAddRte");
  menu.addAction(QIcon("://icons/AddArea.svgt"), tr("Add Area"), this, &CMouseNormal::slotAddArea)
      ->setObjectName("actionAddArea");
  menu.addSeparator();
  menu.addAction(QIcon("://icons/CSrcDistance.svgt"), tr("Ruler"), this, &CMouseNormal::slotRuler)
      ->setObjectName("actionRuler");
  menu.addSeparator();
  menu.addAction(QIcon("://icons/SelectArea.svgt"), tr("Select Items On Map"), this, &CMouseNormal::slotSelectArea)
      ->setObjectName("actionSelectArea");
  menu.addSeparator();
  menu.addMenu(CGeoSearchWeb::self().getMenu(pt * RAD_TO_DEG, &menu));
  menu.addAction(QIcon("://icons/CopyPosition.svgt"), tr("Copy position"), this, &CMouseNormal::slotCopyPosition)
      ->setObjectName("actionCopyPosition");
  menu.addAction(QIcon("://icons/CopyGrid.svgt"), tr("Copy position (Grid)"), this, &CMouseNormal::slotCopyPositionGrid)
      ->setObjectName("actionCopyPositionGrid");
  if (CPanelMover::hasAnyUserPlace()) {
    menu.addSeparator();
    QAction* action = CMainWindow::self().getResetPanelPositionsAction();
    action->setEnabled(true);
    menu.addAction(action);
  }

  QPoint p = canvas->mapToGlobal(point);
  menu.exec(p);
}

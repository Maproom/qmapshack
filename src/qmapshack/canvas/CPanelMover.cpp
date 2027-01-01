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

#include "canvas/CPanelMover.h"

#include <QAction>
#include <QApplication>
#include <QMouseEvent>
#include <QTimer>
#include <QWidget>

#include "helpers/CSettings.h"

// The group of all panels in the settings.
constexpr const char* kGroup = "Canvas/Panels";

CPanelMover::CPanelMover(QWidget& panel, const QString& key)
    : QObject(&panel),
      panel(panel),
      group(QString("%1/%2").arg(kGroup, key)),
      toolTip(tr("Drag to move. Right-click for the default position.")) {
  actionDefaultPosition = new QAction(QIcon("://icons/PanelReset.svgt"), tr("Default Position"), this);
  actionDefaultPosition->setObjectName("actionDefaultPosition");
  connect(actionDefaultPosition, &QAction::triggered, this, [this]() {
    SETTINGS;
    cfg.remove(group);
    emit sigMoved();
  });

  if (panel.contextMenuPolicy() == Qt::DefaultContextMenu) {
    panel.addAction(actionDefaultPosition);
    panel.setContextMenuPolicy(Qt::ActionsContextMenu);
  }

  panel.setToolTip(toolTip);
  panel.setCursor(Qt::SizeAllCursor);
  panel.installEventFilter(this);
}

void CPanelMover::place(const QPoint& posDefault) {
  if (isDragged) {
    return;
  }
  const bool isUserPlace = hasUserPlace();
  actionDefaultPosition->setEnabled(isUserPlace);
  if (isUserPlace) {
    moveToUserPlace();
  } else {
    panel.move(posDefault);
  }
}

bool CPanelMover::hasUserPlace() const {
  SETTINGS;
  return cfg.contains(group + "/corner");
}

void CPanelMover::resetAll() {
  SETTINGS;
  cfg.remove(kGroup);
}

bool CPanelMover::hasAnyUserPlace() {
  SETTINGS;
  cfg.beginGroup(kGroup);
  return !cfg.childGroups().isEmpty();
}

void CPanelMover::setContentArea(const std::function<bool(const QPoint&)>& isContent,
                                 const std::function<bool()>& canDrag, const QString& toolTip) {
  this->isContent = isContent;
  canDragContent = canDrag;
  toolTipContent = toolTip;
}

bool CPanelMover::eventFilter(QObject* watched, QEvent* e) {
  switch (e->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
      return mousePress(*static_cast<QMouseEvent*>(e));

    case QEvent::MouseMove:
      return mouseMove(*static_cast<QMouseEvent*>(e));

    case QEvent::MouseButtonRelease:
      return mouseRelease(*static_cast<QMouseEvent*>(e));

    case QEvent::Wheel:
      if (isContent) {
        const QPoint& pos = static_cast<QWheelEvent*>(e)->position().toPoint();
        if (!isContent(pos)) {
          // ignored, so Qt sends it to the canvas
          e->ignore();
          return true;
        }
        // the cursor depends on the zoom, which the panel changes after this filter
        QTimer::singleShot(0, this, [this, pos]() { showHint(pos, false); });
      }
      break;

    case QEvent::Resize:
      // a panel at the right or bottom keeps the distance of its far edge
      if (!isDragged && hasUserPlace()) {
        moveToUserPlace();
      }
      break;

    case QEvent::ContextMenu:
      // a menu would take the release that ends the drag
      return QGuiApplication::mouseButtons().testFlag(Qt::LeftButton);

    case QEvent::Hide:
      // there won't be a release
      isPressed = false;
      isDragged = false;
      break;

    default:
      break;
  }
  return QObject::eventFilter(watched, e);
}

bool CPanelMover::mousePress(const QMouseEvent& e) {
  if (e.button() != Qt::LeftButton) {
    // the right button opens the panel's menu, not the one of the map below
    return e.button() == Qt::RightButton;
  }
  const QPoint& pos = e.position().toPoint();
  showHint(pos, true);
  if (isContent && isContent(pos)) {
    isPressed = false;
    return false;
  }
  posPress = pos;
  isPressed = true;
  isDragged = false;
  return true;
}

bool CPanelMover::mouseMove(const QMouseEvent& e) {
  if (!isPressed || !(e.buttons() & Qt::LeftButton)) {
    if (e.buttons() == Qt::NoButton) {
      showHint(e.position().toPoint(), false);
    }
    return false;
  }
  const QPoint& delta = e.position().toPoint() - posPress;
  if (!isDragged && delta.manhattanLength() < QApplication::startDragDistance()) {
    return true;
  }
  if (!isDragged) {
    isDragged = true;
    panel.raise();
  }
  moveInside(panel.pos() + delta);
  return true;
}

bool CPanelMover::mouseRelease(const QMouseEvent& e) {
  if (e.button() != Qt::LeftButton) {
    return e.button() == Qt::RightButton;
  }
  showHint(e.position().toPoint(), false);
  if (!isPressed) {
    return false;
  }
  isPressed = false;
  if (isDragged) {
    isDragged = false;
    saveUserPlace();
    emit sigMoved();
  }
  return true;
}

void CPanelMover::showHint(const QPoint& pos, bool isButtonDown) {
  if (!isContent) {
    return;
  }
  if (!isContent(pos)) {
    panel.setToolTip(toolTip);
    panel.setCursor(Qt::SizeAllCursor);
    return;
  }
  panel.setToolTip(toolTipContent);
  if (!canDragContent()) {
    panel.setCursor(Qt::PointingHandCursor);
  } else {
    panel.setCursor(isButtonDown ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
  }
}

void CPanelMover::moveToUserPlace() {
  SETTINGS;
  const qint32 corner = cfg.value(group + "/corner").toInt();
  const QPoint& distance = cfg.value(group + "/distance").toPoint();

  const QWidget& canvas = *panel.parentWidget();
  QPoint pos = distance;
  if (corner == Qt::TopRightCorner || corner == Qt::BottomRightCorner) {
    pos.setX(canvas.width() - panel.width() - distance.x());
  }
  if (corner == Qt::BottomLeftCorner || corner == Qt::BottomRightCorner) {
    pos.setY(canvas.height() - panel.height() - distance.y());
  }
  moveInside(pos);
}

void CPanelMover::moveInside(const QPoint& pos) {
  const QWidget& canvas = *panel.parentWidget();
  // the top left corner stays visible if the panel is larger than the canvas
  const qint32 x = qMax(0, qMin(pos.x(), canvas.width() - panel.width()));
  const qint32 y = qMax(0, qMin(pos.y(), canvas.height() - panel.height()));
  panel.move(x, y);
}

void CPanelMover::saveUserPlace() const {
  const QWidget& canvas = *panel.parentWidget();
  const QRect& rect = panel.geometry();
  const bool isRight = rect.center().x() > canvas.width() / 2;
  const bool isBottom = rect.center().y() > canvas.height() / 2;

  const Qt::Corner corner = isBottom ? (isRight ? Qt::BottomRightCorner : Qt::BottomLeftCorner)
                                     : (isRight ? Qt::TopRightCorner : Qt::TopLeftCorner);
  const QPoint distance(isRight ? canvas.width() - panel.width() - rect.x() : rect.x(),
                        isBottom ? canvas.height() - panel.height() - rect.y() : rect.y());

  SETTINGS;
  cfg.setValue(group + "/corner", qint32(corner));
  cfg.setValue(group + "/distance", distance);
}

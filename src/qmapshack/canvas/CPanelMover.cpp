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

#include <QApplication>
#include <QMouseEvent>
#include <QWidget>

#include "helpers/CSettings.h"

/// Space [px] between panel and edge of the canvas, room for the frame the canvas draws around a label.
constexpr qint32 kMargin = 5;

CPanelMover::CPanelMover(QWidget& panel, const QString& key)
    : QObject(&panel), panel(panel), group("Canvas/Panels/" + key) {
  panel.installEventFilter(this);
}

void CPanelMover::place(const QPoint& posDefault) {
  if (isDragged) {
    return;
  }
  if (hasUserPlace()) {
    moveToUserPlace();
  } else {
    panel.move(posDefault);
  }
}

bool CPanelMover::hasUserPlace() const {
  SETTINGS;
  return cfg.contains(group + "/corner");
}

bool CPanelMover::eventFilter(QObject* watched, QEvent* e) {
  switch (e->type()) {
    case QEvent::MouseButtonPress:
      return mousePress(*static_cast<QMouseEvent*>(e));

    case QEvent::MouseMove:
      return mouseMove(*static_cast<QMouseEvent*>(e));

    case QEvent::MouseButtonRelease:
      return mouseRelease(*static_cast<QMouseEvent*>(e));

    case QEvent::Resize:
      // a panel at the right or bottom keeps the distance of its far edge
      if (!isDragged && hasUserPlace()) {
        moveToUserPlace();
      }
      break;

    default:
      break;
  }
  return QObject::eventFilter(watched, e);
}

bool CPanelMover::mousePress(const QMouseEvent& e) {
  if (e.button() != Qt::LeftButton) {
    return false;
  }
  posPress = e.position().toPoint();
  isPressed = true;
  isDragged = false;
  return true;
}

bool CPanelMover::mouseMove(const QMouseEvent& e) {
  if (!isPressed || !(e.buttons() & Qt::LeftButton)) {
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
  if (!isPressed || e.button() != Qt::LeftButton) {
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
  QWidget& canvas = *panel.parentWidget();
  // the top left corner stays visible if the panel is larger than the canvas
  const qint32 x = qMax(kMargin, qMin(pos.x(), canvas.width() - panel.width() - kMargin));
  const qint32 y = qMax(kMargin, qMin(pos.y(), canvas.height() - panel.height() - kMargin));
  panel.move(x, y);
  // the frame around a label is drawn by the canvas
  canvas.update();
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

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

// All panels in the settings.
constexpr const char* kSettingsGroup = "Canvas/Panels";

// An edge snaps within this distance [px]; more than kGap, so panels put edge to edge snap, too.
constexpr qint32 kSnapDistance = 12;
// Space [px] between two panels side by side.
constexpr qint32 kGap = 10;
// Space [px] between a panel and the edge of the canvas.
constexpr qint32 kMargin = 15;

namespace {
qint32 beginOf(const QRect& rect, Qt::Orientation axis) { return axis == Qt::Horizontal ? rect.x() : rect.y(); }
qint32 lengthOf(const QRect& rect, Qt::Orientation axis) {
  return axis == Qt::Horizontal ? rect.width() : rect.height();
}

// What a panel is snapped to, in the settings.
QString snapSettingsGroup(const QString& key, Qt::Orientation axis) {
  return QString("%1/%2/%3").arg(kSettingsGroup, key, axis == Qt::Horizontal ? "snapX" : "snapY");
}

QWidget* createGuide(QWidget& canvas, const QRect& rect) {
  QWidget* guide = new QWidget(&canvas);
  guide->setAttribute(Qt::WA_TransparentForMouseEvents);
  guide->setBackgroundRole(QPalette::Highlight);
  guide->setAutoFillBackground(true);
  guide->setGeometry(rect);
  guide->show();
  return guide;
}
}  // namespace

CPanelMover::CPanelMover(QWidget& panel, const QString& key, qint32 shadow)
    : QObject(&panel),
      panel(panel),
      shadow(shadow),
      key(key),
      settingsGroup(QString("%1/%2").arg(kSettingsGroup, key)),
      toolTip(tr("Drag to move, with Ctrl it does not snap to other panels. Right-click for the default position.")) {
  actionDefaultPosition = new QAction(QIcon("://icons/PanelReset.svgt"), tr("Default Position"), this);
  actionDefaultPosition->setObjectName("actionDefaultPosition");
  connect(actionDefaultPosition, &QAction::triggered, this, &CPanelMover::resetPlace);

  if (panel.contextMenuPolicy() == Qt::DefaultContextMenu) {
    panel.addAction(actionDefaultPosition);
    panel.setContextMenuPolicy(Qt::ActionsContextMenu);
  }

  panel.setToolTip(toolTip);
  panel.setCursor(Qt::SizeAllCursor);
  panel.installEventFilter(this);
}

CPanelMover::~CPanelMover() { removeGuides(); }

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
  return cfg.contains(settingsGroup + "/corner");
}

void CPanelMover::resetPlace() {
  saveFollowerPlaces();

  SETTINGS;
  const QList<CPanelMover*>& movers = otherMovers();
  for (const CPanelMover* mover : movers) {
    for (Qt::Orientation axis : {Qt::Horizontal, Qt::Vertical}) {
      if (mover->followChain(axis).value(1) == key) {
        cfg.remove(snapSettingsGroup(mover->key, axis));
      }
    }
  }
  cfg.remove(settingsGroup);
  emit sigPlaceChanged();
}

void CPanelMover::resetAll() {
  SETTINGS;
  cfg.remove(kSettingsGroup);
}

bool CPanelMover::hasAnyUserPlace() {
  SETTINGS;
  cfg.beginGroup(kSettingsGroup);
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
      moveFollowers();
      break;

    case QEvent::Move:
    case QEvent::Show:
      moveFollowers();
      break;

    case QEvent::ContextMenu:
      // a menu would take the release that ends the drag
      return QGuiApplication::mouseButtons().testFlag(Qt::LeftButton);

    case QEvent::Hide:
      // there won't be a release
      cancelDrag();
      moveFollowers();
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
  posGrab = pos;
  isPressed = true;
  isDragged = false;
  return true;
}

bool CPanelMover::mouseMove(const QMouseEvent& e) {
  if (!isPressed || !(e.buttons() & Qt::LeftButton)) {
    if (e.buttons() == Qt::NoButton) {
      // the release might have gone to a dialog
      cancelDrag();
      showHint(e.position().toPoint(), false);
    }
    return false;
  }
  const QPoint& delta = e.position().toPoint() - posGrab;
  if (!isDragged && delta.manhattanLength() < QApplication::startDragDistance()) {
    return true;
  }
  if (!isDragged) {
    isDragged = true;
    panel.raise();
  }
  moveWithinCanvas(panel.pos() + delta);
  removeGuides();
  for (axis_t& axis : axes) {
    axis.snap.reset();
  }
  if (!e.modifiers().testFlag(Qt::ControlModifier)) {
    snapToNearest();
  }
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
    removeGuides();
    savePlace();
    saveFollowerPlaces();
    saveSnaps();
    emit sigPlaceChanged();
  }
  return true;
}

void CPanelMover::cancelDrag() {
  isPressed = false;
  isDragged = false;
  removeGuides();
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
  const qint32 corner = cfg.value(settingsGroup + "/corner").toInt();
  const QPoint& distance = cfg.value(settingsGroup + "/distance").toPoint();

  const QWidget& canvas = *panel.parentWidget();
  QPoint pos = distance;
  if (corner == Qt::TopRightCorner || corner == Qt::BottomRightCorner) {
    pos.setX(canvas.width() - panel.width() - distance.x());
  }
  if (corner == Qt::BottomLeftCorner || corner == Qt::BottomRightCorner) {
    pos.setY(canvas.height() - panel.height() - distance.y());
  }

  for (Qt::Orientation axis : {Qt::Horizontal, Qt::Vertical}) {
    const auto& [followed, alignment] = findFollowedPanel(axis);
    if (followed == nullptr) {
      continue;
    }
    const qint32 begin = alignedBegin(followed->visibleRect(), alignment, axis) - shadow;
    if (axis == Qt::Horizontal) {
      pos.setX(begin);
    } else {
      pos.setY(begin);
    }
  }
  moveWithinCanvas(pos);
}

void CPanelMover::moveWithinCanvas(const QPoint& pos) {
  const QWidget& canvas = *panel.parentWidget();
  // the top left corner stays visible if the panel is larger than the canvas
  const qint32 x = qMax(0, qMin(pos.x(), canvas.width() - panel.width()));
  const qint32 y = qMax(0, qMin(pos.y(), canvas.height() - panel.height()));
  panel.move(x, y);
}

QRect CPanelMover::visibleRect() const { return panel.geometry().adjusted(shadow, shadow, -shadow, -shadow); }

qint32 CPanelMover::alignedBegin(const QRect& target, Alignment alignment, Qt::Orientation axis) const {
  const qint32 begin = beginOf(target, axis);
  const qint32 end = begin + lengthOf(target, axis);
  const qint32 length = lengthOf(visibleRect(), axis);
  switch (alignment) {
    case Alignment::eEnd:
      return end - length;
    case Alignment::eAfter:
      return end + kGap;
    case Alignment::eBefore:
      return begin - kGap - length;
    default:
      return begin;
  }
}

std::optional<CPanelMover::snap_t> CPanelMover::findNearestSnap(Qt::Orientation axis) const {
  const QRect& rect = visibleRect();
  std::optional<snap_t> nearest;
  const auto consider = [&](const QString& targetKey, const QRect& target, Alignment alignment) {
    const qint32 shift = alignedBegin(target, alignment, axis) - beginOf(rect, axis);
    if (qAbs(shift) <= kSnapDistance && (!nearest || qAbs(shift) < qAbs(nearest->shift))) {
      nearest = {shift, alignment, target, targetKey};
    }
  };

  const Qt::Orientation across = axis == Qt::Horizontal ? Qt::Vertical : Qt::Horizontal;
  const QList<CPanelMover*>& movers = otherMovers();
  for (const CPanelMover* mover : movers) {
    if (mover->panel.isHidden() || mover->isFollowing(*this, axis)) {
      continue;
    }
    const QRect& target = mover->visibleRect();
    consider(mover->key, target, Alignment::eBegin);
    consider(mover->key, target, Alignment::eEnd);
    if (beginOf(rect, across) < beginOf(target, across) + lengthOf(target, across) &&
        beginOf(target, across) < beginOf(rect, across) + lengthOf(rect, across)) {
      consider(mover->key, target, Alignment::eAfter);
      consider(mover->key, target, Alignment::eBefore);
    }
  }
  const QRect& inner = panel.parentWidget()->rect().adjusted(kMargin, kMargin, -kMargin, -kMargin);
  consider("", inner, Alignment::eBegin);
  consider("", inner, Alignment::eEnd);
  return nearest;
}

void CPanelMover::snapToNearest() {
  QPoint pos = panel.pos();
  for (axis_t& axis : axes) {
    axis.snap = findNearestSnap(axis.orientation);
    if (axis.snap) {
      pos += axis.orientation == Qt::Horizontal ? QPoint(axis.snap->shift, 0) : QPoint(0, axis.snap->shift);
    }
  }
  moveWithinCanvas(pos);

  constexpr qint32 kWidth = 2;
  const QRect& rect = visibleRect();
  for (axis_t& axis : axes) {
    if (!axis.snap) {
      continue;
    }
    const bool isAtBegin = axis.snap->alignment == Alignment::eBegin || axis.snap->alignment == Alignment::eAfter;
    const qint32 line =
        beginOf(rect, axis.orientation) + (isAtBegin ? 0 : lengthOf(rect, axis.orientation)) - kWidth / 2;
    const QRect& span = rect.united(axis.snap->target);
    axis.guide = createGuide(*panel.parentWidget(), axis.orientation == Qt::Horizontal
                                                        ? QRect(line, span.y(), kWidth, span.height())
                                                        : QRect(span.x(), line, span.width(), kWidth));
  }
}

void CPanelMover::removeGuides() {
  for (axis_t& axis : axes) {
    delete axis.guide;
  }
}

QList<CPanelMover*> CPanelMover::otherMovers() const {
  QList<CPanelMover*> movers = panel.parentWidget()->findChildren<CPanelMover*>();
  movers.removeAll(this);
  return movers;
}

QStringList CPanelMover::followChain(Qt::Orientation axis) const {
  SETTINGS;
  QStringList chain;
  QString next = key;
  // the settings might have a loop
  while (!next.isEmpty() && !chain.contains(next)) {
    chain << next;
    next = cfg.value(snapSettingsGroup(next, axis) + "/panel").toString();
  }
  return chain;
}

std::pair<const CPanelMover*, CPanelMover::Alignment> CPanelMover::findFollowedPanel(Qt::Orientation axis) const {
  SETTINGS;
  const QStringList& chain = followChain(axis);
  const QList<CPanelMover*>& movers = otherMovers();
  for (qint32 i = 1; i < chain.size(); ++i) {
    for (const CPanelMover* mover : movers) {
      if (mover->key == chain[i] && !mover->panel.isHidden()) {
        // the one before is this panel, or a hidden one this panel takes the place of
        const qint32 alignment = cfg.value(snapSettingsGroup(chain[i - 1], axis) + "/alignment").toInt();
        return {mover, Alignment(alignment)};
      }
    }
  }
  return {nullptr, Alignment::eBegin};
}

bool CPanelMover::isFollowing(const CPanelMover& other, Qt::Orientation axis) const {
  return &other != this && followChain(axis).contains(other.key);
}

bool CPanelMover::isFollowing(const CPanelMover& other) const {
  return isFollowing(other, Qt::Horizontal) || isFollowing(other, Qt::Vertical);
}

void CPanelMover::moveFollowers() {
  const QList<CPanelMover*>& movers = otherMovers();
  for (CPanelMover* mover : movers) {
    if (!mover->isDragged && mover->isFollowing(*this)) {
      mover->moveToUserPlace();
    }
  }
}

void CPanelMover::savePlace() const {
  const QWidget& canvas = *panel.parentWidget();
  const QRect& rect = panel.geometry();
  const bool isRight = rect.center().x() > canvas.width() / 2;
  const bool isBottom = rect.center().y() > canvas.height() / 2;

  const Qt::Corner corner = isBottom ? (isRight ? Qt::BottomRightCorner : Qt::BottomLeftCorner)
                                     : (isRight ? Qt::TopRightCorner : Qt::TopLeftCorner);
  const QPoint distance(isRight ? canvas.width() - panel.width() - rect.x() : rect.x(),
                        isBottom ? canvas.height() - panel.height() - rect.y() : rect.y());

  SETTINGS;
  cfg.setValue(settingsGroup + "/corner", qint32(corner));
  cfg.setValue(settingsGroup + "/distance", distance);
}

void CPanelMover::saveFollowerPlaces() const {
  const QList<CPanelMover*>& movers = otherMovers();
  for (const CPanelMover* mover : movers) {
    if (mover->isFollowing(*this)) {
      mover->savePlace();
    }
  }
}

void CPanelMover::saveSnaps() const {
  SETTINGS;
  for (const axis_t& axis : axes) {
    cfg.beginGroup(snapSettingsGroup(key, axis.orientation));
    if (axis.snap && !axis.snap->targetKey.isEmpty()) {
      cfg.setValue("panel", axis.snap->targetKey);
      cfg.setValue("alignment", qint32(axis.snap->alignment));
    } else {
      cfg.remove("");
    }
    cfg.endGroup();
  }
}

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

#ifndef CPANELMOVER_H
#define CPANELMOVER_H

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <functional>
#include <optional>
#include <utility>

class QAction;
class QMouseEvent;
class QWidget;

/**
   @brief Lets the user drag a panel on the canvas.

   While dragged, the panel's edges snap to the ones of other panels and to a margin of the canvas. Ctrl switches this
   off.

   The place is stored as distance to the nearest corner of the canvas. It counts for all views and tracks.
   A panel snapped to another one follows it: if that one moves or changes its size, the panel stays aligned.
 */
class CPanelMover : public QObject {
  Q_OBJECT
 public:
  /**
     @param panel   a child widget of the canvas, it owns the mover
     @param key     the panel's name in the settings
     @param shadow  space [px] between the edges of the widget and the visible ones
   */
  CPanelMover(QWidget& panel, const QString& key, qint32 shadow = 0);
  ~CPanelMover() override;

  /** @brief Move the panel to the user's place, or to @p posDefault if there is none */
  void place(const QPoint& posDefault);

  /** @return true if the user has chosen a place for the panel */
  bool hasUserPlace() const;

  /** @return true if the panel is snapped to @p other, directly or by panels in between */
  bool isFollowing(const CPanelMover& other, Qt::Orientation axis) const;

  /** @brief Forget the user's places of all panels; the caller places them again */
  static void resetAll();
  /** @return true if the user has chosen a place for any panel */
  static bool hasAnyUserPlace();

  /**
     @brief Leave the left button and the wheel to the panel where @p isContent returns true

     Elsewhere on the panel the wheel goes to the canvas.

     @param isContent    gets the position in panel coordinates
     @param canDrag      returns true if dragging shifts the content, else it can only be clicked
     @param toolTip      shown there instead of the panel's tooltip
   */
  void setContentArea(const std::function<bool(const QPoint&)>& isContent, const std::function<bool()>& canDrag,
                      const QString& toolTip);

  /** @return the action to forget the user's place, for a panel with a context menu of its own */
  QAction* getActionDefaultPosition() const { return actionDefaultPosition; }

  bool eventFilter(QObject* watched, QEvent* e) override;

 signals:
  /** @brief The user has dropped the panel at a new place, or wants the default one back */
  void sigPlaceChanged();

 private:
  /** @brief How a panel is aligned to its target, begin is left or top; stored as number, do not reorder */
  enum class Alignment { eBegin, eEnd, eAfter, eBefore };

  struct snap_t {
    qint32 shift; /**< from the panel's place to the aligned one */
    Alignment alignment;
    QRect target;
    QString targetKey; /**< the key of the target's panel, empty for the canvas */
  };

  struct axis_t {
    const Qt::Orientation orientation;
    std::optional<snap_t> snap = {};
    QPointer<QWidget> guide = {}; /**< the line the panel is aligned to, a child of the canvas */
  };

  bool mousePress(const QMouseEvent& e);
  bool mouseMove(const QMouseEvent& e);
  bool mouseRelease(const QMouseEvent& e);
  /** @brief Show by cursor and tooltip what dragging does at @p pos */
  void showHint(const QPoint& pos, bool isButtonDown);
  /** @brief End a drag without storing the place */
  void cancelDrag();

  void moveToUserPlace();
  /** @brief Move the panel, but not out of the canvas */
  void moveWithinCanvas(const QPoint& pos);
  /** @brief Move only this panel to its default position, the ones snapped to it stay where they are */
  void resetPlace();
  void savePlace() const;
  void saveFollowerPlaces() const;
  void saveSnaps() const;

  /** @return the visible part of the panel in canvas coordinates */
  QRect visibleRect() const;
  /** @return left or top of the visible part if it is aligned to @p target */
  qint32 alignedBegin(const QRect& target, Alignment alignment, Qt::Orientation axis) const;
  std::optional<snap_t> findNearestSnap(Qt::Orientation axis) const;
  /** @brief Align the panel with the nearest edges and show the lines it is aligned to */
  void snapToNearest();
  void removeGuides();

  /** @return the movers of the other panels on the same canvas */
  QList<CPanelMover*> otherMovers() const;
  /** @return the key of this panel, of the one it is snapped to, and so on */
  QStringList followChain(Qt::Orientation axis) const;
  /** @return the next visible panel in the chain and how this one is aligned to it, or nullptr */
  std::pair<const CPanelMover*, Alignment> findFollowedPanel(Qt::Orientation axis) const;
  bool isFollowing(const CPanelMover& other) const;
  void moveFollowers();

  QWidget& panel;
  const qint32 shadow;
  const QString key;
  const QString settingsGroup;

  QAction* actionDefaultPosition;
  const QString toolTip;
  QString toolTipContent;
  std::function<bool(const QPoint&)> isContent;
  std::function<bool()> canDragContent;

  QPoint posGrab; /**< where the mouse holds the panel, in panel coordinates */
  axis_t axes[2] = {{Qt::Horizontal}, {Qt::Vertical}};
  bool isPressed = false;
  bool isDragged = false;
};

#endif  // CPANELMOVER_H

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
#include <functional>

class QAction;
class QMouseEvent;
class QWidget;

/**
   @brief Lets the user drag a panel on the canvas.

   The place is stored as distance to the nearest corner of the canvas. It counts for all views and tracks.
 */
class CPanelMover : public QObject {
  Q_OBJECT
 public:
  /**
     @param panel   a child widget of the canvas, it owns the mover
     @param key     the panel's name in the settings
   */
  CPanelMover(QWidget& panel, const QString& key);
  ~CPanelMover() override = default;

  /** @brief Move the panel to the user's place, or to @p posDefault if there is none */
  void place(const QPoint& posDefault);

  /** @return true if the user has chosen a place for the panel */
  bool hasUserPlace() const;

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
  void sigMoved();

 private:
  bool mousePress(const QMouseEvent& e);
  bool mouseMove(const QMouseEvent& e);
  bool mouseRelease(const QMouseEvent& e);
  /** @brief Show by cursor and tooltip what dragging does at @p pos */
  void showHint(const QPoint& pos, bool isButtonDown);

  void moveToUserPlace();
  /** @brief Move the panel, but not out of the canvas */
  void moveInside(const QPoint& pos);
  void saveUserPlace() const;

  QWidget& panel;
  const QString group; /**< the panel's group in the settings */

  QAction* actionDefaultPosition;
  const QString toolTip;
  QString toolTipContent;
  std::function<bool(const QPoint&)> isContent;
  std::function<bool()> canDragContent;

  QPoint posPress; /**< where the mouse holds the panel, in panel coordinates */
  bool isPressed = false;
  bool isDragged = false;
};

#endif  // CPANELMOVER_H

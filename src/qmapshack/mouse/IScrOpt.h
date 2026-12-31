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

#ifndef ISCROPT_H
#define ISCROPT_H

#include <QMouseEvent>
#include <QPointer>
#include <QSemaphore>
#include <QWidget>

class IMouse;
class QMouseEvent;

#define SCR_OPT_OFFSET 15

class IScrOpt : public QWidget {
 public:
  /** @brief Distance of a toolbar to the canvas' edge, room for the shadow. */
  static constexpr qint32 kMargin = 5;

  IScrOpt(IMouse* mouse);
  virtual ~IScrOpt();

  void setOrigin(const QPoint& pos) { origin = pos; }

  const QPoint& getOrigin() const { return origin; }

  /** @brief Draw the sheet below the option. A bubble draws one with a pointer instead. */
  virtual void draw(QPainter& p);

  bool isNotLocked() const { return semaphore.available(); }

 protected slots:
  void slotLinkActivated(const QString& link);

 protected:
  bool event(QEvent* e) override;
  /** @brief Covers what other widgets of the canvas show below the option, draw() is below all of them. */
  void paintEvent(QPaintEvent* e) override;

  // block mouse actions to hit the canvas
  void mousePressEvent(QMouseEvent* e) override { e->accept(); }
  // block mouse actions to hit the canvas
  void mouseMoveEvent(QMouseEvent* e) override { e->accept(); }

  void moveTo(const QPoint& anchor);

  QPoint origin;

  QPointer<IMouse> mouse;

  friend class CScrOptSemaphoreLocker;
  QSemaphore semaphore{1};
};

#endif  // ISCROPT_H

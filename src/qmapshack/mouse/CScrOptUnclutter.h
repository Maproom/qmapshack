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

#ifndef CSCROPTUNCLUTTER_H
#define CSCROPTUNCLUTTER_H

#include "gis/IGisItem.h"
#include "mouse/IScrOpt.h"

/** @brief List of the items close to a click, to choose one. The canvas gets its mouse events, too. */
class CScrOptUnclutter : public IScrOpt {
 public:
  CScrOptUnclutter(IMouse* mouse);
  virtual ~CScrOptUnclutter();

  struct item_t {
    bool hasUserFocus;
    QString name;
    QString project; /**< and device */
    IGisItem::key_t key;
    QPixmap icon;
    QRect row;
  };

  virtual void clear();
  virtual int size() { return items.size(); }

  void addItem(IGisItem* gisItem);
  IGisItem::key_t getItemKey(int index = 0);
  /** @return The item at @p point on the canvas, nullptr if there is none */
  const item_t* selectItem(const QPoint& point) const;
  /** @brief Show the list with a pointer to @p point on the canvas */
  void open(const QPoint& point);

  void draw(QPainter& p) override;

 protected:
  void paintEvent(QPaintEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override { e->ignore(); }
  void mouseMoveEvent(QMouseEvent* e) override;
  void leaveEvent(QEvent* e) override;

 private:
  QList<item_t> items;
  /// items left out, as the list would not fit into the canvas
  qint32 cntMore = 0;
  /// row below the mouse
  qint32 rowMouse = NOIDX;
};

#endif  // CSCROPTUNCLUTTER_H

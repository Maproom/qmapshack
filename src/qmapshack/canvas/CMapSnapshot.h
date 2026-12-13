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

#ifndef CMAPSNAPSHOT_H
#define CMAPSNAPSHOT_H

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QTimer>

class CCanvas;
class QWidget;

/**
   @brief Draws the maps of an area into an image, one area at a time

   The maps and the shading of the elevation data are those of the current map view. They are drawn by a hidden copy of
   it, made on the first draw, that stays until stop().
 */
class CMapSnapshot : public QObject {
  Q_OBJECT
 public:
  /**
     @param size    of the image in logical pixels
     @param parent  of the hidden copy of the map view
   */
  CMapSnapshot(const QSize& size, QWidget* parent);
  ~CMapSnapshot() override;

  /** @return [rad], the area to draw for a shape [rad]: with a margin, and an extent for a shape at one place */
  static QRectF areaAround(const QPolygonF& shape);

  /** @brief Size of the images drawn from now on, in logical pixels */
  void setSize(const QSize& size);
  /**
     @brief Draw the maps of an area, in place of a draw not finished
     @param area   [rad]
     @param shape  [rad], returned in the pixels of the image
   */
  void draw(const QRectF& area, const QPolygonF& shape);
  /** @return a draw is waiting or running */
  bool isBusy() const;
  /** @brief Draw nothing more, keep the copy of the map view */
  void cancel();
  /** @brief Draw nothing more and forget the copy of the map view */
  void stop();

 signals:
  /**
     @param image    null without a map at this place
     @param shapePx  the shape of draw() in the pixels of the image
   */
  void sigDrawn(const QImage& image, const QPolygonF& shapePx);
  /** @brief There is no map view to copy: nothing is drawn */
  void sigUnavailable();

 private:
  void start();
  bool setupCanvas(CCanvas& source);
  void run();
  void poll();
  void drawMaps(bool redraw);

  QSize size;
  QWidget* parent;
  QPointer<CCanvas> canvas;
  // [rad]
  QRectF area;
  // [rad]
  QPolygonF shape;
  // an area waits for the copy of the map view
  bool isPending = false;
  QImage image;
  QElapsedTimer duration;
  bool isWaitingForTiles = false;
  QTimer timerPoll;
  // waits for the map view to be at rest, and for the maps of its copy to be active
  QTimer timerStart;
};

#endif  // CMAPSNAPSHOT_H

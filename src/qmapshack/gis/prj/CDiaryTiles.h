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

#ifndef CDIARYTILES_H
#define CDIARYTILES_H

#include <QElapsedTimer>
#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include <QPolygonF>
#include <QStringList>
#include <QTimer>

class CCanvas;
class IGisProject;

/** @brief Draws the maps behind the pictures of tracks, routes and areas, one by one

   The maps and the shading of the elevation data are those of the current map view. They are drawn by a hidden copy of
   it that stays until stop().
 */
class CDiaryTiles : public QObject {
  Q_OBJECT
 public:
  /** @param parent  must not outlive the project */
  CDiaryTiles(IGisProject& prj, QWidget* parent);
  ~CDiaryTiles() override;

  /** @brief Stop drawing and forget the copy of the map view */
  void stop();
  /** @brief Draw nothing more for now: the items have changed */
  void discard();

 public slots:
  /** @param keys  the items to draw, in place of those not drawn yet */
  void slotDraw(const QStringList& keys);

 signals:
  /** @param tile  image, shape and stops for diary/diary.js; empty without a map at this place */
  void sigTile(const QString& key, const QJsonObject& tile);
  /** @brief Nothing is left to draw */
  void sigFinished();

 private:
  void start();
  bool setupCanvas(CCanvas& source);
  void next();
  void poll();
  void drawMaps(bool redraw);
  QJsonObject tile();

  IGisProject& prj;
  QWidget* parent;
  QPointer<CCanvas> canvas;
  QStringList queue;

  // the item being drawn, empty if none
  QString key;
  // [rad]
  QPolygonF line;
  // [rad]
  QPolygonF stops;
  QImage image;
  QElapsedTimer duration;
  bool isWaitingForTiles = false;

  QTimer timerPoll;
  // waits for the map view to be at rest, and for the maps of its copy to be active
  QTimer timerStart;
};

#endif  // CDIARYTILES_H

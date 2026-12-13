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

#include <QJsonObject>
#include <QPolygonF>
#include <QStringList>

#include "canvas/CMapSnapshot.h"

class IGisProject;

/** @brief Draws the maps behind the pictures of tracks, routes and areas, one by one

   The maps and the shading of the elevation data are those of the current map view (CMapSnapshot). The copy of it
   stays until stop().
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
  void next();
  /** @param points  line and stops in the pixels of the image */
  QJsonObject tile(QImage image, QPolygonF points);

  IGisProject& prj;
  CMapSnapshot snapshot;
  QStringList queue;

  // the item being drawn, empty if none
  QString key;
  // [rad]
  QPolygonF line;
  // [rad]
  QPolygonF stops;
};

#endif  // CDIARYTILES_H

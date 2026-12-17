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

#ifndef CPLOTTRACK_H
#define CPLOTTRACK_H

#include <QCoreApplication>
#include <QImage>
#include <QPolygonF>
#include <QTimer>
#include <QWidget>

#include "canvas/CMapSnapshot.h"
#include "gis/proj_x.h"
#include "gis/trk/CTrackData.h"

class CGisItemTrk;
class QToolButton;

/**
   @brief Overview of a track

   A track (setTrack(CGisItemTrk*)) is drawn on the maps of the current map view, as soon as they are drawn, with the
   point in focus and the selected range: the whole track, or zoomed in by the mouse wheel around the point in focus. A
   list of points (setTrack(const QPolygonF&)) is drawn as an outline.
 */
class CPlotTrack : public QWidget {
  Q_DECLARE_TR_FUNCTIONS(CPlotTrack)

 public:
  explicit CPlotTrack(QWidget* parent);
  ~CPlotTrack() override;

  void setTrack(CGisItemTrk* track);
  void setTrack(const QPolygonF& track);

  void setMouseFocus(const CTrackData::trkpt_t* pt);
  /** @param pt1, pt2  visible points, nullptr for no range */
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2);

  QSize sizeHint() const override;

 protected:
  void changeEvent(QEvent* e) override;
  void hideEvent(QHideEvent* e) override;
  void resizeEvent(QResizeEvent* e) override;
  void showEvent(QShowEvent* e) override;
  void paintEvent(QPaintEvent* e) override;
  void wheelEvent(QWheelEvent* e) override;

 private:
  /**
     @param size   in logical pixels
     @param ratio  device pixels per logical pixel
   */
  void setSize(const QSize& size, qreal ratio);
  void setupProjection(const QRectF& boundingBox);
  void updateData();
  /** @brief Draw the outline buffer, rendered first if outdated. */
  void drawOutline(QPainter& p);
  void renderOutline();

  /** @return [rad], the area the map should show, null if none */
  QRectF areaWanted() const;
  /** @return [rad], half the extent of a square around @p area, the whole track */
  static qreal halfExtentOf(const QRectF& area);
  void setZoom(qint32 steps);
  void drawMap();
  void slotDrawn(const QImage& image, const QPolygonF& shapePx);
  void paintTrack(QPainter& p);

  CProj proj;
  qreal worldWidth = 0; /**< x of proj repeats every worldWidth; 0 if it does not */

  bool needsRedraw = true;
  CGisItemTrk* trk = nullptr;
  QPolygonF coords;
  QPolygonF line;

  QImage buffer;

  QPointF scale;
  qint32 xoff = 0;
  qint32 yoff = 0;

  CMapSnapshot snapshot;
  // the resize events of a layout come in bursts
  QTimer timerDraw;
  QToolButton* toolWhole;
  qint32 zoomSteps = 0;  /**< each halves the extent of the whole track, 0: the whole track */
  qint32 wheelDelta = 0; /**< of a wheel turn not yet a step */
  // [rad], visible points, continuous across 180°
  QPolygonF lineRad;
  // something has changed during a draw
  bool isOutdated = false;
  // the track is drawn on imageMap, else as outline
  bool hasMap = false;
  // null without a map at this place
  QImage imageMap;
  // [px] of imageMap, indexed by idxVisible
  QPolygonF linePx;
  qint32 idxFocus = NOIDX;
  qint32 idxRange1 = NOIDX;
  qint32 idxRange2 = NOIDX;
};

#endif  // CPLOTTRACK_H

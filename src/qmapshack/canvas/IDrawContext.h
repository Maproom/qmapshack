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

#ifndef IDRAWCONTEXT_H
#define IDRAWCONTEXT_H

#include <QImage>
#include <QMutex>
#include <QPointF>
#include <QThread>

#include "canvas/CCanvas.h"
#include "gis/proj_x.h"

#define CANVAS_MAX_ZOOM_LEVELS 31

class IDrawContext : public QThread {
  Q_OBJECT
 public:
  IDrawContext(const QString& name, CCanvas::redraw_e maskRedraw, CCanvas* parent);
  virtual ~IDrawContext();

  struct buffer_t {
    /// @note: all coordinate values are long/lat WGS84 [rad]

    QImage image;  //< the canvas buffer

    int zoomLevels;                //< the number of zoom levels
    QPointF zoomFactor{1.0, 1.0};  //< the zoomfactor used to draw the canvas
    QPointF scale{1.0, 1.0};       //< the scale of the global viewport

    QPointF ref1;   //< top left corner
    QPointF ref2;   //< top right corner
    QPointF ref3;   //< bottom right corner
    QPointF ref4;   //< bottom left corner
    QPointF focus;  //< point of focus
  };

  /**
     @brief resize the internal buffer
     @param size  the new size of the canvas
     @return Return false if the request could not access data because the thread is running.
   */
  bool resize(const QSize& size);

  /**
     @brief change the device pixel ratio and resize the internal buffer
     @param ratio the new pixel ratio
     @return Return false if the request could not access data because the thread is running.
   */
  bool setPixelRatio(qreal ratio);

  /// @brief The canvas size the buffers are built for. Lags behind the canvas while a resize is pending.
  const QSize& getSize() const { return lastSize; }

  qreal getPixelRatio() const { return pixelRatio; }

  /**
     @brief Test if resize() would be able to rebuild the buffers right now

     The thread draws on a buffer with the mutex unlocked, so the buffers must not be
     reallocated while it runs.
   */
  bool canResize(const QSize& size) const { return lastSize == size || !isRunning(); }

  /// @brief canResize() for setPixelRatio()
  bool canSetPixelRatio(qreal ratio) const { return pixelRatio == ratio || !isRunning(); }

  /**
     @brief Zoom in and out of the map by the scale factors defined in CMapDB::scales.
     @param in            set true to zoom in, and false to zoom out
     @param needsRedraw   if the zoom action makes a redraw necessary needsRedraw is set true
   */
  void zoom(bool in, CCanvas::redraw_e& needsRedraw);
  void zoom(int idx);
  void zoom(const QRectF& rect);
  int zoom() const { return zoomIndex; }

  /**
     @brief Convert a geo coordinate of format lon/lat WGS84 into the currently used coordinate/projection/datum system.
     @note  The unit is dependent on the currently used projection and must not necessarily be meter
     @param p             the point to convert
   */
  void convertRad2M(QPointF& p) const;
  /**
     @brief Convert a geo coordinate of the currently used projection/datum to lon/lat WGS84
     @note  The unit is dependent on the currently used projection and must not necessarily be meter
     @param p             the point to convert
   */
  void convertM2Rad(QPointF& p) const;
  /**
     @brief Convert a pixel coordinate from the viewport to a geo coordinate in [rad]
     @param p             the point to convert
   */
  void convertPx2Rad(QPointF& p) const;
  /**
     @brief Convert a geo coordinate in [rad] to a pixel coordinate of the viewport
     @param p             the point to convert
   */
  void convertRad2Px(QPointF& p) const;
  /**
     @brief Convert a line in [rad] to pixel coordinates of the viewport
     @note  Each segment takes the short way across the projection's seam, as a track crossing 180° does
     @param poly          the line to convert
   */
  void convertRad2Px(QPolygonF& poly) const;
  /**
     @brief Convert a shape in [rad] (rectangle, tile, outline, map polygon) to pixel coordinates of the viewport
     @note  Longitudes keep their given distance: an edge of 180° or more stays as wide
     @param poly          the shape to convert
   */
  void convertRad2PxShape(QPolygonF& poly) const;

  /**
     @brief The buffer's area as at most two longitude ranges within ±180°, split at 180°
     @param buf  the buffer
     @return rectangles [rad], x west to east, y south to north
   */
  static QVector<QRectF> viewports(const buffer_t& buf);

  /**
     @brief A longitude range as at most two ranges within ±180°, split at 180°
     @param rad  [rad], x west to east (either may pass ±180°), y south to north
     @return rectangles [rad], x west to east, y south to north; all longitudes for a range of 360° or more, none for
             an edge that is not finite
   */
  static QVector<QRectF> splitAt180(const QRectF& rad);

  /** @brief The longitude [rad] taken within ±180° of the reference [rad] */
  static qreal nearLongitude(qreal lon, qreal ref);

  /**
     @brief Whether the CRS repeats along x every 360° of longitude
     @param crs   the CRS as given to PROJ
     @param lon0  set to the central meridian [°] if it repeats
     @return true for a geographic CRS or a cylindrical projection
   */
  static bool repeatsAlongX(const QString& crs, qreal& lon0);

  /**
     @brief The width along x of one turn of longitude, for a CRS that repeats along x
     @param proj  converts between [rad] and the CRS
     @param crs   the CRS as given to PROJ
     @param dir   the direction of proj from [rad] to the CRS
     @param lon0  set to the central meridian [°] if it repeats
     @param x0    set to x of the central meridian if it repeats
     @return the width in units of the CRS; 0 if the CRS does not repeat
   */
  static qreal worldWidthOf(const CProj& proj, const QString& crs, PJ_DIRECTION dir, qreal& lon0, qreal& x0);

  /**
     @brief Check if the internal needs redraw flag is set
     @return intNeedsRedraw is returned
   */
  bool needsRedraw() const;

  /**
      @brief Draw the active map buffer to the painter
      @param p            the painter used to draw the map
      @param needsRedraw  set true to trigger a redraw in the background thread
      @param f            the point of focus in [°] that is drawn in the middle of the viewport.
   */
  void draw(QPainter& p, CCanvas::redraw_e needsRedraw, const QPointF& f);

  /**
     @brief Get the projection string of this map object
     @return A proj4 string.
   */
  QString getProjection() const;
  CCanvas::scales_type_e getScalesType() const { return scalesType; }

  const QPointF& getZoomFactor() const { return zoomFactor; }

  QPointF getScale() const;

  /**
     @brief Set the projection of the draw context

     This will just create a new source projection object (pjsrc). Most likely you want to
     override this method to:

     1) save what ever has to be saved
     2) call this method
     3) restore everything with the new projection

     @param proj a Proj4 projection string
   */
  virtual bool setProjection(const QString& projStr);

  virtual void setScales(const CCanvas::scales_type_e type);

  CCanvas* getCanvas() { return canvas; }

 signals:
  void sigCanvasUpdate(CCanvas::redraw_e flags);
  void sigStartThread();
  void sigStopThread();
  void sigScaleChanged(const QPointF& scale);
  void sigNeedsRedraw();

 public slots:
  void emitSigCanvasUpdate();

 private slots:
  /// Restart the draw thread if a redraw was requested while it was exiting.
  void slotRestartIfNeeded();

 protected:
  void run() override;
  /**
     @brief The draw method called from the thread.

     That's where the actual drawing has to be done

     @param currentBuffer this is the current buffer reserved for the thread to draw on.
   */
  virtual void drawt(buffer_t& currentBuffer) = 0;

  /**
     @brief The global list of available scale factors
   */
  static const qreal scalesDefault[];
  static const qreal scalesSquare[];

  /// the mutex to serialize access
  mutable QMutex mutex;

  /// internal needs redraw flag
  bool intNeedsRedraw;

  /// the canvas this map object is attached to
  QPointer<CCanvas> canvas;

  const CCanvas::redraw_e maskRedraw;
  /// map canvas twin buffer
  buffer_t buffer[2];
  /// the main threads currently used map canvas buffer
  bool bufIndex = false;

  int bufWidth = 100;    //< buffer width [px]
  int bufHeight = 100;   //< buffer height [px]
  int viewWidth = 100;   //< the viewports width [px]
  int viewHeight = 100;  //< the viewports height [px]

  QSize lastSize;

  qreal pixelRatio = 1.0;

  QPointF center;  /// the center of the viewport

  /**
      source projection should be the same for all maps
      target projection is always EPSG:4326
   */
  CProj proj{"EPSG:3857", "EPSG:4326"};

  /// index into scales table
  int zoomIndex = 0;

 private:
  void resize();
  /** @brief Set worldWidth from the view's CRS: geographic or a cylindrical projection repeats, any other does not */
  void setWorldWidth();
  /** @brief x shifted by whole world widths to lie nearest ref */
  qreal nearX(qreal x, qreal ref) const;
  /** @brief All x [m] shifted by the same whole world widths to put the middle of their range nearest ref */
  void shiftNearX(QPolygonF& poly, qreal ref) const;

  qreal worldWidth = 0;      /**< x of the projection repeats every worldWidth (cylindrical); 0 if it does not */
  qreal centralMeridian = 0; /**< [rad] PROJ wraps longitudes into ±180° of it; valid if worldWidth > 0 */
  qreal centralX = 0;        /**< x of the central meridian; valid if worldWidth > 0 */
  /// the used scales and the type of scale levels
  const qreal* scales = nullptr;
  CCanvas::scales_type_e scalesType;
  /// the number of zoom levels
  int zoomLevels = 0;

  /// the basic scale of the map canvas
  QPointF scale{1.0, -1.0};

  /// the actual used scaleFactor
  QPointF zoomFactor;

  QPointF focus;  //< the next point of focus that will be displayed right in the middle of the viewport

  QPointF ref1;  //< top left corner of next buffer
  QPointF ref2;  //< top right corner of next buffer
  QPointF ref3;  //< bottom right corner of next buffer
  QPointF ref4;  //< bottom left corner of next buffer
};

extern QPointF operator*(const QPointF& p1, const QPointF& p2);

extern QPointF operator/(const QPointF& p1, const QPointF& p2);

#endif  // IDRAWCONTEXT_H

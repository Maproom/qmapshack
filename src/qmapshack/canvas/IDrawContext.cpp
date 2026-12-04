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

#include "canvas/IDrawContext.h"

#include <QtWidgets>
#include <algorithm>

#define BUFFER_BORDER 50

#define N_DEFAULT_ZOOM_LEVELS 31
const qreal IDrawContext::scalesDefault[N_DEFAULT_ZOOM_LEVELS] = {
    0.10, 0.15, 0.20,  0.30,  0.50,  0.70,  1.0,   1.5,   2.0,    3.0,    5.0,    7.0,    10.0,   15.0,   20.0,   30.0,
    50.0, 70.0, 100.0, 150.0, 200.0, 300.0, 500.0, 700.0, 1000.0, 1500.0, 2000.0, 3000.0, 5000.0, 7000.0, 10000.0
    //, 15000.0, 20000.0, 30000.0, 50000.0, 70000.0
};

// For TMS maps at zoom 0 there is only one tile of 256 px, and 6378137 is the radius of the sphere considered in Web
// Mercator, so at zoom 0 one pixel equals 156543.033928041 m
#define MPIXEL (156543.033928041 * 1.00025)
#define N_SQUARE_ZOOM_LEVELS 17
const qreal IDrawContext::scalesSquare[N_SQUARE_ZOOM_LEVELS] = {
    MPIXEL / 1048576., MPIXEL / 524288., MPIXEL / 262144., MPIXEL / 131072., MPIXEL / 65536., MPIXEL / 32768.,
    MPIXEL / 16384.,   MPIXEL / 8192.,   MPIXEL / 4096.,   MPIXEL / 2048.,   MPIXEL / 1024.,  MPIXEL / 512.,
    MPIXEL / 256.,     MPIXEL / 128.,    MPIXEL / 64.,     MPIXEL / 32.,     MPIXEL / 16.};

QPointF operator*(const QPointF& p1, const QPointF& p2) { return QPointF(p1.x() * p2.x(), p1.y() * p2.y()); }

QPointF operator/(const QPointF& p1, const QPointF& p2) { return QPointF(p1.x() / p2.x(), p1.y() / p2.y()); }

namespace {
/** @brief PROJ's names of the cylindrical projection methods; x of these is linear in longitude */
const char* const kCylindricalMethods[] = {"Popular Visualisation Pseudo Mercator",
                                           "Mercator (variant A)",
                                           "Mercator (variant B)",
                                           "Mercator (variant C)",
                                           "Equidistant Cylindrical",
                                           "Equidistant Cylindrical (Spherical)",
                                           "Lambert Cylindrical Equal Area",
                                           "Lambert Cylindrical Equal Area (Spherical)",
                                           "Miller Cylindrical",
                                           "Gall Stereographic"};
}  // namespace

bool IDrawContext::repeatsAlongX(const QString& crs, qreal& lon0) {
  PJ_CONTEXT* ctx = proj_context_create();
  PJ* pj = proj_create(ctx, crs.toLatin1());
  bool repeats = false;
  lon0 = 0;

  // a datum shift (+towgs84) wraps the CRS itself into a bound CRS
  if (pj != nullptr && proj_get_type(pj) == PJ_TYPE_BOUND_CRS) {
    PJ* source = proj_get_source_crs(ctx, pj);
    proj_destroy(pj);
    pj = source;
  }

  const PJ_TYPE type = pj != nullptr ? proj_get_type(pj) : PJ_TYPE_UNKNOWN;
  if (type == PJ_TYPE_GEOGRAPHIC_2D_CRS || type == PJ_TYPE_GEOGRAPHIC_3D_CRS) {
    repeats = true;
  } else if (type == PJ_TYPE_PROJECTED_CRS) {
    PJ* op = proj_crs_get_coordoperation(ctx, pj);
    const char* method = nullptr;
    const bool cylindrical = op != nullptr && proj_coordoperation_get_method_info(ctx, op, &method, nullptr, nullptr) &&
                             method != nullptr &&
                             std::any_of(std::begin(kCylindricalMethods), std::end(kCylindricalMethods),
                                         [method](const char* name) { return qstrcmp(method, name) == 0; });

    const int idx = cylindrical ? proj_coordoperation_get_param_index(ctx, op, "Longitude of natural origin") : -1;
    double value = 0;
    double toRad = 0;
    if (idx >= 0 && proj_coordoperation_get_param(ctx, op, idx, nullptr, nullptr, nullptr, &value, nullptr, &toRad,
                                                  nullptr, nullptr, nullptr, nullptr)) {
      repeats = true;
      lon0 = value * toRad * RAD_TO_DEG;
    }
    proj_destroy(op);
  }

  proj_destroy(pj);
  proj_context_destroy(ctx);
  return repeats;
}

IDrawContext::IDrawContext(const QString& name, CCanvas::redraw_e maskRedraw, CCanvas* parent)
    : QThread(parent), canvas(parent), maskRedraw(maskRedraw) {
  setObjectName(name);

  IDrawContext::setScales(CCanvas::eScalesDefault);
  setWorldWidth();

  zoom(5);

  pixelRatio = canvas->devicePixelRatio();
  resize(canvas->size());
  connect(this, &IDrawContext::finished, canvas, static_cast<void (CCanvas::*)()>(&CCanvas::update));
  connect(this, &IDrawContext::finished, this, &IDrawContext::sigStopThread);
  connect(this, &IDrawContext::finished, this, &IDrawContext::slotRestartIfNeeded);
}

IDrawContext::~IDrawContext() {}

void IDrawContext::slotRestartIfNeeded() {
  mutex.lock();
  const bool needed = intNeedsRedraw;
  mutex.unlock();

  // draw() skips start() while the thread is still running, so a redraw requested
  // right as run() exited would be lost. Pick it up once the thread has stopped.
  if (needed && !isRunning()) {
    emit sigStartThread();
    start();
  }
}

void IDrawContext::emitSigCanvasUpdate() { emit sigCanvasUpdate(maskRedraw); }

bool IDrawContext::resize(const QSize& size) {
  if (lastSize == size) {
    // nothing to do
    return true;
  }

  if (isRunning()) {
    // blocked by thread, the canvas retries
    return false;
  }

  QMutexLocker lock(&mutex);

  lastSize = size;
  resize();

  return true;
}

bool IDrawContext::setPixelRatio(qreal ratio) {
  if (pixelRatio == ratio) {
    // nothing to do
    return true;
  }

  if (isRunning()) {
    // blocked by thread, the canvas retries
    return false;
  }

  QMutexLocker lock(&mutex);

  pixelRatio = ratio;
  resize();

  return true;
}

void IDrawContext::resize() {
  viewWidth = lastSize.width();
  viewHeight = lastSize.height();

  center = QPointF(viewWidth / 2.0, viewHeight / 2.0);
  bufWidth = viewWidth * pixelRatio + 2 * BUFFER_BORDER;
  bufHeight = viewHeight * pixelRatio + 2 * BUFFER_BORDER;

  buffer[0].image = QImage(bufWidth, bufHeight, QImage::Format_ARGB32);
  buffer[0].image.fill(Qt::transparent);
  buffer[0].image.setDevicePixelRatio(pixelRatio);

  buffer[1].image = QImage(bufWidth, bufHeight, QImage::Format_ARGB32);
  buffer[1].image.fill(Qt::transparent);
  buffer[1].image.setDevicePixelRatio(pixelRatio);
}

QString IDrawContext::getProjection() const { return proj.getProjSrc(); }

QPointF IDrawContext::getScale() const { return scale * zoomFactor; }

bool IDrawContext::setProjection(const QString& projStr) {
  {
    QMutexLocker lock(&mutex);
    proj.init(projStr.toLatin1(), "EPSG:4326");
    setWorldWidth();
  }
  zoom(zoomIndex);
  return proj.isValid();
}

void IDrawContext::setWorldWidth() {
  qreal lon0 = 0;
  worldWidth = worldWidthOf(proj, proj.getProjSrc(), PJ_INV, lon0, centralX);
  centralMeridian = worldWidth > 0 ? lon0 * DEG_TO_RAD : 0;
}

qreal IDrawContext::worldWidthOf(const CProj& proj, const QString& crs, PJ_DIRECTION dir, qreal& lon0, qreal& x0) {
  lon0 = 0;
  x0 = 0;
  if (!proj.isValid() || !repeatsAlongX(crs, lon0)) {
    return 0;
  }

  // x is linear in longitude: the width from two points 359° apart, neither on the seam
  QPointF west((lon0 - 179.5) * DEG_TO_RAD, 0);
  QPointF east((lon0 + 179.5) * DEG_TO_RAD, 0);
  proj.transform(west, dir);
  proj.transform(east, dir);
  // a CRS whose x runs west counts as not repeating
  if (!std::isfinite(west.x()) || !std::isfinite(east.x()) || east.x() <= west.x()) {
    return 0;
  }
  x0 = (east.x() + west.x()) / 2;
  return (east.x() - west.x()) * 360 / 359;
}

qreal IDrawContext::nearX(qreal x, qreal ref) const {
  if (worldWidth <= 0) {
    return x;
  }
  return x + worldWidth * std::round((ref - x) / worldWidth);
}

void IDrawContext::shiftNearX(QPolygonF& poly, qreal ref) const {
  if (worldWidth <= 0) {
    return;
  }
  qreal xMin = qInf();
  qreal xMax = -qInf();
  for (const QPointF& pt : std::as_const(poly)) {
    if (std::isfinite(pt.x())) {
      xMin = qMin(xMin, pt.x());
      xMax = qMax(xMax, pt.x());
    }
  }
  if (xMin > xMax) {
    return;
  }
  const qreal shift = worldWidth * std::round((ref - (xMin + xMax) / 2) / worldWidth);
  for (QPointF& pt : poly) {
    pt.rx() += shift;
  }
}

void IDrawContext::setScales(const CCanvas::scales_type_e type) {
  switch (type) {
    case CCanvas::eScalesDefault:
      scales = scalesDefault;
      zoomLevels = N_DEFAULT_ZOOM_LEVELS;
      scalesType = type;
      break;

    case CCanvas::eScalesSquare:
      scales = scalesSquare;
      zoomLevels = N_SQUARE_ZOOM_LEVELS;
      scalesType = type;
      break;

    default:
      qDebug() << "Invalid type of scales table" << scalesType;
  }
}

bool IDrawContext::needsRedraw() const {
  mutex.lock();
  bool res = intNeedsRedraw;
  mutex.unlock();
  return res;
}

void IDrawContext::zoom(const QRectF& rect) {
  if (!proj.isValid()) {
    return;
  }

  // special case for elements with no extent
  if (rect.width() == 0 || rect.height() == 0) {
    zoom(scalesType == CCanvas::eScalesDefault ? 8 : 4);
    return;
  }

  // east at its given longitude distance from west, also across the projection's seam
  QPointF pt1 = rect.topLeft();
  QPointF pt2 = rect.bottomRight();
  convertRad2M(pt1);
  convertRad2M(pt2);
  pt2.rx() = nearX(pt2.x(), pt1.x() + rect.width() * worldWidth / (2 * M_PI));

  // zoom out from closest zoom level until a match is found
  for (int i = 0; i < zoomLevels; i++) {
    zoom(i);

    mutex.lock();
    // logical pixels, so compare against the logical viewport size, not the device-pixel buffer
    const QPointF pt = (pt2 - pt1) / (scale * zoomFactor);
    mutex.unlock();

    if (qAbs(pt.x()) < viewWidth && qAbs(pt.y()) < viewHeight) {
      break;
    }
  }
}

void IDrawContext::zoom(bool in, CCanvas::redraw_e& needsRedraw) {
  if (!proj.isValid()) {
    return;
  }
  zoom(zoomIndex + (in ? -1 : 1));
  needsRedraw = CCanvas::eRedrawAll;
}

void IDrawContext::zoom(int idx) {
  mutex.lock();  // --------- start serialize with thread

  // at most one world wide: a wider buffer folds its corners onto each other. Not limited if even the finest level is
  // wider (geographic: x in rad, scales in m)
  int maxIdx = zoomLevels - 1;
  const qreal pxWidth = bufWidth / pixelRatio * scale.x();
  if (worldWidth > 0 && pxWidth * scales[0] <= worldWidth) {
    while (pxWidth * scales[maxIdx] > worldWidth) {
      --maxIdx;
    }
  }
  idx = qBound(0, idx, maxIdx);

  if ((zoomIndex != idx) || (zoomFactor.x() != scales[idx])) {
    zoomIndex = idx;
    zoomFactor.rx() = scales[idx];
    zoomFactor.ry() = scales[idx];
    intNeedsRedraw = true;
    emit sigNeedsRedraw();
    emit sigScaleChanged(scale * zoomFactor / pixelRatio);
  }
  mutex.unlock();  // --------- stop serialize with thread
}

void IDrawContext::convertRad2M(QPointF& p) const {
  if (!proj.isValid()) {
    return;
  }

  proj.transform(p, PJ_INV);
}

void IDrawContext::convertM2Rad(QPointF& p) const {
  if (!proj.isValid()) {
    return;
  }

  proj.transform(p, PJ_FWD);
}

void IDrawContext::convertPx2Rad(QPointF& p) const {
  mutex.lock();  // --------- start serialize with thread

  QPointF f = focus;
  convertRad2M(f);

  p = f + (p - center) * scale * zoomFactor;

  convertM2Rad(p);

  mutex.unlock();  // --------- stop serialize with thread
}

qreal IDrawContext::nearLongitude(qreal lon, qreal ref) { return ref + std::remainder(lon - ref, 2 * M_PI); }

void IDrawContext::convertRad2Px(QPointF& p) const {
  mutex.lock();  // --------- start serialize with thread

  QPointF f = focus;
  convertRad2M(f);
  convertRad2M(p);
  p.rx() = nearX(p.x(), f.x());

  p = (p - f) / (scale * zoomFactor) + center;

  mutex.unlock();  // --------- stop serialize with thread
}

void IDrawContext::convertRad2Px(QPolygonF& poly) const {
  // a line takes the short way across 180°: each longitude within ±180° of its predecessor
  for (qsizetype i = 1; i < poly.size(); ++i) {
    poly[i].rx() = nearLongitude(poly[i].x(), poly[i - 1].x());
  }
  convertRad2PxShape(poly);
}

void IDrawContext::convertRad2PxShape(QPolygonF& poly) const {
  if (!proj.isValid()) {
    return;
  }

  mutex.lock();  // --------- start serialize with thread

  QPointF f = focus;
  convertRad2M(f);

  QPolygonF rad;
  if (worldWidth > 0) {
    rad = poly;
  }
  proj.transform(poly, PJ_INV);

  // x is linear in longitude, but PROJ wraps each longitude into ±180° of the central meridian: undo that
  if (worldWidth > 0) {
    for (qsizetype i = 0; i < poly.size(); ++i) {
      poly[i].rx() = nearX(poly[i].x(), centralX + (rad[i].x() - centralMeridian) * worldWidth / (2 * M_PI));
    }
  }
  shiftNearX(poly, f.x());

  for (QPointF& pt : poly) {
    pt = (pt - f) / (scale * zoomFactor) + center;
  }

  mutex.unlock();  // --------- stop serialize with thread
}

QVector<QRectF> IDrawContext::viewports(const buffer_t& buf) {
  // the corners are continuous in longitude around the focus, also across ±180°
  const qreal west = qMin(buf.ref1.x(), buf.ref4.x());
  const qreal east = qMax(buf.ref2.x(), buf.ref3.x());
  const qreal south = qMin(qMin(buf.ref1.y(), buf.ref2.y()), qMin(buf.ref3.y(), buf.ref4.y()));
  const qreal north = qMax(qMax(buf.ref1.y(), buf.ref2.y()), qMax(buf.ref3.y(), buf.ref4.y()));

  // a corner off the globe or a view round the world: all of it
  if (!std::isfinite(west + east + south + north) || east - west >= 2 * M_PI) {
    return {QRectF(QPointF(-M_PI, -M_PI / 2), QPointF(M_PI, M_PI / 2))};
  }

  return splitAt180(QRectF(QPointF(west, south), QPointF(east, north)));
}

QVector<QRectF> IDrawContext::splitAt180(const QRectF& rad) {
  const qreal west = rad.left();
  const qreal east = rad.right();
  const qreal south = rad.top();
  const qreal north = rad.bottom();

  if (!std::isfinite(west + east + south + north)) {
    return {};
  }
  if (east - west >= 2 * M_PI) {
    return {QRectF(QPointF(-M_PI, south), QPointF(M_PI, north))};
  }

  // west within [-180°, 180°), east at its distance from west
  const qreal shift = 2 * M_PI * std::floor((west + M_PI) / (2 * M_PI));
  const qreal w = west - shift;
  const qreal e = east - shift;
  if (e <= M_PI) {
    return {QRectF(QPointF(w, south), QPointF(e, north))};
  }
  return {QRectF(QPointF(w, south), QPointF(M_PI, north)), QRectF(QPointF(-M_PI, south), QPointF(e - 2 * M_PI, north))};
}

void IDrawContext::draw(QPainter& p, CCanvas::redraw_e needsRedraw, const QPointF& f) {
  if (!proj.isValid()) {
    return;
  }

  // convert global coordinate of focus into point of map
  focus = f;

  QPointF f1 = focus;
  convertRad2M(f1);

  QPointF bufferScale = scale * zoomFactor / pixelRatio;

  mutex.lock();  // --------- start serialize with thread

  // derive references for all corners coordinate of map buffer
  ref1 = f1 + QPointF(-bufWidth / 2, -bufHeight / 2) * bufferScale;
  ref2 = f1 + QPointF(bufWidth / 2, -bufHeight / 2) * bufferScale;
  ref3 = f1 + QPointF(bufWidth / 2, bufHeight / 2) * bufferScale;
  ref4 = f1 + QPointF(-bufWidth / 2, bufHeight / 2) * bufferScale;
  convertM2Rad(ref1);
  convertM2Rad(ref2);
  convertM2Rad(ref3);
  convertM2Rad(ref4);

  // corners continuous in longitude around the focus, also across ±180°
  for (QPointF* ref : {&ref1, &ref2, &ref3, &ref4}) {
    ref->rx() = nearLongitude(ref->x(), focus.x());
  }

  //    qDebug() << (ref1 * RAD_TO_DEG) << (ref2 * RAD_TO_DEG) << (ref3 * RAD_TO_DEG) << (ref4 * RAD_TO_DEG);

  // get current active buffer
  buffer_t& currentBuffer = buffer[bufIndex];

  // convert buffers top left reference point to local coordinate system
  // the buffer near the focus as a whole: its corner half a buffer west of its own focus
  QPointF bufFocus = currentBuffer.focus;
  convertRad2M(bufFocus);
  const qreal halfWidth = bufWidth / 2 * currentBuffer.scale.x() * currentBuffer.zoomFactor.x() / pixelRatio;
  QPointF ref = currentBuffer.ref1;
  convertRad2M(ref);
  ref.rx() = nearX(ref.x(), nearX(bufFocus.x(), f1.x()) - halfWidth);

  // derive offset to show coordinate of focus right in the middle of the draw
  // context. NOTE: the draw context's coordinate system has been moved into the
  // middle of the view port.
  QPointF off = (ref - f1) / (currentBuffer.scale * currentBuffer.zoomFactor);

  p.save();
  // scale image if current zoomfactor does not match buffer's zoomfactor
  p.scale(currentBuffer.zoomFactor.x() / zoomFactor.x(), currentBuffer.zoomFactor.y() / zoomFactor.y());
  // add offset
  p.translate(off);
  // draw buffer to painter
  p.drawImage(0, 0, currentBuffer.image);
  p.restore();

  // intNeedsRedraw is reset by the thread
  if (needsRedraw & maskRedraw) {
    intNeedsRedraw = true;
    emit sigNeedsRedraw();
  }
  mutex.unlock();  // --------- stop serialize with thread

  if ((needsRedraw & maskRedraw) && !isRunning()) {
    emit sigStartThread();
    start();
  }
}

void IDrawContext::run() {
  mutex.lock();
  QElapsedTimer t;
  t.start();
  //    qDebug() << "start thread" << objectName();

  IDrawContext::buffer_t& currentBuffer = buffer[!bufIndex];
  while (intNeedsRedraw) {
    // copy all projection information need by the
    // map render objects to buffer structure
    currentBuffer.zoomFactor = zoomFactor;
    currentBuffer.scale = scale;
    currentBuffer.ref1 = ref1;
    currentBuffer.ref2 = ref2;
    currentBuffer.ref3 = ref3;
    currentBuffer.ref4 = ref4;
    currentBuffer.focus = focus;
    intNeedsRedraw = false;

    mutex.unlock();

    //        qDebug() << "bufferScale" << (currentBuffer.scale * currentBuffer.zoomFactor);
    // ----- reset buffer -----
    currentBuffer.image.fill(Qt::transparent);

    drawt(currentBuffer);

    mutex.lock();
  }
  // ----- switch buffer ------
  bufIndex = !bufIndex;
  //    qDebug() << "stop thread" << objectName() << "after" << t.elapsed() << "ms";

  mutex.unlock();
}

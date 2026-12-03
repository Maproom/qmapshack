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
/** @brief The longitude [rad] taken within ±180° of the reference. */
qreal nearLongitude(qreal lon, qreal ref) { return ref + std::remainder(lon - ref, 2 * M_PI); }
}  // namespace

IDrawContext::IDrawContext(const QString& name, CCanvas::redraw_e maskRedraw, CCanvas* parent)
    : QThread(parent), canvas(parent), maskRedraw(maskRedraw) {
  setObjectName(name);

  IDrawContext::setScales(CCanvas::eScalesDefault);
  probeWorldWidth();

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
  QMutexLocker lock(&mutex);
  proj.init(projStr.toLatin1(), "EPSG:4326");
  probeWorldWidth();
  return proj.isValid();
}

void IDrawContext::probeWorldWidth() {
  worldWidth = 0;
  if (!proj.isValid()) {
    return;
  }

  // the equator in 1° steps: a projection that repeats is linear in x there, apart from one step back at its seam,
  // and x does not change with latitude (pseudo-cylindrical projections do not repeat away from the equator)
  constexpr int N = 360;
  QVector<qreal> x(N);
  for (int i = 0; i < N; ++i) {
    QPointF pt((-179.5 + i) * DEG_TO_RAD, 0);
    QPointF pt60((-179.5 + i) * DEG_TO_RAD, 60 * DEG_TO_RAD);
    proj.transform(pt, PJ_INV);
    proj.transform(pt60, PJ_INV);
    if (!std::isfinite(pt.x()) || !std::isfinite(pt60.x())) {
      return;
    }
    if (qAbs(pt60.x() - pt.x()) > 1e-6 * qMax(qAbs(pt.x()), 1.0)) {
      return;
    }
    x[i] = pt.x();
  }

  int seam = -1;
  qreal sum = 0;
  for (int i = 0; i < N - 1; ++i) {
    if (x[i + 1] < x[i]) {
      if (seam != -1) {
        return;
      }
      seam = i;
    } else {
      sum += x[i + 1] - x[i];
    }
  }

  const qreal step = sum / (seam == -1 ? N - 1 : N - 2);
  if (step <= 0) {
    return;
  }

  const qreal tolerance = 1e-6 * step;
  for (int i = 0; i < N - 1; ++i) {
    const qreal expected = i == seam ? step - N * step : step;
    if (qAbs(x[i + 1] - x[i] - expected) > tolerance) {
      return;
    }
  }

  worldWidth = N * step;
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
  idx = qMax(idx, 0);
  idx = qMin(idx, zoomLevels - 1);

  mutex.lock();  // --------- start serialize with thread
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

  const QPolygonF rad = poly;
  proj.transform(poly, PJ_INV);

  // each point at its given longitude distance from the first finite one, then the whole shape near the focus
  if (worldWidth > 0) {
    qsizetype first = -1;
    for (qsizetype i = 0; i < poly.size(); ++i) {
      if (std::isfinite(poly[i].x())) {
        first = i;
        break;
      }
    }
    for (qsizetype i = first + 1; first != -1 && i < poly.size(); ++i) {
      if (std::isfinite(poly[i].x())) {
        const qreal dx = (rad[i].x() - rad[first].x()) * worldWidth / (2 * M_PI);
        poly[i].rx() = nearX(poly[i].x(), poly[first].x() + dx);
      }
    }
  }
  shiftNearX(poly, f.x());

  for (QPointF& pt : poly) {
    pt = (pt - f) / (scale * zoomFactor) + center;
  }

  mutex.unlock();  // --------- stop serialize with thread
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

  // corners continuous in longitude around the focus, also across ±180° (not in polar or conic projections)
  if (worldWidth > 0) {
    for (QPointF* ref : {&ref1, &ref2, &ref3, &ref4}) {
      ref->rx() = nearLongitude(ref->x(), focus.x());
    }
  }

  //    qDebug() << (ref1 * RAD_TO_DEG) << (ref2 * RAD_TO_DEG) << (ref3 * RAD_TO_DEG) << (ref4 * RAD_TO_DEG);

  // get current active buffer
  buffer_t& currentBuffer = buffer[bufIndex];

  // convert buffers top left reference point to local coordinate system
  QPointF ref = currentBuffer.ref1;
  convertRad2M(ref);
  ref.rx() = nearX(ref.x(), f1.x());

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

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

#include "canvas/CMapSnapshot.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"

namespace {
constexpr qint32 kPollMs = 10;
// CMapItem::loadConfig() activates the maps with a delay
constexpr qint32 kActivateMs = 400;
// without a new image while tiles are missing
constexpr qint32 kTimeoutMs = 30000;
// a source with tiles of several sizes asks for a redraw after every draw
constexpr qint32 kMaxRedraws = 3;
// free space around a shape, as part of its size
constexpr qreal kMargin = 0.05;
// about 300 m [rad]
constexpr qreal kMinExtent = 5e-5;

/** @brief Keep only the elevation data with a shading active, and no scale on top of it */
void setupShading(QSettings& view) {
  view.beginGroup("dem2");
  const QStringList& keys = view.childGroups();
  for (const QString& key : keys) {
    view.beginGroup(key);
    const QStringList shadings = {"doHillshading", "doSlopeShading", "doSlopeColor", "doElevationLimit",
                                  "doElevationShading"};
    if (std::none_of(shadings.cbegin(), shadings.cend(),
                     [&view](const QString& shading) { return view.value(shading, false).toBool(); })) {
      view.setValue("isActive", false);
    }
    view.setValue("showElevationShadeScale", false);
    view.endGroup();
  }
  view.endGroup();
}

bool isEmpty(const QImage& image) {
  for (int y = 0; y < image.height(); y++) {
    const QRgb* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
    if (std::any_of(row, row + image.width(), [](QRgb px) { return qAlpha(px) != 0; })) {
      return false;
    }
  }
  return true;
}
}  // namespace

CMapSnapshot::CMapSnapshot(const QSize& size, QWidget* parent) : size(size), parent(parent) {
  timerPoll.setInterval(kPollMs);
  connect(&timerPoll, &QTimer::timeout, this, &CMapSnapshot::poll);
  timerStart.setInterval(kActivateMs);
  timerStart.setSingleShot(true);
  connect(&timerStart, &QTimer::timeout, this, [this]() {
    if (canvas.isNull()) {
      start();
    } else if (isPending) {
      run();
    }
  });
}

CMapSnapshot::~CMapSnapshot() { delete canvas; }

QRectF CMapSnapshot::areaAround(const QPolygonF& shape) {
  if (shape.isEmpty()) {
    return {};
  }
  QRectF area = shape.boundingRect();
  const qreal dx = qMax(area.width() * kMargin, (kMinExtent - area.width()) / 2);
  const qreal dy = qMax(area.height() * kMargin, (kMinExtent - area.height()) / 2);
  return area.adjusted(-dx, -dy, dx, dy);
}

void CMapSnapshot::setSize(const QSize& size) {
  this->size = size;
  if (!canvas.isNull()) {
    canvas->setupMapImages(size);
  }
}

void CMapSnapshot::draw(const QRectF& area, const QPolygonF& shape, qint32 zoomIn) {
  this->area = area;
  this->shape = shape;
  this->zoomIn = zoomIn;
  isPending = true;
  if (timerStart.isActive()) {
    return;
  }
  if (canvas.isNull()) {
    start();
  } else {
    run();
  }
}

void CMapSnapshot::cancel() {
  timerPoll.stop();
  isPending = false;
}

void CMapSnapshot::stop() {
  cancel();
  timerStart.stop();
  delete canvas;
}

bool CMapSnapshot::isBusy() const { return isPending || timerStart.isActive() || timerPoll.isActive(); }

bool CMapSnapshot::isLoading() const { return timerPoll.isActive() && !isDrawing; }

void CMapSnapshot::start() {
  CCanvas* source = CMainWindow::self().getVisibleCanvas();
  if (source != nullptr && (source->isMapsRunning() || setupCanvas(*source))) {
    timerStart.start();
  } else {
    isPending = false;
    emit sigUnavailable();
  }
}

bool CMapSnapshot::setupCanvas(CCanvas& source) {
  QTemporaryFile temp;
  if (!temp.open()) {
    return false;
  }
  temp.close();

  // clone the canvas by a temporary configuration file, without POIs
  QSettings view(temp.fileName(), QSettings::IniFormat);
  source.saveConfig(view);
  view.remove("poi");
  setupShading(view);

  canvas = new CCanvas(parent, "tiles");
  canvas->hide();
  canvas->loadConfig(view);
  canvas->setupMapImages(size);
  connect(canvas, &CCanvas::sigMapsOutdated, this, [this]() { isOutdated = true; });
  return true;
}

void CMapSnapshot::run() {
  isPending = false;
  isDrawing = true;
  isOutdated = false;
  redraws = 0;
  canvas->zoomTo(area);
  const qint32 zoomArea = canvas->getZoomIndex();
  canvas->zoom(zoomArea - zoomIn);
  zoomedIn = zoomArea - canvas->getZoomIndex();
  drawMaps(true);
  timerPoll.start();
}

void CMapSnapshot::poll() {
  if (canvas.isNull()) {
    stop();
    return;
  }
  if (!canvas->isMapsDrawn()) {
    return;
  }
  const bool isRedraw = isOutdated && redraws < kMaxRedraws;
  isOutdated = false;
  if (isRedraw) {
    redraws++;
    isDrawing = true;
    drawMaps(true);
    return;
  }
  redraws = 0;
  if (canvas->pendingTiles() == 0 || (!isDrawing && timeProgress.elapsed() > kTimeoutMs)) {
    timerPoll.stop();
    publish(true);
  } else if (isDrawing) {
    isDrawing = false;
    timeProgress.start();
    publish(false);
  }
}

void CMapSnapshot::publish(bool isComplete) {
  drawMaps(false);
  QPolygonF shapePx = shape;
  canvas->convertRad2PxShape(shapePx);
  const QImage& result = isEmpty(image) ? QImage() : image;
  if (isComplete) {
    emit sigDrawn(result, shapePx);
  } else {
    emit sigProgress(result, shapePx);
  }
}

void CMapSnapshot::drawMaps(bool redraw) {
  const qreal ratio = canvas->devicePixelRatio();
  image = QImage(size * ratio, QImage::Format_ARGB32_Premultiplied);
  image.setDevicePixelRatio(ratio);
  image.fill(Qt::transparent);
  QPainter p(&image);
  canvas->drawMaps(p, redraw);
}

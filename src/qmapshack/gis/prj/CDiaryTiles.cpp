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

#include "gis/prj/CDiaryTiles.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/prj/CDiaryData.h"
#include "gis/prj/IGisProject.h"

namespace {
// edge length as in diary/diary.css [px]
constexpr qint32 kSize = 216;
// free space around the item, as part of its size
constexpr qreal kMargin = 0.05;
// about 300 m [rad]
constexpr qreal kMinExtent = 5e-5;
constexpr qint32 kPollMs = 10;
// CMapItem::loadConfig() activates the maps with a delay
constexpr qint32 kActivateMs = 400;
// for tiles from the network
constexpr qint32 kTimeoutMs = 10000;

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

CDiaryTiles::CDiaryTiles(IGisProject& prj, QWidget* parent) : QObject(parent), prj(prj), parent(parent) {
  timerPoll.setInterval(kPollMs);
  connect(&timerPoll, &QTimer::timeout, this, &CDiaryTiles::poll);
  timerStart.setInterval(kActivateMs);
  timerStart.setSingleShot(true);
  connect(&timerStart, &QTimer::timeout, this, &CDiaryTiles::start);
}

CDiaryTiles::~CDiaryTiles() { delete canvas; }

void CDiaryTiles::stop() {
  discard();
  timerStart.stop();
  delete canvas;
}

void CDiaryTiles::discard() {
  timerPoll.stop();
  queue.clear();
  key.clear();
}

void CDiaryTiles::slotDraw(const QStringList& keys) {
  queue = keys;
  queue.removeAll(key);
  if (!key.isEmpty() || timerStart.isActive()) {
    return;
  }
  if (queue.isEmpty()) {
    emit sigFinished();
    return;
  }
  start();
}

void CDiaryTiles::start() {
  if (!canvas.isNull() || queue.isEmpty()) {
    next();
    return;
  }
  CCanvas* source = CMainWindow::self().getVisibleCanvas();
  if (source != nullptr && (source->isMapsRunning() || setupCanvas(*source))) {
    timerStart.start();
  } else {
    queue.clear();
    emit sigFinished();
  }
}

bool CDiaryTiles::setupCanvas(CCanvas& source) {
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
  canvas->setupMapImages(QSize(kSize, kSize));
  return true;
}

void CDiaryTiles::next() {
  key.clear();
  while (!queue.isEmpty() && key.isEmpty()) {
    IGisItem::key_t itemKey;
    itemKey.project = prj.getKey();
    itemKey.device = prj.getDeviceKey();
    itemKey.item = queue.takeFirst();
    const IGisItem* item = prj.getItemByKey(itemKey);
    if (item != nullptr && CDiaryData::getGeometry(*item, prj, line, stops)) {
      key = itemKey.item;
    }
  }
  if (key.isEmpty()) {
    timerPoll.stop();
    emit sigFinished();
    return;
  }

  QRectF area = line.boundingRect();
  const qreal dx = qMax(area.width() * kMargin, (kMinExtent - area.width()) / 2);
  const qreal dy = qMax(area.height() * kMargin, (kMinExtent - area.height()) / 2);
  area.adjust(-dx, -dy, dx, dy);

  duration.start();
  isWaitingForTiles = false;
  canvas->zoomTo(area);
  drawMaps(true);
  timerPoll.start();
}

void CDiaryTiles::poll() {
  if (canvas.isNull()) {
    stop();
    return;
  }
  if (!canvas->isMapsDrawn()) {
    return;
  }
  if (duration.elapsed() < kTimeoutMs && canvas->pendingTiles() > 0) {
    isWaitingForTiles = true;
    return;
  }
  if (isWaitingForTiles) {
    // the tiles are in the cache now
    isWaitingForTiles = false;
    drawMaps(true);
    return;
  }

  drawMaps(false);
  emit sigTile(key, tile());
  next();
}

void CDiaryTiles::drawMaps(bool redraw) {
  const qreal ratio = canvas->devicePixelRatio();
  image = QImage(QSize(kSize, kSize) * ratio, QImage::Format_ARGB32_Premultiplied);
  image.setDevicePixelRatio(ratio);
  image.fill(Qt::transparent);
  QPainter p(&image);
  canvas->drawMaps(p, redraw);
}

QJsonObject CDiaryTiles::tile() {
  if (isEmpty(image)) {
    return {};
  }
  QPainter p(&image);
  p.setCompositionMode(QPainter::CompositionMode_DestinationOver);
  p.fillRect(QRect(0, 0, kSize, kSize), Qt::white);
  p.end();

  QPolygonF points = line + stops;
  canvas->convertRad2PxShape(points);
  for (QPointF& pt : points) {
    pt *= 100.0 / kSize;
  }
  QJsonArray stopsPx;
  for (const QPointF& pt : points.mid(line.size())) {
    stopsPx << QJsonArray{pt.x(), pt.y()};
  }
  return {{"image", CDiaryData::dataUri(image, "PNG")},
          {"shape", CDiaryData::shape(points.mid(0, line.size()))},
          {"stops", stopsPx}};
}

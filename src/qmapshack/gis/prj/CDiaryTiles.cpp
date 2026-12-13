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

#include "gis/prj/CDiaryData.h"
#include "gis/prj/IGisProject.h"

namespace {
// edge length as in diary/diary.css [px]
constexpr qint32 kSize = 216;
}  // namespace

CDiaryTiles::CDiaryTiles(IGisProject& prj, QWidget* parent)
    : QObject(parent), prj(prj), snapshot(QSize(kSize, kSize), parent) {
  connect(&snapshot, &CMapSnapshot::sigDrawn, this, [this](const QImage& image, const QPolygonF& shapePx) {
    emit sigTile(key, tile(image, shapePx));
    next();
  });
  connect(&snapshot, &CMapSnapshot::sigUnavailable, this, [this]() {
    discard();
    emit sigFinished();
  });
}

CDiaryTiles::~CDiaryTiles() {}

void CDiaryTiles::stop() {
  discard();
  snapshot.stop();
}

void CDiaryTiles::discard() {
  snapshot.cancel();
  queue.clear();
  key.clear();
}

void CDiaryTiles::slotDraw(const QStringList& keys) {
  queue = keys;
  queue.removeAll(key);
  if (!key.isEmpty()) {
    return;
  }
  if (queue.isEmpty()) {
    emit sigFinished();
    return;
  }
  next();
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
    emit sigFinished();
    return;
  }
  snapshot.draw(CMapSnapshot::areaAround(line), line + stops);
}

QJsonObject CDiaryTiles::tile(QImage image, QPolygonF points) {
  if (image.isNull()) {
    return {};
  }
  QPainter p(&image);
  p.setCompositionMode(QPainter::CompositionMode_DestinationOver);
  p.fillRect(QRect(0, 0, kSize, kSize), Qt::white);
  p.end();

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

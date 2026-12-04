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

#include "map/IMap.h"

#include <QtWidgets>

#include "map/CMapDraw.h"
#include "map/CMapPropSetup.h"

IMap::IMap(quint32 features, CMapDraw* parent) : IDrawObject(parent), map(parent), flagsFeature(features) {}

IMap::~IMap() { delete setup; }

void IMap::saveConfig(QSettings& cfg) /* override */
{
  IDrawObject::saveConfig(cfg);

  if (hasFeatureVectorItems()) {
    cfg.setValue("showPolygons", getShowPolygons());
    cfg.setValue("showPolylines", getShowPolylines());
    cfg.setValue("showPOIs", getShowPOIs());
    cfg.setValue("adjustDetailLevel", getAdjustDetailLevel());
  }

  if (hasFeatureTileCache()) {
    cfg.setValue("cacheSizeMB", cacheSizeMB);
    cfg.setValue("cacheExpiration", cacheExpiration);
  }

  if (hasFeatureTypFile()) {
    cfg.setValue("typeFile", typeFile);
  }
}

void IMap::loadConfig(QSettings& cfg) /* override */
{
  IDrawObject::loadConfig(cfg);

  slotSetShowPolygons(cfg.value("showPolygons", getShowPolygons()).toBool());
  slotSetShowPolylines(cfg.value("showPolylines", getShowPolylines()).toBool());
  slotSetShowPOIs(cfg.value("showPOIs", getShowPOIs()).toBool());
  slotSetAdjustDetailLevel(cfg.value("adjustDetailLevel", getAdjustDetailLevel()).toInt());
  slotSetCacheSize(cfg.value("cacheSizeMB", getCacheSize()).toInt());
  slotSetCacheExpiration(cfg.value("cacheExpiration", getCacheExpiration()).toInt());
  slotSetTypeFile(cfg.value("typeFile", getTypeFile()).toString());
}

IMapProp* IMap::getSetup() {
  if (setup.isNull()) {
    setup = new CMapPropSetup(this, map);
  }

  return setup;
}

void IMap::convertRad2M(QPointF& p) const { proj.transform(p, PJ_INV); }

void IMap::convertM2Rad(QPointF& p) const { proj.transform(p, PJ_FWD); }

bool IMap::findPolylineCloseBy(const QPointF&, const QPointF&, qint32, QPolygonF&) { return false; }

void IMap::drawTile(const QImage& img, QPolygonF& l, QPainter& p) {
  // the east side east of the west side, also across 180°
  if (l.size() == 4) {
    l[1].rx() += l[1].x() < l[0].x() ? 2 * M_PI : 0;
    l[2].rx() += l[2].x() < l[3].x() ? 2 * M_PI : 0;
  }

  // a tile more than 180° wide (zoom level 0) in two halves: each is placed near the focus on its own, so the tile
  // covers the view on both sides of 180°
  if (l.size() == 4 && qAbs(l[1].x() - l[0].x()) > M_PI) {
    const int w = img.width() / 2;
    QPolygonF west({l[0], (l[0] + l[1]) / 2, (l[3] + l[2]) / 2, l[3]});
    QPolygonF east({(l[0] + l[1]) / 2, l[1], l[2], (l[3] + l[2]) / 2});
    drawTileLQ(img.copy(0, 0, w, img.height()), west, p, *map, proj);
    drawTileLQ(img.copy(w, 0, img.width() - w, img.height()), east, p, *map, proj);
    return;
  }
  drawTileLQ(img, l, p, *map, proj);
}

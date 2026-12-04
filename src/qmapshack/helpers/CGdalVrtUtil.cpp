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

#include "helpers/CGdalVrtUtil.h"

#include <gdal.h>
#include <gdal_priv.h>

#include <QFile>
#include <QFileInfo>
#include <QStringConverter>
#include <QtMath>

#include "canvas/IDrawContext.h"
#include "gis/proj_x.h"

bool CGdalVrtUtil::allReferencedFilesExist(GDALDataset* dataset, QString& missingFile) {
  bool allExist = true;
  char** fileList = dataset->GetFileList();
  if (fileList == nullptr) {
    return allExist;
  }
  for (qint32 n = 0; fileList[n] != nullptr; ++n) {
    missingFile = QString::fromUtf8(fileList[n]);
    if (!QFileInfo::exists(missingFile)) {
      allExist = false;
      break;
    }
  }
  CSLDestroy(fileList);
  return allExist;
}

bool CGdalVrtUtil::isFileUtf8(const QString& filename) {
  QFile file(filename);
  if (!file.open(QIODevice::ReadOnly)) {
    return true;  // unreadable: let GDALOpen() surface the failure
  }
  QStringDecoder decoder(QStringConverter::Utf8);
  // Materialize into a QString: the decode is lazy and only sets hasError() once consumed.
  const QString decoded = decoder(file.readAll());
  Q_UNUSED(decoded)
  return !decoder.hasError();
}

void CGdalVrtUtil::closeDataset(GDALDataset*& dataset) {
  if (dataset != nullptr) {
    GDALClose(dataset);
    dataset = nullptr;
  }
}

int CGdalVrtUtil::progressCallback(double /*dfComplete*/, const char* /*message*/, void* pProgressArg) {
  auto* drawCtx = reinterpret_cast<IDrawContext*>(pProgressArg);
  return !drawCtx->needsRedraw();
}

qreal CGdalVrtUtil::periodPx(const CProj& proj, const QTransform& trInv) {
  qreal lon0 = 0;
  if (!IDrawContext::repeatsAlongX(proj.getProjSrc(), lon0)) {
    return 0;
  }
  QPointF west((lon0 - 90) * DEG_TO_RAD, 0);
  QPointF east((lon0 + 90) * DEG_TO_RAD, 0);
  proj.transform(west, PJ_INV);
  proj.transform(east, PJ_INV);
  return 2 * (trInv.map(east).x() - trInv.map(west).x());
}

QVector<QPolygonF> CGdalVrtUtil::pixelAreas(const IDrawContext::buffer_t& buf, const CProj& proj,
                                            const QTransform& trInv, qreal periodPx, qint32 xsize_px) {
  // a dataset that does not repeat (e.g. polar, UTM) takes the buffer's corners: a longitude
  // range would not cover such a view
  QVector<QPolygonF> areas;
  if (periodPx <= 0) {
    areas << QPolygonF({buf.ref1, buf.ref2, buf.ref3, buf.ref4});
  } else {
    for (const QRectF& viewport : IDrawContext::viewports(buf)) {
      areas << QPolygonF({QPointF(viewport.left(), viewport.bottom()), QPointF(viewport.right(), viewport.bottom()),
                          QPointF(viewport.right(), viewport.top()), QPointF(viewport.left(), viewport.top())});
    }
  }

  QVector<QPolygonF> pixelAreas;
  for (QPolygonF& area : areas) {
    proj.transform(area, PJ_INV);
    area = trInv.map(area);
    if (periodPx <= 0) {
      pixelAreas << area;
      continue;
    }

    // the east side east of the west side, then the area at every period that overlaps the dataset:
    // an area across the dataset's own edge (e.g. 0° of a 0..360° raster) is read from both ends
    area[1].rx() += area[1].x() < area[0].x() ? periodPx : 0;
    area[2].rx() += area[2].x() < area[3].x() ? periodPx : 0;
    const QRectF bounds = area.boundingRect();
    const int first = qFloor(-bounds.right() / periodPx) + 1;
    const int last = qCeil((xsize_px - bounds.left()) / periodPx) - 1;
    for (int n = first; n <= last; ++n) {
      pixelAreas << area.translated(n * periodPx, 0);
    }
  }
  return pixelAreas;
}

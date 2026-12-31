/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
                  2019 Johannes Zellner johannes@zellner.org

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

#include "dem/CDemVRT.h"

#include <cpl_string.h>
#include <gdal.h>
#include <gdal_alg.h>
#include <gdal_priv.h>
#include <gdalwarper.h>

#include <QtWidgets>
#include <algorithm>

#include "CMainWindow.h"
#include "dem/CDemDraw.h"
#include "gis/GeoMath.h"
#include "helpers/CDraw.h"
#include "helpers/CGdalVrtUtil.h"
#include "units/IUnit.h"

namespace {
/// @return width and height [m] of a pixel, from a position and the ones a pixel to the right and below, in WGS84
/// [rad];
///         the sides have to be perpendicular on the ground, not so for a rotated geotransform in degrees
QPointF pixelSizeOnGround(const QPointF& origin, const QPointF& right, const QPointF& below) {
  return {GPS_Math_DistanceQuick(origin.x(), origin.y(), right.x(), right.y()),
          GPS_Math_DistanceQuick(origin.x(), origin.y(), below.x(), below.y())};
}
}  // namespace

CDemVRT::CDemVRT(const QString& filename, CDemDraw* parent, bool supportsOverviewAdvisory)
    : IDem(parent), filename(filename) {
  // Off for remote sources (CDemWCS): probing would GDALOpen() the same remote endpoint
  // once per referenced "file".
  advisory.setEnabled(supportsOverviewAdvisory);

  qDebug() << "------------------------------";
  qDebug() << "VRT: try to open" << filename;

  if (!CGdalVrtUtil::isFileUtf8(filename)) {
    QMessageBox::warning(
        CMainWindow::getBestWidgetForParent(), tr("Error..."),
        tr("File is not UTF-8 encoded and cannot be loaded. Convert it to UTF-8 first:") % '\n' % filename);
    return;
  }

  dataset = GDALDataset::FromHandle(GDALOpen(filename.toUtf8(), GA_ReadOnly));
  if (nullptr == dataset) {
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("Failed to load file:") % '\n' % filename);
    return;
  }

  QString missingFile;
  if (!CGdalVrtUtil::allReferencedFilesExist(dataset, missingFile)) {
    CGdalVrtUtil::closeDataset(dataset);
    QMessageBox::warning(
        CMainWindow::getBestWidgetForParent(), tr("Error..."),
        tr("File does not exist:") % '\n' % missingFile % '\n' % tr("referenced by file:") % '\n' % filename);
    return;
  }

  if (dataset->GetRasterCount() != 1) {
    CGdalVrtUtil::closeDataset(dataset);
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("DEM must have exactly one raster band:") % '\n' % filename);
    return;
  }

  GDALRasterBand* pBand = dataset->GetRasterBand(1);
  if (nullptr == pBand) {
    CGdalVrtUtil::closeDataset(dataset);
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("DEM must have exactly one raster band:") % '\n' % filename);
    return;
  }

  // Float64 included despite being implausible for real-world elevation storage: some WCS
  // servers' DescribeCoverage responses don't pin down a concrete bit width, and GDAL's WCS
  // driver then defaults to double. Harmless to allow - every read below requests GDT_Float32
  // from GDAL regardless of source type, so this check is purely a plausibility gate, not a
  // requirement of the I/O path.
  const GDALDataType bandType = pBand->GetRasterDataType();
  if (bandType != GDT_Int16 && bandType != GDT_UInt16 && bandType != GDT_Int32 && bandType != GDT_UInt32 &&
      bandType != GDT_Float32 && bandType != GDT_Float64) {
    CGdalVrtUtil::closeDataset(dataset);
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("DEM must have one band with 16bit, 32bit or 64bit numeric data:") % '\n' % filename);
    return;
  }

  // DEM data is always single-band continuous elevation, never categorical/palette, and
  // stays meaningful at any decimation - so no cap on the deepest suggested level.
  advisory.probe(dataset, pBand, /*isPaletteIndexed=*/false);

  noData = pBand->GetNoDataValue(&hasNoData);
  qDebug() << "no data:" << hasNoData << noData;

  // ------- setup warped VRT ---------------
  // if the projection of the dataset is different then that of the drawing context we wrap the dataset in a virtual
  // warped dataset to transparently resample it into the drawing contexts projection.
  OGRSpatialReference targetSRS;
  OGRErr rv = targetSRS.SetFromUserInput(dem->getProjection().toUtf8());
  const OGRSpatialReference* sourceSRS = dataset->GetSpatialRef();
  if (rv == OGRERR_NONE && sourceSRS != nullptr && !sourceSRS->IsSame(&targetSRS)) {
    srcDataset = dataset;

    GDALWarpOptions* psOptions = GDALCreateWarpOptions();
    psOptions->pProgressArg = dem;
    psOptions->pfnProgress = &CGdalVrtUtil::progressCallback;

    dataset = GDALDataset::FromHandle(GDALAutoCreateWarpedVRT(
        GDALDataset::ToHandle(srcDataset), nullptr, targetSRS.exportToWkt().c_str(), GRA_Bilinear, 0.1, psOptions));

    GDALDestroyWarpOptions(psOptions);

    if (dataset == nullptr) {
      CGdalVrtUtil::closeDataset(srcDataset);
      QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                           tr("Failed to create Warp for:") % '\n' % filename);
      return;
    }
  }

  // ------- setup projection ---------------
  proj.init(dataset->GetProjectionRef(), "EPSG:4326");

  if (!proj.isValid()) {
    CGdalVrtUtil::closeDataset(dataset);
    CGdalVrtUtil::closeDataset(srcDataset);
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("No georeference information found:") % '\n' % filename);
    return;
  }

  xsize_px = dataset->GetRasterXSize();
  ysize_px = dataset->GetRasterYSize();

  qreal adfGeoTransform[6];
  if (dataset->GetGeoTransform(adfGeoTransform) != CE_None) {
    CGdalVrtUtil::closeDataset(dataset);
    CGdalVrtUtil::closeDataset(srcDataset);
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error..."),
                         tr("No pixel-to-map transform found:") % '\n' % filename);
    return;
  }

  xscale = CGdalVrtUtil::toMeters(adfGeoTransform[1], proj.isSrcLatLong());
  yscale = CGdalVrtUtil::toMeters(adfGeoTransform[5], proj.isSrcLatLong());

  // Build trFwd directly from GDAL's affine matrix instead of decomposing it into
  // translate+scale+rotate: adfGeoTransform[2]/[4] is a general shear term, not
  // necessarily a pure rotation, so there is no single angle that reproduces it via
  // QTransform::rotate() (which, in addition, takes degrees - qAtan() returns radians).
  trFwd = QTransform(adfGeoTransform[1], adfGeoTransform[4], adfGeoTransform[2], adfGeoTransform[5], adfGeoTransform[0],
                     adfGeoTransform[3]);

  if (proj.isSrcLatLong()) {
    // Scale every element of the homogeneous matrix by DEG_TO_RAD to convert trFwd's
    // mapped output from degrees to radians. This works because QTransform::map() never
    // reads m13/m23/m33 as long as the transform stays non-projective (true here, since
    // trFwd is built only from translate/scale/shear) - so scaling the whole matrix
    // scales the mapped point without having to touch dx/dy and the linear part separately.
    trFwd = trFwd * DEG_TO_RAD;
  }

  // The dialog's resolution/size line mirrors gdalinfo, so it comes from the pre-warp
  // source (srcDataset when warped, else dataset) - not the warped grid above.
  advisory.setGeometry(originalDataset());

  trInv = trFwd.inverted();

  // not the warped dataset: GDAL warps a whole block to get a single point
  CPLStringList options;
  options.SetNameValue("DST_SRS", "EPSG:4326");
  wgs84ToPixel = GDALCreateGenImgProjTransformer2(originalDataset(), nullptr, options.List());

  periodPx = CGdalVrtUtil::periodPx(proj, trInv);

  qDebug() << "FF" << trFwd;
  qDebug() << "RR" << trInv;

  connect(dem, &CDemDraw::sigNeedsRedraw, this, &CDemVRT::slotNeedsRedraw);

  isActivated = true;
}

CDemVRT::~CDemVRT() {
  threadPool.waitForDone();
  QMutexLocker lock(&mutex);
  GDALDestroyGenImgProjTransformer(wgs84ToPixel);
  CGdalVrtUtil::closeDataset(dataset);
  CGdalVrtUtil::closeDataset(srcDataset);
}

void CDemVRT::saveConfig(QSettings& cfg) {
  IDem::saveConfig(cfg);
  advisory.save(cfg);
}

void CDemVRT::loadConfig(QSettings& cfg) {
  IDem::loadConfig(cfg);
  advisory.load(cfg);
}

void CDemVRT::slotNeedsRedraw() { threadPool.clear(); }

bool CDemVRT::toOriginalPixel(const QPointF& pos, QPointF& pixel) const {
  double x = pos.x() * RAD_TO_DEG;
  double y = pos.y() * RAD_TO_DEG;
  double z = 0;
  int success = FALSE;
  // the pixels are the transformer's source, WGS84 is its destination
  constexpr int kDstToSrc = TRUE;
  if (!GDALGenImgProjTransform(wgs84ToPixel, kDstToSrc, 1, &x, &y, &z, &success) || !success) {
    return false;
  }

  pixel = QPointF(x, y);
  const GDALDataset* original = originalDataset();
  return x >= 0 && x <= original->GetRasterXSize() && y >= 0 && y <= original->GetRasterYSize();
}

qreal CDemVRT::getElevationAt(const QPointF& pos, bool checkScale) {
  if (wgs84ToPixel == nullptr || (checkScale && outOfScale)) {
    return NOFLOAT;
  }

  QMutexLocker lock(&mutex);
  QPointF pt;
  if (!toOriginalPixel(pos, pt)) {
    return NOFLOAT;
  }

  // The value of a pixel is the one at its center. The outer half pixel takes the value of the edge.
  GDALDataset* original = originalDataset();
  const int left = qMax(0, qMin(qFloor(pt.x() - 0.5), original->GetRasterXSize() - 2));
  const int top = qMax(0, qMin(qFloor(pt.y() - 0.5), original->GetRasterYSize() - 2));

  // not InterpolateAtPoint(): it reads 64x64 pixels, for a WCS source each time with a request of its own
  float e[4];
  if (original->GetRasterBand(1)->RasterIO(GF_Read, left, top, 2, 2, e, 2, 2, GDT_Float32, 0, 0) != CE_None) {
    return NOFLOAT;
  }

  if (hasNoData && ((e[0] == noData) || (e[1] == noData) || (e[2] == noData) || (e[3] == noData))) {
    return NOFLOAT;
  }

  const qreal ele =
      bilinear(e[0], e[1], e[2], e[3], qBound(0.0, pt.x() - 0.5 - left, 1.0), qBound(0.0, pt.y() - 0.5 - top, 1.0));
  // not finite if no data is NaN
  return qIsFinite(ele) ? ele : NOFLOAT;
}

qreal CDemVRT::getSlopeAt(const QPointF& pos, bool checkScale) {
  if (wgs84ToPixel == nullptr || (checkScale && outOfScale)) {
    return NOFLOAT;
  }

  QMutexLocker lock(&mutex);
  QPointF pt;
  if (!toOriginalPixel(pos, pt)) {
    return NOFLOAT;
  }

  // the value of a pixel is the one at its center
  const int left = qFloor(pt.x() - 0.5) - 1;
  const int top = qFloor(pt.y() - 0.5) - 1;
  GDALDataset* original = originalDataset();
  if (left < 0 || top < 0 || left + 4 > original->GetRasterXSize() || top + 4 > original->GetRasterYSize()) {
    return NOFLOAT;
  }

  float win[eWinsize4x4];
  if (original->GetRasterBand(1)->RasterIO(GF_Read, left, top, 4, 4, win, 4, 4, GDT_Float32, 0, 0) != CE_None) {
    return NOFLOAT;
  }

  // the positions a pixel to the right and below, in WGS84 [°]
  double x[] = {pt.x() + 1, pt.x()};
  double y[] = {pt.y(), pt.y() + 1};
  double z[] = {0, 0};
  int success[] = {FALSE, FALSE};
  constexpr int kSrcToDst = FALSE;
  if (!GDALGenImgProjTransform(wgs84ToPixel, kSrcToDst, 2, x, y, z, success) || !success[0] || !success[1]) {
    return NOFLOAT;
  }
  const QPointF right = QPointF(x[0], y[0]) * DEG_TO_RAD;
  const QPointF below = QPointF(x[1], y[1]) * DEG_TO_RAD;

  // slopeOfWindowInterp() already returns NOFLOAT if any sample in win is noData
  return slopeOfWindowInterp(win, eWinsize4x4, pt.x() - 1.5 - left, pt.y() - 1.5 - top,
                             pixelSizeOnGround(pos, right, below));
}

void CDemVRT::draw(IDrawContext::buffer_t& buf) {
  legendDue = false;
  if (dem->needsRedraw()) {
    return;
  }

  QPointF bufferScale = buf.scale * buf.zoomFactor;
  outOfScale = isOutOfScale(bufferScale);

  if (outOfScale ||
      (!doHillshading() && !doSlopeShading() && !doSlopeColor() && !doElevationLimit() && !doElevationShading())) {
    QThread::msleep(100);
    return;
  }

  // use bufferScale (and therefore the zoom level) and the pixel scale of the DEM to caluclate a downsampling factor
  qreal buf_scale_x = qAbs(bufferScale.x() / xscale / buf.image.devicePixelRatio());
  qreal buf_scale_y = qAbs(bufferScale.y() / yscale / buf.image.devicePixelRatio());
  // <1 would mean GDAL does upscaling which is pointless
  if (buf_scale_x < 1.0) {
    buf_scale_x = 1.0;
  }
  if (buf_scale_y < 1.0) {
    buf_scale_y = 1.0;
  }

  // get pixel offset of top left buffer corner
  QPointF pp = buf.ref1;
  dem->convertRad2Px(pp);

  // start to draw the map
  QPainter p(&buf.image);
  USE_ANTI_ALIASING(p, true);
  p.translate(-pp);

  qreal o1 = getOpacity() / 100.0;
  qreal o2 = qMin(o1 + 0.4, 1.0);

  bool drawn = false;
  // one area each side of 180°, its corners in the DEM's own pixel coordinate space
  for (const QPolygonF& area : CGdalVrtUtil::pixelAreas(buf, proj, trInv, periodPx, xsize_px)) {
    const QPointF& pt1 = area[0];
    const QPointF& pt2 = area[1];
    const QPointF& pt3 = area[2];
    const QPointF& pt4 = area[3];

    // bounds of the area to draw in the coordinate space of the DEM
    // use all four corners (not just the nominally adjacent pair) since a rotated
    // geotransform or a skewing reprojection can move any corner to the extreme
    qreal left = std::min({pt1.x(), pt2.x(), pt3.x(), pt4.x()});
    qreal right = std::max({pt1.x(), pt2.x(), pt3.x(), pt4.x()});
    qreal top = std::min({pt1.y(), pt2.y(), pt3.y(), pt4.y()});
    qreal bottom = std::max({pt1.y(), pt2.y(), pt3.y(), pt4.y()});

    if ((top > ysize_px) || (left > xsize_px) || (bottom < 0) || (right < 0)) {
      // this range is entirely outside the bounds of the DEM so there is nothing to draw
      continue;
    }

    // clip bounds; at the left/right edge the border is taken from the edge column (below), so the
    // shading reaches the edge, e.g. 180° from both sides
    if (left < 0) {
      left = 0;
    }
    if (top < buf_scale_y) {
      top = buf_scale_y;
    }
    if (right > xsize_px) {
      right = xsize_px;
    }
    if (bottom + buf_scale_y > ysize_px) {
      bottom = ysize_px - buf_scale_y;
    }

    // guard against degenerate/inverted bounds (e.g. extreme geotransforms or
    // projections where the corner pairing above doesn't yield left<right/top<bottom)
    if (right <= left || bottom <= top) {
      continue;
    }

    // the shading algorithms need a extra 1px border
    // that border needs to be scaled as well
    qreal x = left - buf_scale_x;
    qreal y = top - buf_scale_y;
    qreal w = right - left;
    qreal h = bottom - top;

    // dimensions we request from the DEM
    qreal w_dem = w + 2.0 * buf_scale_x;
    qreal h_dem = h + 2.0 * buf_scale_y;

    // dimensions of the buffer GDAL will read into
    quint32 w_buf = qRound(w_dem / buf_scale_x);
    quint32 h_buf = qRound(h_dem / buf_scale_y);
    if (w_buf < 3 || h_buf < 3) {
      continue;
    }

    // a border column beyond the left/right edge is not read but repeated from the edge column
    const quint32 padLeft = x < 0 ? 1 : 0;
    const quint32 padRight = x + w_dem > xsize_px ? 1 : 0;
    x += padLeft * buf_scale_x;
    w_dem -= (padLeft + padRight) * buf_scale_x;
    const quint32 w_read = w_buf - padLeft - padRight;

    COverviewAdvisory::read_deadline_t deadline{dem};
    deadline.timer.start();

    data.resize(static_cast<qsizetype>(w_buf) * h_buf);
    {
      QMutexLocker lock(&mutex);

      // add a temporary GDAL error handler to filter out errors that are caused by intentionally aborted reads
      // automatically removed at end of scope
      CPLErrorHandlerPusher oCurrentHandler(
          [](CPLErr eErrClass, CPLErrorNum errNo, const char* msg) {
            if (errNo == CPLE_UserInterrupt || errNo == CPLE_AppDefined) {
              return;
            }
            CPLDefaultErrorHandler(eErrClass, errNo, msg);
          },
          nullptr);

      // by requesting a different size than the size of the buffer GDAL will automatically do scaling for us and use
      // overviews
      CPLErr err = dataset->GetRasterBand(1)->ReadRaster(data.data(), static_cast<size_t>(w_read) * h_buf, x, y, w_dem,
                                                         h_dem, w_read, h_buf, GRIORA_Bilinear,
                                                         &COverviewAdvisory::progressCallbackWithDeadline, &deadline);

      if (err != CE_None) {
        if (deadline.timedOut) {
          advisory.onRenderTimeout(dem, this);
        }
        return;
      }
    }

    // spread the rows read to the full width, from the last row on, repeating the edge columns
    if (w_read != w_buf) {
      for (qint64 row = h_buf - 1; row >= 0; --row) {
        float* dst = data.data() + row * w_buf;
        std::copy_backward(data.data() + row * w_read, data.data() + (row + 1) * w_read, dst + padLeft + w_read);
        if (padLeft != 0) {
          dst[0] = dst[1];
        }
        if (padRight != 0) {
          dst[w_buf - 1] = dst[w_buf - 2];
        }
      }
    }

    quint32 w_used = w_buf - 2;
    quint32 h_used = h_buf - 2;

    // the size on the ground of a pixel as read, at the center of the area
    const QPointF center((left + right) / 2, (top + bottom) / 2);
    QPolygonF pixel({trFwd.map(center), trFwd.map(center + QPointF(w_dem / w_read, 0)),
                     trFwd.map(center + QPointF(0, h_dem / h_buf))});
    proj.transform(pixel, PJ_FWD);
    const QPointF pixelSize = pixelSizeOnGround(pixel[0], pixel[1], pixel[2]);

    // resize and wire up only the buffers for layers that are actually enabled;
    // computeShading() skips any layer whose shading_buffers_t entry is left null
    shading_buffers_t buffers;
    if (doHillshading()) {
      hillshadeBuf.resize(w_used * h_used);
      buffers.hillshade = &hillshadeBuf;
    }
    if (doSlopeShading()) {
      slopeShadeBuf.resize(w_used * h_used);
      buffers.slopeShade = &slopeShadeBuf;
    }
    if (doSlopeColor()) {
      slopeColorBuf.resize(w_used * h_used);
      buffers.slopeColor = &slopeColorBuf;
    }
    if (doElevationLimit()) {
      elevationLimitBuf.resize(w_used * h_used);
      buffers.elevationLimit = &elevationLimitBuf;
    }
    if (doElevationShading()) {
      elevationShadeBuf.resize(w_used * h_used);
      buffers.elevationShade = &elevationShadeBuf;
    }

    // compute every enabled layer for the whole image in parallel on a 4x4 grid of chunks,
    // blocking until either all chunks are done (true) or a fresher redraw makes the result
    // moot (false, with whatever work was already queued left to finish in the background)
    auto computeAllShading = [=, this]() {
      // run the shadings in paralell on equal sized chunks
      quint32 n_x = 4;
      quint32 n_y = 4;
      for (quint32 i = 0; i < n_y; ++i) {
        for (quint32 j = 0; j < n_x; ++j) {
          if (dem->needsRedraw()) {
            threadPool.waitForDone();
            return false;
          }

          quint32 step_w_buf = w_used / n_x;
          quint32 step_h_buf = h_used / n_y;
          quint32 x_chunk = step_w_buf * j;
          quint32 y_chunk = step_h_buf * i;
          quint32 w_chunk = (j == n_x - 1) ? (w_used - x_chunk) : step_w_buf;
          quint32 h_chunk = (i == n_y - 1) ? (h_used - y_chunk) : step_h_buf;

          threadPool.start(
              [=, this]() { computeShading(data, buffers, pixelSize, x_chunk, y_chunk, w_used, w_chunk, h_chunk); });
        }
      }
      threadPool.waitForDone();
      return true;
    };

    if (!computeAllShading()) {
      return;
    }

    // the destination rect, its corners as one shape: east of west also across 180°
    QPolygonF corners({trFwd.map(QPointF(left, top)), trFwd.map(QPointF(right, bottom))});
    proj.transform(corners[0], PJ_FWD);
    proj.transform(corners[1], PJ_FWD);
    corners[1].rx() += corners[1].x() < corners[0].x() ? 2 * M_PI : 0;
    dem->convertRad2PxShape(corners);
    QRectF dest(corners[0], corners[1]);

    // erase what DEMs lower in the list drew where this one has data: the centre of each 3x3 window,
    // the sample computeShading() tests
    dataMaskBuf.resize(w_used * h_used);
    for (quint32 m = 0; m < h_used; m++) {
      const float* row = data.constData() + (m + 1) * w_buf + 1;
      quint8* scan = dataMaskBuf.data() + m * w_used;
      for (quint32 n = 0; n < w_used; n++) {
        scan[n] = (hasNoData && row[n] == noData) ? 0 : 255;
      }
    }
    p.setOpacity(1.0);
    p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    p.drawImage(dest, QImage(dataMaskBuf.constData(), w_used, h_used, w_used, QImage::Format_Alpha8));
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    // paint one already-computed layer into dest at the given opacity; colorTable may be
    // null (e.g. for the alpha-only slope shading layer)
    auto paintLayer = [&](const QVector<quint8>& layerBuf, QImage::Format format, const QVector<QRgb>* colorTable,
                          qreal opacity) {
      QImage img(layerBuf.constData(), w_used, h_used, w_used, format);
      if (colorTable != nullptr) {
        img.setColorTable(*colorTable);
      }
      p.setOpacity(opacity);
      p.drawImage(dest, img);
    };

    if (doHillshading()) {
      paintLayer(hillshadeBuf, QImage::Format_Indexed8, &graytable, o1);
    }
    if (doSlopeShading()) {
      paintLayer(slopeShadeBuf, QImage::Format_Alpha8, nullptr, o1);
    }
    if (doSlopeColor()) {
      paintLayer(slopeColorBuf, QImage::Format_Indexed8, &slopetable, o2);
    }
    if (doElevationLimit()) {
      paintLayer(elevationLimitBuf, QImage::Format_Indexed8, &elevationtable, o2);
    }
    if (doElevationShading()) {
      paintLayer(elevationShadeBuf, QImage::Format_Indexed8, &elevationShadeTable, o1);
    }
    drawn = true;
  }

  legendDue = drawn;
}

void CDemVRT::drawLegend(IDrawContext::buffer_t& buf) {
  if (!legendDue) {
    return;
  }
  QPointF pp = buf.ref1;
  dem->convertRad2Px(pp);
  QPainter p(&buf.image);
  USE_ANTI_ALIASING(p, true);
  p.translate(-pp);
  drawElevationShadeScale(p);
}

void CDemVRT::drawElevationShadeScale(QPainter& p) const {
  if (!doElevationShading() || !doShowElevationShadeScale()) {
    return;
  }

  // legend layout, anchored to the top-right corner of the visible canvas
  constexpr int kLabelCount = 7;        // number of elevation labels shown
  constexpr int kRowHeight = 30;        // vertical spacing between label rows
  constexpr int kTextRightMargin = 70;  // x offset of the heading/labels from the right edge
  constexpr int kHeadingY = 30;         // y position of the "Ele." heading
  constexpr int kFirstLabelY = 50;      // y position of the lowest-elevation label
  constexpr int kBarTopGap = 10;        // vertical gap between the heading row and the color bar
  constexpr int kBarLeftX = 30;         // x offset of the color bar's left edge from the right edge
  constexpr int kBarRightX = 15;        // x offset of the color bar's right edge from the right edge
  constexpr int kBarTop = kRowHeight + kBarTopGap;
  constexpr int kBarBottom = kLabelCount * kRowHeight;

  p.save();

  // heading and limits
  p.setOpacity(1.0);
  QRect visibleCanvasArea = CMainWindow::self().getVisibleCanvas()->rect();
  qreal limitLow = std::min(getElevationShadeLimitLow(), getElevationShadeLimitHi());
  qreal limitHi = std::max(getElevationShadeLimitLow(), getElevationShadeLimitHi());
  CDraw::text(tr("Ele."), p, QPointF(visibleCanvasArea.width() - kTextRightMargin, kHeadingY), Qt::black);

  // labels, evenly spaced from limitLow (bottom) to limitHi (top)
  for (int i = 0; i < kLabelCount; i++) {
    qreal meter = i / (double)(kLabelCount - 1) * (limitHi - limitLow) + limitLow;
    QString val, unit;
    IUnit::self().meter2elevation(meter, val, unit);
    CDraw::text(
        QString("%1 %2").arg(val, unit), p,
        QPointF(visibleCanvasArea.width() - kTextRightMargin, kFirstLabelY + (kLabelCount - 1 - i) * kRowHeight),
        Qt::black);
  }

  // color bar, drawn one pixel row at a time with the hue interpolated from blue (low) to red (high)
  for (int i = kBarTop; i <= kBarBottom; i++) {
    qreal hue = 240 * (1 - (double)(i - kBarTop) / (kBarBottom - kBarTop));
    const QColor color = QColor::fromHsv(hue, 255, 255);
    p.setPen(color);
    p.drawLine(QPointF(visibleCanvasArea.width() - kBarLeftX, kBarTop + kBarBottom - i),
               QPointF(visibleCanvasArea.width() - kBarRightX, kBarTop + kBarBottom - i));
  }

  p.restore();
}

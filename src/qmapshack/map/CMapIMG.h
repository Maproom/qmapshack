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

#ifndef CMAPIMG_H
#define CMAPIMG_H

#include <QFont>
#include <QMap>
#include <array>

#include "map/IMap.h"
#include "map/garmin/CGarminImg.h"
#include "map/garmin/CGarminPoint.h"
#include "map/garmin/CGarminPolygon.h"
#include "map/garmin/CGarminTyp.h"

class CMapDraw;
class BLContext;

class CMapIMG : public IMap {
  Q_OBJECT
 public:
  CMapIMG(const QString& filename, CMapDraw* parent);
  virtual ~CMapIMG() = default;

  void loadConfig(QSettings& cfg) override;

  void draw(IDrawContext::buffer_t& buf) override;

  void getToolTip(const QPoint& px, QString& infotext) const override;

  void findPOICloseBy(const QPoint&, IPoiItem& poi) const override;

  /**
     @brief Find a matching street polyline

     The polyline must be close enough in terms of pixel to point 1 and 2. "Close enough" is defined by
     the threshold. The returned polyline uses lon/lat as coordinates.

     @param pt1           first point in [rad]
     @param pt2           second point in [rad]
     @param threshold     the "close enough" threshold in [pixel]
     @param polyline      the resulting polyline, if any, in [rad]
     @return              Return true if a line has been found.
   */
  bool findPolylineCloseBy(const QPointF& pt1, const QPointF& pt2, qint32 threshold, QPolygonF& polyline) override;

 public slots:
  void slotSetTypeFile(const QString& filename) override;

 private:
  struct strlbl_t {
    QPoint pen; /**< baseline-left origin of the text */
    QRect rect; /**< text box with a 2 px border, for the overlap tests */
    QString str;
    CGarminTyp::point_property property;
    bool isNight = false;
  };

  quint8 scale2bits(const QPointF& scale);
  void setupTyp();
  bool intersectsWithExistingLabel(const QRect& rect) const;
  bool overlapsLabel(const QPainterPath& outline, const QList<QPainterPath>& placed) const;
  /** Add a point's label beside @p symbol (screen pixels) unless it overlaps another or the TYP hides it. */
  void addLabel(const CGarminPoint& pt, const QRectF& symbol, const CGarminTyp::point_property& property, bool isNight);
  void drawPolygons(BLContext& ctx, polytype_t& lines);
  void drawPolylines(BLContext& ctx, polytype_t& lines, const QPointF& scale);
  /**
     @brief Draw the chart or POI symbol of a point the TYP does not style, its label beside it.
     @return false if the type has no symbol
   */
  bool drawSymbol(BLContext& ctx, const CGarminPoint& pt, const CGarminTyp::point_property& property,
                  QVector<QRectF>& rectPois, bool night);
  void drawPoints(BLContext& ctx, pointtype_t& pts, QVector<QRectF>& rectPois);
  /** Sectors of marine lights as on charts (INT 1 P40): arcs and limit lines. */
  void drawLightSectors(BLContext& ctx, const pointtype_t& pts);
  void drawPois(BLContext& ctx, pointtype_t& pts, QVector<QRectF>& rectPois);
  // Text and labels are rendered through Blend2D as well: glyph outlines come from
  // QRawFont (cmap-only mapping, no complex shaping) and are filled in the shared context.
  void drawLabels(BLContext& ctx, const QVector<strlbl_t>& lbls);
  void drawText(BLContext& ctx);

  void drawLine(BLContext& ctx, CGarminPolygon& l, bool stroke, const CGarminTyp::polyline_property& property,
                const QFont& font, const QPointF& scale);
  void drawLine(BLContext& ctx, const CGarminPolygon& l);
  /** Marine lines without a TYP style: colour, dash and ticks from their extra data, as BaseCamp draws them. */
  void drawMarineLines(BLContext& ctx, polytype_t& lines, const QList<quint32>& indices, const QFont& font,
                       const QPointF& scale);

  void collectText(const CGarminPolygon& item, const QPolygonF& line, const QFont& font, const QColor& color,
                   bool shortName);

  /** One object under the cursor: its type's name if it has no label, and its texts. */
  struct info_t {
    QString heading;
    QStringList lines;
  };

  void getInfoPoints(const pointtype_t& points, const QPoint& pt, QList<info_t>& infos) const;
  void getInfoPolylines(const QPoint& pt, QList<info_t>& infos) const;
  void getInfoPolygons(const QPoint& pt, QList<info_t>& infos) const;

  /** The styles of one TYP on top of the built-in ones. */
  struct style_t {
    QMap<quint32, CGarminTyp::polyline_property> polylineProperties;
    QMap<quint32, CGarminTyp::polygon_property> polygonProperties;
    QList<quint32> polygonDrawOrder;
    QMap<quint32, CGarminTyp::point_property> pointProperties;
  };
  /** the styles of all tiles: the external TYP file, else the image's first TYP; its draw order serves all */
  style_t base;
  /** with several TYP files in the image: the built-in styles, for a family without a TYP */
  style_t builtin;
  /** with several TYP files in the image: each family's styles, by the TYP's family id */
  QMap<quint16, style_t> familyStyles;
  /** The styles of a family's objects. */
  const style_t& styleOf(quint16 family) const;

  polytype_t polygons;
  polytype_t polylines;
  pointtype_t points;
  pointtype_t pois;

  QVector<strlbl_t> labels;
  std::array<QFont, 8> labelFonts; /**< the map font per TYP label type, taken at the start of each draw */

  struct textpath_t {
    // QPainterPath path;
    QPolygonF polyline;
    QString text;
    QFont font;
    QColor color;
    quint8 shield = 0; /**< highway shield code of the label, 0 for none */
  };

  QVector<textpath_t> textpaths;
  /** Draw a road's ref as a highway shield on the middle of its longest straight stretch, as BaseCamp does. */
  void drawShield(BLContext& ctx, const textpath_t& textpath, QList<QPainterPath>& placed);
  quint8 typLanguage; /**< the user's TYP language code */
  /** reads and decodes the file */
  CGarminImg img;
};

#endif  // CMAPIMG_H

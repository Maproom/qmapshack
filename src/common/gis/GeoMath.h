/**********************************************************************************************
    Copyright (C) 2009 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA

**********************************************************************************************/

#ifndef GEOMATH_H
#define GEOMATH_H
#include <stdint.h>

#include <QPointF>
#include <QRectF>
#include <QString>

class QPolygonF;
class IDrawContext;

struct point3D {
  point3D() {}

  point3D(const qreal& x, const qreal& y, const qreal& z) : x(x), y(y), z(z) {}

  qreal x = 0;
  qreal y = 0;
  qreal z = 0;
};

struct pointDP : public point3D {
  pointDP();
  pointDP(const qreal& x, const qreal& y, const qreal& z);
  bool used;
  qint32 idx;
};

/**
   @brief Parse a position, latitude first

   Accepts N|S and E|W|O in front of or behind the values, or signed degrees.
   Minutes, seconds, fractions and a comma between both values are optional.

   @param str  the text to parse
   @param lon  the longitude [°], unchanged on failure
   @param lat  the latitude [°], unchanged on failure
   @return True if the text is a valid position
 */
bool GPS_Math_Str_To_Deg(const QString& str, qreal& lon, qreal& lat);
bool GPS_Math_Deg_To_DegMin(qreal v, qint32* deg, qreal* min);
/// use for long distances
qreal GPS_Math_Distance(const qreal u1, const qreal v1, const qreal u2, const qreal v2, qreal& a1, qreal& a2);
qreal GPS_Math_Distance(const qreal u1, const qreal v1, const qreal u2, const qreal v2);
/// use for short distances, much quicker processing
qreal GPS_Math_DistanceQuick(const qreal u1, const qreal v1, const qreal u2, const qreal v2);
void GPS_Math_DouglasPeucker(QVector<pointDP>& line, qreal d);
QPointF GPS_Math_Wpt_Projection(const QPointF& pt1, qreal distance, qreal bearing);
bool GPS_Math_LineCrossesRect(const QPointF& p1, const QPointF& p2, const QRectF& rect);
qreal GPS_Math_DistPointPolyline(const QPolygonF& points, const QPointF& q);
qreal GPS_Math_DistPointPolyline(const QPolygonF& line, const QPointF& pt, qreal threshold);

#endif  // GEOMATH_H

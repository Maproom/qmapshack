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

#ifndef CDIARYDATA_H
#define CDIARYDATA_H

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>

#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CTrackData.h"

class CGisItemOvlArea;
class CGisItemRte;
class CGisItemTrk;
class CGisItemWpt;
class IGisItem;
class IGisProject;
class QPalette;

/** @brief Collects what the project details show, as JSON for diary/diary.js

   All values are formatted and translated here, the page only does the layout.
 */
class CDiaryData {
  Q_DECLARE_TR_FUNCTIONS(CDiaryData)
 public:
  /** @param isReadOnly  nothing can be edited
      @param palette     the colours of the page, for the activities as the graphs of a track draw them */
  static QJsonObject build(const IGisProject& prj, bool isReadOnly, const QPalette& palette);

  /** @brief The line of a track, route or area and the positions of the stops along a track

      @param line   [rad], continuous across 180°
      @param stops  [rad], in the order of the stops in the data
      @return false for other items and without points */
  static bool getGeometry(const IGisItem& item, const IGisProject& prj, QPolygonF& line, QPolygonF& stops);

  /** @brief A line in a square of 100 x 100 as x, y, x, y, ... without points too close to each other */
  static QJsonArray shape(const QPolygonF& line);

  static QString dataUri(const QImage& image, const char* format);

 private:
  using summaries_t = QMap<trkact_t, CActivityTrk::summary_t>;

  /** @brief What all types of items have in common
      @param facts  label, value and optionally true for a wide value; rating and keywords are added */
  static QJsonObject item(const IGisItem& item, const QString& icon, QJsonArray facts);
  static QJsonObject track(CGisItemTrk& trk, const IGisProject& prj, const QPalette& palette, QJsonObject& icons);
  static QJsonObject waypoint(const CGisItemWpt& wpt, QJsonObject& icons);
  static QJsonObject route(const CGisItemRte& rte, const IGisProject& prj, QJsonObject& icons);
  static QJsonObject area(const CGisItemOvlArea& area, const IGisProject& prj, QJsonObject& icons);
  /** @brief A point of the track, for its waypoint or for its description */
  struct stop_point_t {
    const CTrackData::trkpt_t* pt;
    bool isWaypoint;
  };
  /** @brief The points of the track with a visible waypoint or a description, twice with both */
  static QList<stop_point_t> stopPoints(const CGisItemTrk& trk, const IGisProject& prj);
  /** @brief The waypoints and described points along the track */
  static QJsonArray stops(const CGisItemTrk& trk, const IGisProject& prj);
  /** @brief One row per activity and the total; null with less than two activities */
  static QJsonValue activities(const summaries_t& summaries, QJsonObject& icons);
  static CActivityTrk::summary_t total(const summaries_t& summaries);
  /** @brief The elevations [m] at equal distances along the track */
  static QJsonArray profile(const CGisItemTrk& trk);
  /** @brief The parts of the track by activity: start and end [0..1], name, icon and the colours of fill and line on
             screen and paper; no icon and colours without activity */
  static QJsonArray activityRanges(const CGisItemTrk& trk, const QPalette& palette, QJsonObject& icons);
};

#endif  // CDIARYDATA_H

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

#include "gis/prj/CDiaryData.h"

#include <QtWidgets>
#include <cmath>

#include "canvas/IDrawContext.h"
#include "gis/ovl/CGisItemOvlArea.h"
#include "gis/prj/IGisProject.h"
#include "gis/rte/CGisItemRte.h"
#include "gis/trk/CGisItemTrk.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CWptIconManager.h"
#include "plot/CPlotRenderer.h"
#include "svgticon/CSvgtIcon.h"
#include "units/IUnit.h"

namespace {
constexpr qint32 kProfilePoints = 150;
constexpr qint32 kIconSize = 20;
constexpr qint32 kWptIconSize = 32;
constexpr QSize kPhotoSize(400, 300);
// [kByte]
constexpr qint32 kPhotoCacheSize = 100000;

// a value with its unit apart, the page shows some units smaller
QJsonArray distance(qreal meter) {
  QString val, unit;
  IUnit::self().meter2distance(meter, val, unit);
  return {val, unit};
}

QJsonArray elevation(qreal meter) {
  QString val, unit;
  // sums with a missing value are above NOFLOAT
  IUnit::self().meter2elevation(qMin(meter, NOFLOAT), val, unit);
  return {val, unit};
}

QJsonArray speed(qreal meter, qreal seconds) {
  QString val, unit;
  IUnit::self().meter2speed(seconds > 0 ? meter / seconds : NOFLOAT, val, unit);
  return {val, unit};
}

/** @brief Hours and minutes, also above a day */
QString hours(qreal seconds) {
  const qint64 minutes = qRound64(seconds / 60);
  return QString("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

QJsonArray duration(qreal seconds) { return seconds > 0 ? QJsonArray{hours(seconds), "h"} : QJsonArray{"-", ""}; }

QString toString(const QJsonArray& value) {
  const QString& unit = value[1].toString();
  return unit.isEmpty() ? value[0].toString() : value[0].toString() + " " + unit;
}

QString html(const QString& text) {
  // Qt::mightBeRichText() looks at the first tag only, and takes <me@example.org> for one
  static const QRegularExpression regMarkup(R"(</?[a-z][a-z0-9]*(\s[^<>]*)?/?>|<!--|&(#\d+|#x[\da-f]+|[a-z]+\d*);)",
                                            QRegularExpression::CaseInsensitiveOption);
  return text.contains(regMarkup) ? text : text.toHtmlEscaped().replace("\n", "<br>");
}

QJsonObject geocacheDetails(const CGisItemWpt::geocache_t& geocache, const QString& summary) {
  auto toHtml = [](const QString& text, bool isHtml) {
    return isHtml ? text : "<p>" + text.toHtmlEscaped().replace("\n", "<br>") + "</p>";
  };
  QStringList attributes;
  for (auto it = geocache.attributes.cbegin(); it != geocache.attributes.cend(); ++it) {
    if (it.key() < geocache.attributeMeaningsTranslated.size()) {
      attributes << (it.value() ? "✓ " : "✗ ") + geocache.attributeMeaningsTranslated[it.key()];
    }
  }
  // plain text, but with <br> as line break in some files
  static const QRegularExpression regBreak(R"(<br\s*/?>)", QRegularExpression::CaseInsensitiveOption);
  return {{"summary", summary},
          {"descs", QJsonArray{toHtml(geocache.shortDesc, geocache.shortDescIsHtml),
                               toHtml(geocache.longDesc, geocache.longDescIsHtml)}},
          {"hint", toHtml(QString(geocache.hint).replace(regBreak, "\n"), false)},
          {"attributes", attributes.join(", ")}};
}

/** @brief A to Z, AA, AB, ... for 0, 1, ... */
QString letters(qsizetype n) {
  return (n < 26 ? QString() : letters(n / 26 - 1)) + QChar(u'A' + static_cast<char16_t>(n % 26));
}

QJsonArray links(const QList<IGisItem::link_t>& links) {
  QJsonArray result;
  for (const IGisItem::link_t& link : links) {
    // a plain path or host name
    const QUrl& url = link.uri.isRelative() ? QUrl::fromUserInput(link.uri.toString()) : link.uri;
    result << QJsonArray{url.toString(QUrl::FullyEncoded), link.text.isEmpty() ? link.uri.toString() : link.text};
  }
  return result;
}

/** @return the key of the icon in the page's list of icons */
QString addIcon(const QString& path, QJsonObject& icons) {
  if (!icons.contains(path)) {
    icons[path] = CSvgtIcon::htmlImageSrc(path, kIconSize);
  }
  return path;
}

QString addIcon(const QString& key, const QPixmap& icon, QJsonObject& icons) {
  if (!icons.contains(key)) {
    icons[key] = CDiaryData::dataUri(
        icon.toImage().scaled(kWptIconSize, kWptIconSize, Qt::KeepAspectRatio, Qt::SmoothTransformation), "PNG");
  }
  return key;
}

QString photo(const QImage& image) {
  // the page is rebuilt on each change of the project
  static QCache<qint64, QByteArray> cache(kPhotoCacheSize);
  if (const QByteArray* uri = cache.object(image.cacheKey())) {
    return QString::fromLatin1(*uri);
  }
  const bool isSmall = image.width() <= kPhotoSize.width() && image.height() <= kPhotoSize.height();
  const QString& uri = CDiaryData::dataUri(
      isSmall ? image : image.scaled(kPhotoSize, Qt::KeepAspectRatio, Qt::SmoothTransformation), "JPEG");
  cache.insert(image.cacheKey(), new QByteArray(uri.toLatin1()), uri.size() / 1024 + 1);
  return uri;
}

QPointF mercator(const QPointF& rad) { return {rad.x(), -std::asinh(std::tan(rad.y()))}; }

/** @brief A Mercator point in the square of 100 x 100 that shows the area */
QPointF toTile(const QPointF& pt, const QRectF& area) {
  constexpr qreal kMargin = 6;
  const qreal size = qMax(qMax(area.width(), area.height()), 1e-9);
  return (pt - area.center()) / size * (100 - 2 * kMargin) + QPointF(50, 50);
}

qreal rounded(qreal value) { return qRound(value * 10) / 10.0; }

/** @brief The Mercator line in a square of 100 x 100 */
QJsonArray shapeOf(const IGisItem& item, const IGisProject& prj) {
  QPolygonF line, stops;
  CDiaryData::getGeometry(item, prj, line, stops);
  std::transform(line.cbegin(), line.cend(), line.begin(), mercator);
  const QRectF& area = line.boundingRect();
  std::transform(line.cbegin(), line.cend(), line.begin(), [&area](const QPointF& pt) { return toTile(pt, area); });
  return CDiaryData::shape(line);
}
}  // namespace

QString CDiaryData::dataUri(const QImage& image, const char* format) {
  constexpr qint32 kQuality = 90;
  QByteArray data;
  QBuffer buffer(&data);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, format, qstrcmp(format, "JPEG") == 0 ? kQuality : -1);
  return QString("data:image/%1;base64,%2").arg(QString(format).toLower(), QString::fromLatin1(data.toBase64()));
}

QJsonArray CDiaryData::shape(const QPolygonF& line) {
  constexpr qreal kMinStep = 0.4;
  QJsonArray coords;
  for (qsizetype i = 0, last = 0; i < line.size(); i++) {
    if (i == 0 || i == line.size() - 1 || (line[i] - line[last]).manhattanLength() >= kMinStep) {
      coords << rounded(line[i].x()) << rounded(line[i].y());
      last = i;
    }
  }
  return coords;
}

bool CDiaryData::getGeometry(const IGisItem& item, const IGisProject& prj, QPolygonF& line, QPolygonF& stops) {
  line.clear();
  stops.clear();
  const CGisItemTrk* trk = dynamic_cast<const CGisItemTrk*>(&item);
  if (trk != nullptr) {
    trk->getPolylineFromData(line);
    for (const auto& [pt, isWaypoint] : stopPoints(*trk, prj)) {
      stops << QPointF(pt->lon, pt->lat) * DEG_TO_RAD;
    }
  } else if (const IGisLine* other = dynamic_cast<const IGisLine*>(&item)) {
    other->getPolylineDegFromData(line);
    for (QPointF& pt : line) {
      pt *= DEG_TO_RAD;
    }
  }
  if (line.isEmpty()) {
    return false;
  }

  qreal lon = line.first().x();
  for (QPointF& pt : line) {
    lon = IDrawContext::nearLongitude(pt.x(), lon);
    pt.rx() = lon;
  }
  const qreal center = line.boundingRect().center().x();
  for (QPointF& pt : stops) {
    pt.rx() = IDrawContext::nearLongitude(pt.x(), center);
  }
  return true;
}

QList<CDiaryData::stop_point_t> CDiaryData::stopPoints(const CGisItemTrk& trk, const IGisProject& prj) {
  QList<stop_point_t> points;
  for (const CTrackData::trkpt_t& pt : trk.getTrackData()) {
    if (pt.isHidden()) {
      continue;
    }
    if (!pt.keyWpt.item.isEmpty()) {
      const IGisItem* wpt = const_cast<IGisProject&>(prj).getItemByKey(pt.keyWpt);
      if (wpt != nullptr && !wpt->isHidden()) {
        points << stop_point_t{&pt, true};
      }
    }
    if (!pt.desc.isEmpty()) {
      points << stop_point_t{&pt, false};
    }
  }
  return points;
}

QJsonObject CDiaryData::build(const IGisProject& prj, bool isReadOnly, const QPalette& palette) {
  QJsonObject icons;
  QJsonArray tracks, waypoints, routes, areas;
  summaries_t summaries;
  for (int i = 0; i < prj.childCount(); i++) {
    IGisItem* item = dynamic_cast<IGisItem*>(prj.child(i));
    if (item == nullptr || item->isHidden()) {
      continue;
    }
    if (CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(item)) {
      tracks << track(*trk, prj, palette, icons);
      trk->getActivities().sumUp(summaries);
    } else if (const CGisItemWpt* wpt = dynamic_cast<const CGisItemWpt*>(item)) {
      waypoints << waypoint(*wpt, icons);
    } else if (const CGisItemRte* rte = dynamic_cast<const CGisItemRte*>(item)) {
      routes << route(*rte, prj, icons);
    } else if (const CGisItemOvlArea* ovl = dynamic_cast<const CGisItemOvlArea*>(item)) {
      areas << area(*ovl, prj, icons);
    }
  }

  const CActivityTrk::summary_t& sum = total(summaries);
  const QJsonArray sums{QJsonArray{tr("Distance"), distance(sum.distance)},
                        QJsonArray{tr("Ascent"), elevation(sum.ascent)},
                        QJsonArray{tr("Descent"), elevation(sum.descent)},
                        QJsonArray{tr("Time moving"), duration(sum.ellapsedSecondsMoving)},
                        QJsonArray{tr("Time total"), duration(sum.ellapsedSeconds)},
                        QJsonArray{tr("Speed moving"), speed(sum.distance, sum.ellapsedSecondsMoving)},
                        QJsonArray{tr("Speed total"), speed(sum.distance, sum.ellapsedSeconds)}};

  const QJsonObject texts{{"description", tr("Description")},
                          {"comment", tr("Comment")},
                          {"links", tr("Links")},
                          {"total", tr("Total")},
                          {"distance", tr("Distance")},
                          {"ascent", tr("Ascent")},
                          {"descent", tr("Descent")},
                          {"elevation", tr("Elevation")},
                          {"area", tr("Size of the area")},
                          {"timeMoving", tr("Time moving")},
                          {"timeEstimated", tr("Estimated time")},
                          {"tracks", QJsonArray{tr("1 Track"), tr("%1 Tracks")}},
                          {"waypoints", QJsonArray{tr("1 Waypoint"), tr("%1 Waypoints")}},
                          {"routes", QJsonArray{tr("1 Route"), tr("%1 Routes")}},
                          {"areas", QJsonArray{tr("1 Area"), tr("%1 Areas")}},
                          {"noMatch", tr("No item matches the filter.")},
                          {"waypoint", tr("Waypoint")},
                          {"cacheDescription", tr("Geocache description")},
                          {"hint", tr("Hint")},
                          {"attributes", tr("Attributes")},
                          {"legs", QJsonArray{tr("From Start"), tr("To Next"), tr("To End")}},
                          {"showAll", tr("Show all %1")},
                          {"noKeywords", tr("no keywords")},
                          {"margins", QJsonObject{{"left", tr("Left margin")}, {"right", tr("Right margin")}}},
                          {"editName", tr("Edit name")},
                          {"editKeywords", tr("Edit keywords")},
                          {"editDescription", tr("Edit description")},
                          {"editComment", tr("Edit comment")},
                          {"editLinks", tr("Edit links")},
                          {"editDetails", tr("Edit all details")},
                          {"addDescription", tr("+ Description")},
                          {"addComment", tr("+ Comment")},
                          {"addLinks", tr("+ Link")}};

  const QJsonValue& acts = activities(summaries, icons);
  addIcon("://icons/Editable.svgt", icons);

  // as drawn, in the colours of the light theme
  QJsonObject paperIcons;
  const QStringList& paths = icons.keys();
  for (const QString& path : paths) {
    QFile file(path);
    if (path.endsWith(".svgt") && file.open(QIODevice::ReadOnly)) {
      paperIcons[path] = "data:image/svg+xml;base64," + QString::fromLatin1(file.readAll().toBase64());
    }
  }
  return {{"lang", QLocale().bcp47Name()},
          {"tr", texts},
          {"paperIcons", paperIcons},
          {"name", prj.getNameEx()},
          {"desc", html(prj.getDescription())},
          {"time", IUnit::datetime2string(prj.getTime(), IUnit::eTimeFormatLong)},
          {"keywords", prj.getKeywords()},
          {"editable", !isReadOnly},
          {"links", links(prj.getLinks())},
          {"sums", sums},
          {"actColumns", QJsonArray{tr("Distance"), tr("Ascent"), tr("Descent"), tr("Time moving"), tr("Time total"),
                                    tr("Speed moving"), tr("Speed total")}},
          {"acts", acts},
          {"tracks", tracks},
          {"waypoints", waypoints},
          {"routes", routes},
          {"areas", areas},
          {"icons", icons}};
}

QJsonObject CDiaryData::item(const IGisItem& item, const QString& icon, QJsonArray facts) {
  if (item.getRating() > 0) {
    facts << QJsonArray{tr("Rating"), QString::number(item.getRating())};
  }
  const QStringList& keywords = item.getKeywordsSorted();
  if (!keywords.isEmpty()) {
    facts << QJsonArray{tr("Keywords"), keywords.join(", "), true};
  }
  return {{"key", item.getKey().item},
          {"editable", !item.isReadOnly()},
          {"icon", icon},
          {"name", item.getName()},
          {"facts", facts},
          {"desc", html(item.getDescription())},
          {"cmt", html(item.getComment())},
          {"links", links(item.getLinks())}};
}

QJsonObject CDiaryData::track(CGisItemTrk& trk, const IGisProject& prj, const QPalette& palette, QJsonObject& icons) {
  const bool timeIsValid = trk.isTrkTimeValid();
  const bool eleIsValid = !trk.isTrkElevationInvalid();
  const qreal length = trk.getTotalDistance();
  const qreal seconds = timeIsValid && trk.getTotalElapsedSeconds() != NOTIME ? trk.getTotalElapsedSeconds() : 0;
  const qreal moving =
      timeIsValid && trk.getTotalElapsedSecondsMoving() != NOTIME ? trk.getTotalElapsedSecondsMoving() : 0;
  const QPointF& pos = trk.getBoundingRect().center();

  summaries_t summaries;
  trk.getActivities().sumUp(summaries);
  const QJsonValue& acts = activities(summaries, icons);

  // the icon of the activity with the longest distance
  trkact_t mainAct = CTrackData::trkpt_t::eAct20None;
  for (auto it = summaries.cbegin(); it != summaries.cend(); ++it) {
    if (it->distance > summaries.value(mainAct).distance) {
      mainAct = it.key();
    }
  }
  const QString& icon = mainAct == CTrackData::trkpt_t::eAct20None ? QString("://icons/Track.svgt")
                                                                   : CActivityTrk::getDescriptor(mainAct).iconSvg;

  // shown without the table of activities
  QJsonArray sums;
  if (seconds > 0) {
    sums << QJsonArray{tr("Time total"), toString(duration(seconds))};
    sums << QJsonArray{tr("Speed total"), toString(speed(length, seconds))};
    sums << QJsonArray{tr("Speed moving"), toString(speed(length, moving))};
  }

  QJsonArray facts;
  if (timeIsValid && trk.getTimeStart().isValid()) {
    facts << QJsonArray{tr("Start"), IUnit::datetime2string(trk.getTimeStart(), IUnit::eTimeFormatLong, pos), true};
  }
  if (timeIsValid && trk.getTimeEnd().isValid()) {
    facts << QJsonArray{tr("End"), IUnit::datetime2string(trk.getTimeEnd(), IUnit::eTimeFormatLong, pos), true};
  }
  facts << QJsonArray{tr("Points"),
                      QString("%1 (%2)").arg(trk.getNumberOfVisiblePoints()).arg(trk.getCntTotalPoints())};
  const CEnergyCycling& energy = trk.getEnergyCycling();
  if (energy.isValid() && energy.getEnergyUseCycling() != NOFLOAT) {
    facts << QJsonArray{tr("Energy use cycling"), QString("%L1 kcal").arg(energy.getEnergyUseCycling(), 0, 'f', 0)};
  }

  QJsonArray warnings;
  const quint32 flags = trk.getAllValidFlags();
  // some points have the value, others do not
  auto isMixed = [flags](quint32 valid) { return (flags & valid) != 0 && (flags & (valid << 16)) != 0; };
  if (isMixed(CTrackData::trkpt_t::eValidEle)) {
    warnings << tr("Invalid elevations!");
  }
  if (isMixed(CTrackData::trkpt_t::eValidTime)) {
    warnings << tr("Invalid timestamps!");
  }
  if (isMixed(CTrackData::trkpt_t::eValidPos)) {
    warnings << tr("Invalid positions!");
  }
  if (isMixed(CTrackData::trkpt_t::eValidSlope)) {
    warnings << tr("Invalid slopes!");
  }

  const QJsonArray& eles = profile(trk);
  QJsonArray axis;
  if (!eles.isEmpty()) {
    qreal min = NOFLOAT;
    qreal max = -NOFLOAT;
    for (const CTrackData::trkpt_t& pt : trk.getTrackData()) {
      if (!pt.isHidden() && pt.ele != NOINT) {
        min = qMin(min, qreal(pt.ele));
        max = qMax(max, qreal(pt.ele));
      }
    }
    axis = {tr("%1 lowest").arg(toString(elevation(min))), tr("%1 highest").arg(toString(elevation(max))),
            toString(distance(length))};
  }

  QJsonObject obj = item(trk, addIcon(icon, icons), facts);
  obj["date"] = timeIsValid && trk.getTimeStart().isValid()
                    ? IUnit::datetime2string(trk.getTimeStart(), IUnit::eTimeFormatShort, pos)
                    : QString();
  obj["distance"] = distance(length);
  obj["ascent"] = elevation(eleIsValid ? trk.getTotalAscent() : NOFLOAT);
  obj["descent"] = elevation(eleIsValid ? trk.getTotalDescent() : NOFLOAT);
  obj["time"] = duration(moving);
  obj["warnings"] = warnings;
  obj["acts"] = acts;
  obj["sums"] = sums;
  obj["profile"] = eles;
  obj["ranges"] = activityRanges(trk, palette, icons);
  obj["axis"] = axis;
  obj["shape"] = shapeOf(trk, prj);
  obj["stops"] = stops(trk, prj);
  return obj;
}

QJsonArray CDiaryData::stops(const CGisItemTrk& trk, const IGisProject& prj) {
  const bool timeIsValid = trk.isTrkTimeValid() && trk.getTimeStart().isValid();
  const bool eleIsValid = !trk.isTrkElevationInvalid();
  const qreal length = trk.getTotalDistance();
  QPolygonF line, positions;
  getGeometry(trk, prj, line, positions);
  std::transform(line.cbegin(), line.cend(), line.begin(), mercator);
  const QRectF& area = line.boundingRect();

  // distance, time, ascent and descent between two points of the track
  struct sums_t {
    qreal distance = 0;
    qreal seconds = 0;
    qreal ascent = 0;
    qreal descent = 0;
  };
  auto leg = [timeIsValid, eleIsValid](const sums_t& from, const sums_t& to) {
    QString text = toString(distance(to.distance - from.distance));
    if (timeIsValid) {
      text += " · " + hours(qMax(0.0, to.seconds - from.seconds)) + " h";
    }
    const QString& climb = eleIsValid ? QString("↗ %1\u2002↘ %2")
                                            .arg(toString(elevation(to.ascent - from.ascent)),
                                                 toString(elevation(to.descent - from.descent)))
                                      : QString();
    return QJsonArray{text, climb};
  };
  const sums_t end{length, timeIsValid ? qreal(trk.getTotalElapsedSeconds()) : 0, trk.getTotalAscent(),
                   trk.getTotalDescent()};

  QList<QJsonObject> stops;
  QList<sums_t> sums;
  qint32 number = 0;
  QHash<QString, QString> wptLabels;
  for (const auto& [ptr, isWaypoint] : stopPoints(trk, prj)) {
    const CTrackData::trkpt_t& pt = *ptr;
    const QPointF pos(pt.lon * DEG_TO_RAD, pt.lat * DEG_TO_RAD);
    QJsonObject stop;
    if (isWaypoint) {
      const QString& key = pt.keyWpt.item;
      if (!wptLabels.contains(key)) {
        wptLabels.insert(key, letters(wptLabels.size()));
      }
      stop["wpt"] = key;
      stop["label"] = wptLabels[key];
    } else {
      // counts like the map view
      stop["label"] = QString::number(++number);
      stop["name"] = pt.desc;
      if (pt.ele != NOINT) {
        stop["elevation"] = elevation(pt.ele);
      }
    }
    if (timeIsValid) {
      stop["time"] = tr("Arrival: %1")
                         .arg(IUnit::datetime2string(trk.getTimeStart().addSecs(qRound64(pt.elapsedSeconds)),
                                                     IUnit::eTimeFormatShort, pos));
    }
    const QPointF& px = toTile(mercator(positions[stops.size()]), area);
    stop["pos"] = QJsonArray{rounded(px.x()), rounded(px.y())};
    stop["part"] = length > 0 ? qBound(0.0, pt.distance / length, 1.0) : 0;
    stop["distance"] = distance(pt.distance);

    stops << stop;
    sums << sums_t{pt.distance, timeIsValid ? pt.elapsedSeconds : 0, pt.ascent, pt.descent};
  }

  QJsonArray result;
  for (qsizetype i = 0; i < stops.size(); i++) {
    const QJsonArray& next = i + 1 < stops.size() ? leg(sums[i], sums[i + 1]) : QJsonArray{"-", ""};
    stops[i]["legs"] = QJsonArray{leg(sums_t(), sums[i]), next, leg(sums[i], end)};
    result << stops[i];
  }
  return result;
}

QJsonObject CDiaryData::waypoint(const CGisItemWpt& wpt, QJsonObject& icons) {
  const CGisItemWpt::geocache_t& geocache = wpt.getGeoCache();
  const QPointF& pos = wpt.getPosition() * DEG_TO_RAD;
  const QString& group = wpt.getIconName().isEmpty() ? QString("Waypoint") : wpt.getIconName();

  QJsonArray facts;
  if (wpt.getProximity() != NOFLOAT) {
    facts << QJsonArray{tr("Proximity"), toString(distance(wpt.getProximity()))};
  }
  QString cache;
  if (geocache.hasData) {
    cache = QString("%1 (%2, D %3, T %4)")
                .arg(geocache.name, geocache.container)
                .arg(geocache.difficulty, 0, 'f', 1)
                .arg(geocache.terrain, 0, 'f', 1);
    facts << QJsonArray{tr("Geocache"), cache, true};
    const QDateTime& lastFound = geocache.getLastFound();
    if (lastFound.isValid()) {
      facts << QJsonArray{tr("Last found"), IUnit::datetime2string(lastFound, IUnit::eTimeFormatLong, pos), true};
    }
  }
  if (wpt.getTimestamp().isValid()) {
    facts << QJsonArray{tr("Created"), IUnit::datetime2string(wpt.getTimestamp(), IUnit::eTimeFormatLong, pos), true};
  }
  const QList<CGisItemWpt::image_t>& images = wpt.getImages();
  if (images.size() > 1) {
    facts << QJsonArray{tr("Pictures"), QString::number(images.size())};
  }

  // the icon of the group and its variants
  QPointF focus;
  addIcon("wpt/" + group, CWptIconManager::self().getWptIconByName(group, focus), icons);
  QString icon = "wpt/" + group;
  if (wpt.isNogo() || (geocache.hasData && !geocache.available)) {
    icon += QString("/%1%2").arg(wpt.isNogo()).arg(geocache.available);
    addIcon(icon, wpt.getDisplayIcon(), icons);
  }

  QJsonObject obj = item(wpt, icon, facts);
  obj["group"] = group;
  if (geocache.hasData) {
    obj["geocache"] = geocacheDetails(geocache, cache);
  }
  if (wpt.getElevation() != NOINT) {
    obj["elevation"] = elevation(wpt.getElevation());
  }
  if (!images.isEmpty() && !images.first().pixmap.isNull()) {
    obj["photo"] = photo(images.first().pixmap);
  }
  return obj;
}

QJsonObject CDiaryData::route(const CGisItemRte& rte, const IGisProject& prj, QJsonObject& icons) {
  const CGisItemRte::rte_t& data = rte.getRoute();

  QJsonArray facts;
  if (!data.lastRoutedWith.isEmpty()) {
    facts << QJsonArray{
        tr("Last time routed"),
        IUnit::datetime2string(data.lastRoutedTime, IUnit::eTimeFormatLong, rte.getBoundingRect().center()), true};
    facts << QJsonArray{tr("Routed with"), data.lastRoutedWith, true};
  }

  QJsonObject obj = item(rte, addIcon("://icons/Route.svgt", icons), facts);
  obj["distance"] = distance(data.totalDistance);
  // the sums are 0 without a calculated route
  const bool isRouted = data.totalDistance != NOFLOAT;
  obj["ascent"] = elevation(isRouted ? data.ascent : NOFLOAT);
  obj["descent"] = elevation(isRouted ? data.descent : NOFLOAT);
  obj["time"] = duration(data.totalTime);
  obj["shape"] = shapeOf(rte, prj);
  return obj;
}

QJsonObject CDiaryData::area(const CGisItemOvlArea& area, const IGisProject& prj, QJsonObject& icons) {
  QString val, unit;
  IUnit::self().meter2area(area.getAreaData().area, val, unit);

  QJsonObject obj = item(area, addIcon("://icons/Area.svgt", icons), {});
  obj["area"] = QJsonArray{val, unit};
  obj["shape"] = shapeOf(area, prj);
  return obj;
}

CActivityTrk::summary_t CDiaryData::total(const summaries_t& summaries) {
  CActivityTrk::summary_t sum;
  for (const CActivityTrk::summary_t& s : summaries) {
    sum.distance += s.distance;
    sum.ascent += s.ascent;
    sum.descent += s.descent;
    sum.ellapsedSeconds += s.ellapsedSeconds;
    sum.ellapsedSecondsMoving += s.ellapsedSecondsMoving;
  }
  return sum;
}

QJsonValue CDiaryData::activities(const summaries_t& summaries, QJsonObject& icons) {
  auto values = [](const CActivityTrk::summary_t& s) {
    return QJsonArray{distance(s.distance),
                      elevation(s.ascent),
                      elevation(s.descent),
                      duration(s.ellapsedSecondsMoving),
                      duration(s.ellapsedSeconds),
                      speed(s.distance, s.ellapsedSecondsMoving),
                      speed(s.distance, s.ellapsedSeconds)};
  };

  QJsonArray rows;
  for (const CActivityTrk::desc_t& desc : CActivityTrk::getActivityDescriptors()) {
    if (summaries.contains(desc.activity)) {
      rows << QJsonObject{{"icon", addIcon(desc.iconSvg, icons)},
                          {"color", desc.color.name()},
                          {"name", desc.name},
                          {"values", values(summaries[desc.activity])}};
    }
  }
  const CActivityTrk::summary_t& none = summaries.value(CTrackData::trkpt_t::eAct20None);
  if (none.distance != 0) {
    rows << QJsonObject{{"icon", addIcon("://icons/ActNone.svgt", icons)},
                        {"color", "transparent"},
                        {"name", tr("No activity")},
                        {"values", values(none)}};
  }
  if (rows.size() < 2) {
    return QJsonValue::Null;
  }
  rows << QJsonObject{{"total", true}, {"values", values(total(summaries))}};
  return rows;
}

QJsonArray CDiaryData::activityRanges(const CGisItemTrk& trk, const QPalette& palette, QJsonObject& icons) {
  const qreal length = trk.getTotalDistance();
  if (length <= 0) {
    return {};
  }

  // printed in the colours of the light theme
  QPalette paper;
  paper.setColor(QPalette::Base, Qt::white);

  QJsonArray ranges;
  const CTrackData::trkpt_t* start = nullptr;
  auto finish = [&](qreal end) {
    const CActivityTrk::desc_t& desc = CActivityTrk::getDescriptor(start->getAct());
    QJsonObject range{{"from", start->distance / length}, {"to", end / length}};
    if (desc.activity == CTrackData::trkpt_t::eAct20None) {
      range["name"] = tr("No activity");
    } else {
      range["name"] = desc.name;
      range["icon"] = addIcon(desc.iconSvg, icons);
      range["fill"] = CPlotRenderer::fillColor(desc.color, palette).name();
      range["line"] = CPlotRenderer::activityLineColor(desc.color, palette).name();
      range["paperFill"] = CPlotRenderer::fillColor(desc.color, paper).name();
      range["paperLine"] = CPlotRenderer::activityLineColor(desc.color, paper).name();
    }
    ranges << range;
  };
  for (const CTrackData::trkpt_t& pt : trk.getTrackData()) {
    if (pt.isHidden() || (start != nullptr && pt.getAct() == start->getAct())) {
      continue;
    }
    if (start != nullptr) {
      finish(pt.distance);
    }
    start = &pt;
  }
  if (start != nullptr) {
    finish(length);
  }
  return ranges;
}

QJsonArray CDiaryData::profile(const CGisItemTrk& trk) {
  QVector<QPointF> points;
  for (const CTrackData::trkpt_t& pt : trk.getTrackData()) {
    if (!pt.isHidden() && pt.ele != NOINT) {
      points << QPointF(pt.distance, pt.ele);
    }
  }
  if (points.size() < 2 || trk.getTotalDistance() <= 0) {
    return {};
  }

  QJsonArray eles;
  qsizetype idx = 1;
  for (qint32 i = 0; i < kProfilePoints; i++) {
    const qreal x = trk.getTotalDistance() * i / (kProfilePoints - 1);
    while (idx < points.size() - 1 && points[idx].x() < x) {
      ++idx;
    }
    const QPointF& a = points[idx - 1];
    const QPointF& b = points[idx];
    const qreal f = b.x() > a.x() ? qBound(0.0, (x - a.x()) / (b.x() - a.x()), 1.0) : 1.0;
    eles << qRound(a.y() + f * (b.y() - a.y()));
  }
  return eles;
}

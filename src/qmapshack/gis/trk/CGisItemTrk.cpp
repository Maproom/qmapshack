/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2019 Henri Hornburg <hrnbg@t-online.de>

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

#include "gis/trk/CGisItemTrk.h"

#include <QtWidgets>
#include <QtXml>

#include "CMainWindow.h"
#include "gis/CGisDraw.h"
#include "gis/CGisWorkspace.h"
#include "gis/GeoMath.h"
#include "gis/ovl/CGisItemOvlArea.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/rte/CGisItemRte.h"
#include "gis/trk/CCutTrk.h"
#include "gis/trk/CDetailsTrk.h"
#include "gis/trk/CInvalidTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CPropertyTrk.h"
#include "gis/trk/CScrOptTrk.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "gis/trk/CTrkToAreaDialog.h"
#include "gis/trk/CTrkToRteDialog.h"
#include "gis/trk/surface/CSurfaceDbManager.h"
#include "gis/wpt/CGisItemWpt.h"
#include "helpers/CDraw.h"
#include "helpers/CLimitShared.h"
#include "misc.h"
#include "svgticon/CSvgtIcon.h"
#include "theme/CUiTheme.h"

#define DEFAULT_COLOR 4
#define MIN_DIST_CLOSE_TO 10
#define MIN_DIST_FOCUS 200
#define BULLET_SIZE 7.0

/// Curvature weight of the elevation smoothing spline; larger flattens the profile further.
constexpr qreal kElevationSmoothing = 2.065e-10;

/** @brief Render a trackpoint bullet once, at the painter's resolution

   Blitting this per point is 4.2x cheaper than an ellipse per point (235ns vs 995ns measured,
   antialiased), and a track in range mode draws one for every visible point.

   @param p     supplies the device pixel ratio to render at
   @param color the fill
   @return a dpr-tagged pixmap, BULLET_SIZE logical px square
 */
static QPixmap makeBullet(const QPainter& p, const QColor& color) {
  const qreal dpr = p.device()->devicePixelRatioF();
  QPixmap pix(qRound(BULLET_SIZE * dpr), qRound(BULLET_SIZE * dpr));
  pix.setDevicePixelRatio(dpr);
  pix.fill(Qt::transparent);

  QPainter bp(&pix);
  USE_ANTI_ALIASING(bp, true);
  bp.setPen(Qt::NoPen);
  bp.setBrush(color);
  bp.drawEllipse(QRectF(0, 0, BULLET_SIZE, BULLET_SIZE));
  return pix;
}

#define WPT_FOCUS_DIST_IN (50 * 50)
#define WPT_FOCUS_DIST_OUT (200 * 200)

namespace {
// helper to declutter and draw clusters of track info points
class cluster {
 public:
  cluster(int number, const QRect& r) : box(r) { elements.append(number); }
  int size() const { return elements.size(); }

  static void addToCluster(const QRect& r, QList<cluster>& clusters, int number) {
    for (cluster& cluster : clusters) {
      if (cluster.box.intersects(r)) {
        cluster.box &= r;
        cluster.elements.append(number);
        return;
      }
    }
    clusters.append({number, r});
  }

  static void draw(const QList<cluster>& clusters, QPainter& p, int size) {
    for (const cluster& cluster : clusters) {
      const int N = cluster.size();
      if (N >= MAX_CONST_SIZE) {
        continue;
      }

      const QPointF* constellation = constellations[N];
      for (int n = 0; n < N; n++) {
        CDraw::number(cluster.elements[n], size, p, cluster.box.center() + constellation[n] * size, Qt::black);
      }
    }
  }

 private:
  QRect box;
  QList<int> elements;

  static const QPointF point1[];
  static const QPointF point2[];
  static const QPointF point3[];
  static const QPointF point4[];
  static const QPointF point5[];
  static const QPointF point6[];
  static const QPointF point7[];
  static const QPointF point8[];
  static const QPointF point9[];

  static constexpr int MAX_CONST_SIZE = 9;
  static const QPointF* constellations[MAX_CONST_SIZE];
};

const QPointF cluster::point1[] = {{0, 0}};

const QPointF cluster::point2[] = {{-0.5, 0}, {0.5, 0}};

const QPointF cluster::point3[] = {{-1, 0}, {0, 0}, {1, 0}};

const QPointF cluster::point4[] = {{-1, -0.5}, {0, -0.5}, {1, -0.5}, {-1, 0.5}};

const QPointF cluster::point5[] = {{-1, -0.5}, {0, -0.5}, {1, -0.5}, {-1, 0.5}, {0, 0.5}};

const QPointF cluster::point6[] = {{-1, -0.5}, {0, -0.5}, {1, -0.5}, {-1, 0.5}, {0, 0.5}, {1, 0.5}};

const QPointF cluster::point7[] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {0, 0}, {1, 0}, {-1, 1}};

const QPointF cluster::point8[] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {0, 0}, {1, 0}, {-1, 1}, {0, 1}};

const QPointF cluster::point9[] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {0, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};

const QPointF* cluster::constellations[MAX_CONST_SIZE] = {point1, point2, point3, point4, point5,
                                                          point6, point7, point8, point9};

struct trkwpt_t {
  QString name;
  qreal x = 0;
  qreal y = 0;
  IGisItem::key_t key;
};

inline constexpr int operator|(CTrackData::trkpt_t::valid_e e1, CTrackData::trkpt_t::invalid_e e2) {
  return static_cast<std::underlying_type_t<CTrackData::trkpt_t::valid_e>>(e1) |
         static_cast<std::underlying_type_t<CTrackData::trkpt_t::invalid_e>>(e2);
}

}  // namespace

IGisItem::key_t CGisItemTrk::keyUserFocus;

CGisItemTrk::CGisItemTrk(const QString& name, qint32 idx1, qint32 idx2, const CTrackData& srctrk, IGisProject* project)
    : IGisItem(project, eTypeTrk, NOIDX), trk(name, srctrk, idx1, idx2) {
  flags = eFlagCreatedInQms | eFlagWriteAllowed;

  deriveSecondaryData();
  setupHistory();
  updateDecoration(eMarkChanged, eMarkNone);
}

CGisItemTrk::CGisItemTrk(const CGisItemTrk& parentTrk, IGisProject* project, int idx, bool clone)
    : IGisItem(project, eTypeTrk, idx) {
  // copy track via history
  history = parentTrk.history;
  loadHistory(history.histIdxCurrent);

  // if track should be a clone clear history and key and
  // build new ones.
  if (clone) {
    trk.name += tr("_Clone");
    genCloneKey();
    history.events.clear();
    setupHistory();
  }

  if (parentTrk.isOnDevice() || !parentTrk.isReadOnly()) {
    flags |= eFlagWriteAllowed;
  } else {
    flags &= ~eFlagWriteAllowed;
  }

  setNogoFlag(parentTrk.isNogo());

  deriveSecondaryData();
  updateDecoration(eMarkChanged, eMarkNone);
  if (parentTrk.isOnDevice()) {
    // the copied history still has the read only state of the device's item
    IGisItem::updateHistory();
  }
}

CGisItemTrk::CGisItemTrk(const SGisLine& l, const QString& name, IGisProject* project, int idx)
    : IGisItem(project, eTypeTrk, idx) {
  trk.name = name;
  readTrackDataFromGisLine(l);

  flags |= eFlagCreatedInQms | eFlagWriteAllowed;
  setColor(str2color(""));

  setupHistory();
  updateDecoration(eMarkChanged, eMarkNone);
}

CGisItemTrk::CGisItemTrk(const QDomNode& xml, IGisProject* project)
    : IGisItem(project, eTypeTrk, project->childCount()) {
  // --- start read and process data ----
  setColor(penForeground.color());
  readTrk(xml, trk);
  // --- stop read and process data ----

  setupHistory();
  updateDecoration(eMarkNone, eMarkNone);

  checkForInvalidPoints();
}

CGisItemTrk::CGisItemTrk(const QString& filename, IGisProject* project)
    : IGisItem(project, eTypeTrk, project->childCount()) {
  // --- start read and process data ----
  setColor(penForeground.color());
  if (!readTwoNav(filename)) {
    throw -1;
  }
  // --- stop read and process data ----

  setupHistory();
  updateDecoration(eMarkNone, eMarkNone);

  checkForInvalidPoints();
}

CGisItemTrk::CGisItemTrk(const history_t& hist, const QString& dbHash, IGisProject* project)
    : IGisItem(project, eTypeTrk, project->childCount()) {
  history = hist;
  loadHistory(hist.histIdxCurrent);
  if (!dbHash.isEmpty()) {
    lastDatabaseHash = dbHash;
  }
}

CGisItemTrk::CGisItemTrk(quint64 id, QSqlDatabase& db, IGisProject* project) : IGisItem(project, eTypeTrk, NOIDX) {
  loadFromDb(id, db);
}

CGisItemTrk::CGisItemTrk(CTrackData& trkdata, IGisProject* project)
    : IGisItem(project, eTypeTrk, NOIDX), trk(std::move(trkdata)) {
  setupHistory();
  deriveSecondaryData();
  updateDecoration(eMarkNone, eMarkNone);

  checkForInvalidPoints();
}

CGisItemTrk::~CGisItemTrk() {
  // reset user focus if focused on this track
  if (key == keyUserFocus) {
    keyUserFocus.clear();
  }

  /*
      Delete all registered INotifyTrk as they can't exist without the item.
      As the INotifyTrk objects will unregister via unregisterVisual() in their
      destructor things will get a bit complicated here. Additionally visuals
      can be parents of other visuals. Therefor destroying one might destroy
      others. To cover that we destroy the first object in registeredVisuals
      until there is none left
   */
  while (registeredVisuals.size()) {
    delete *registeredVisuals.begin();
  }

  // now it is save to destroy the details dialog
  delete dlgDetails;

  // delete it after the detail dialog as it is used by the detail dialog
  delete propHandler;
}

template <typename T>
static inline bool isInRange(const T& val, const T& rangeStart, const T& rangeEnd) {
  return (rangeStart <= val) && (val <= rangeEnd);
}

IGisItem* CGisItemTrk::createClone() {
  int idx = -1;
  IGisProject* project = getParentProject();
  if (project) {
    idx = project->indexOfChild(this);
  }
  return new CGisItemTrk(*this, project, idx, true);
}

void CGisItemTrk::updateFromDB(quint64 id, QSqlDatabase& db) {
  IGisItem::updateFromDB(id, db);

  /*
      as this will change the line significantly we better stop
      all focus operations and close the detail dialog.
   */
  resetInternalData();
}

void CGisItemTrk::setSymbol() { setColor(str2color(trk.color)); }

void CGisItemTrk::setDataFromPolyline(const SGisLine& l) {
  QMutexLocker lock(&mutexItems);

  /*
      as this will change the line significantly we better stop
      all focus operations and close the detail dialog.
   */
  resetInternalData();

  readTrackDataFromGisLine(l);

  changed(tr("Changed trackpoints, sacrificed all previous data."), "://icons/LineMove.svgt");
}

void CGisItemTrk::getPolylineFromData(QPolygonF& l) const {
  QMutexLocker lock(&mutexItems);
  trk.getPolyline(l);
}

void CGisItemTrk::getPolylineFromData(SGisLine& l) const {
  QMutexLocker lock(&mutexItems);
  trk.getPolyline(l);
}

void CGisItemTrk::getPolylineRangeFromData(SGisLine& l, qint32 rangeStart, qint32 rangeEnd, bool getSubPixel) const {
  QMutexLocker lock(&mutexItems);
  trk.getPolylineRange(l, rangeStart, rangeEnd, getSubPixel);
}

void CGisItemTrk::getPolylineDegFromData(QPolygonF& l) const {
  QMutexLocker lock(&mutexItems);
  trk.getPolylineDeg(l);
}

void CGisItemTrk::readTrackDataFromGisLine(const SGisLine& l) {
  QMutexLocker lock(&mutexItems);
  trk.readFrom(l);
  deriveSecondaryData();
}

void CGisItemTrk::registerVisual(INotifyTrk* visual) { registeredVisuals << visual; }

void CGisItemTrk::unregisterVisual(INotifyTrk* visual) { registeredVisuals.remove(visual); }

QString CGisItemTrk::getInfoLimits() const {
  QStringList keys = extrema.keys();
  std::sort(keys.begin(), keys.end(), sortByString);

  const QString& cell = "<td align='right'>&nbsp;&nbsp;&nbsp;%1</td>";
  QStringList cells;
  for (const QString& key : std::as_const(keys)) {
    if (key == CKnownExtension::internalSpeedTime)  // Output of "Speed*" will already be covered by internalSpeedDist
    {                                               // No need to show it twice
      continue;
    }

    const CKnownExtension& ext = CKnownExtension::get(key);
    const limits_t& limit = extrema[key];

    const QString& labelMin = ext.toString(limit.min, key);
    const QString& labelMax = ext.toString(limit.max, key);

    if (!labelMin.isEmpty() && !labelMax.isEmpty()) {
      cells << "<td valign='middle'><b><small>" + ext.getName(key).toHtmlEscaped() + "</small></b></td>" +
                   cell.arg(labelMin) + cell.arg(labelMax);
    }
  }
  if (cells.isEmpty()) {
    return {};
  }

  // two blocks side by side, the order is down the first block, then down the second
  const qint32 rows = (cells.size() + 1) / 2;
  const QString& gap = "<td>&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;</td>";
  const QString& head =
      "<td></td>" + cell.arg("<small>" + tr("min.") + "</small>") + cell.arg("<small>" + tr("max.") + "</small>");
  QString str = "<table cellspacing='0' cellpadding='0' style='margin-top:6px; margin-bottom:6px'>";
  str += "<tr>" + head + (cells.size() > 1 ? gap + head : QString()) + "</tr>";
  for (qint32 row = 0; row < rows; row++) {
    str += "<tr>" + cells[row] + gap + cells.value(row + rows) + "</tr>";
  }
  return str + "</table>";
}

QString CGisItemTrk::getInfoCard(bool showText, bool showLimits) const {
  const QList<trkact_t>& acts = activities.getAllActivities().values();
  const bool hasIcon = (acts.size() == 1) && (acts.first() != CTrackData::trkpt_t::eAct20None);
  QString str = getCardHead(hasIcon ? QIcon(activities.getDescriptor(acts.first()).iconSvg) : QIcon());
  if (cntVisiblePoints == 0) {
    return str + (showText ? getCardText() : QString()) + getCardFoot({});
  }

  const bool timeIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidTime) == 0;
  const bool eleIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidEle) == 0;
  QString val1, unit1, val2, unit2;
  QStringList figures;

  if (activities.getActivityCount() > 1) {
    str += activities.getCardTable();
  } else {
    IUnit::self().meter2distance(totalDistance, val1, unit1);
    figures << getCardFigure(val1 + unit1);
    if (eleIsValid && totalAscent != NOFLOAT && totalDescent != NOFLOAT) {
      IUnit::self().meter2elevation(totalAscent, val1, unit1);
      IUnit::self().meter2elevation(totalDescent, val2, unit2);
      figures << getCardFigure(QChar(0x2197) + val1 + unit1) << getCardFigure(QChar(0x2198) + val2 + unit2);
    }
    const auto addTime = [&](quint32 seconds, const QString& label) {
      if (timeIsValid && (seconds != NOTIME) && (seconds != 0)) {
        IUnit::self().meter2speed(totalDistance / seconds, val1, unit1);
        figures << getCardFigure(getCardTime(seconds, seconds < 3600), label.arg(val1 + unit1));
      }
    };
    addTime(totalElapsedSeconds, "%1");
    addTime(totalElapsedSecondsMoving, tr("moving, %1"));
  }
  const qreal energyUseCycling = energyCycling.getEnergyUseCycling();
  if (energyCycling.isValid() && energyUseCycling != NOFLOAT) {
    figures << getCardFigure(QString("%L1kcal").arg(energyUseCycling, 0, 'f', 0));
  }
  str += getCardFigures(figures);

  if (showLimits) {
    str += getInfoLimits();
  }
  if (const QString& warnings = getInfoWarnings(); !warnings.isEmpty()) {
    // the last line break would leave an empty line
    str += "<div>" + warnings.chopped(QString("<br/>").size()) + "</div>";
  }
  if (showText) {
    str += getCardText();
  }

  QStringList foot;
  const auto& [start, end] = getStartEnd();
  if (!start.isEmpty()) {
    foot << (end.isEmpty() ? start : start + " " + QChar(0x2013) + " " + end);
  }
  foot << tr("Points: %1")
              .arg(cntVisiblePoints == cntTotalPoints ? QString::number(cntTotalPoints)
                                                      : tr("%1 of %2").arg(cntVisiblePoints).arg(cntTotalPoints));
  return str + getCardFoot(foot);
}

QPair<QString, QString> CGisItemTrk::getStartEnd() const {
  const bool timeIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidTime) == 0;
  const bool hasStart = timeIsValid && timeStart.isValid();
  const QPointF& center = boundingRect.center();

  QString start, end;
  if (hasStart) {
    start = IUnit::datetime2string(timeStart, IUnit::eTimeFormatShortPlusSecs, center);
  }
  if (timeIsValid && timeEnd.isValid()) {
    // the same day as the start: the time is enough
    const bool sameDay = hasStart && IUnit::datetime2string(timeStart, IUnit::eTimeFormatIso, center).left(10) ==
                                         IUnit::datetime2string(timeEnd, IUnit::eTimeFormatIso, center).left(10);
    end = IUnit::datetime2string(timeEnd, sameDay ? IUnit::eTimeFormatTime : IUnit::eTimeFormatShortPlusSecs, center);
  }
  return {start, end};
}

QString CGisItemTrk::getInfo(quint32 feature) const {
  QString val1, unit1, val2, unit2;

  if (cntVisiblePoints == 0) {
    return feature ? QString("<div><b>%1</b></div>").arg(getName()) : QString("<div></div>");
  }

  bool timeIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidTime) == 0;
  bool eleIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidEle) == 0;

  QString str = "<div>";

  qint32 actCnt = activities.getActivityCount();
  const QList<trkact_t>& acts = activities.getAllActivities().values();

  if (feature & eFeatureShowName) {
    if ((feature & eFeatureShowIcon) && (actCnt == 1) && (acts.first() != CTrackData::trkpt_t::eAct20None)) {
      const CActivityTrk::desc_t& desc = activities.getDescriptor(acts.first());
      str += QString("<img width=16 height=16 src='%1'/>&nbsp;").arg(CSvgtIcon::htmlImageSrc(desc.iconSvg));
    }
    str += "<b>" % getName() % "</b><br/>";
  }

  IUnit::self().meter2distance(totalDistance, val1, unit1);
  str += tr("Length: %1%2").arg(val1, unit1);

  if (eleIsValid && totalAscent != NOFLOAT && totalDescent != NOFLOAT) {
    IUnit::self().meter2elevation(totalAscent, val1, unit1);
    IUnit::self().meter2elevation(totalDescent, val2, unit2);

    str += QString(", %1%2%3, %4%5%6").arg(QChar(0x2197)).arg(val1, unit1).arg(QChar(0x2198)).arg(val2, unit2);
  } else {
    str += QString(", %1-, %2-").arg(QChar(0x2197)).arg(QChar(0x2198));
  }
  str += "<br />";

  if (timeIsValid && (totalElapsedSeconds != NOTIME) && (totalElapsedSeconds != 0)) {
    IUnit::self().seconds2time(totalElapsedSeconds, val1, unit1);
    IUnit::self().meter2speed(totalDistance / totalElapsedSeconds, val2, unit2);
    str += tr("Time: %1%2, Speed: %3%4").arg(val1, unit1, val2, unit2);
  } else {
    str += tr("Time: -, Speed: -");
  }
  str += "<br />";

  if (timeIsValid && (totalElapsedSecondsMoving != NOTIME) && (totalElapsedSecondsMoving != 0)) {
    IUnit::self().seconds2time(totalElapsedSecondsMoving, val1, unit1);
    IUnit::self().meter2speed(totalDistance / totalElapsedSecondsMoving, val2, unit2);
    str += tr("Moving: %1%2, Speed: %3%4").arg(val1, unit1, val2, unit2);
  } else {
    str += tr("Moving: -, Speed: -");
  }
  str += "<br />";

  str += "<br/>";

  str += tr("Start") % ": ";
  if (timeIsValid && timeStart.isValid()) {
    str += QString("%1").arg(IUnit::datetime2string(timeStart, IUnit::eTimeFormatLong, boundingRect.center()));
  } else {
    str += "-";
  }
  str += "<br />";

  str += tr("End") % ": ";
  if (timeIsValid && timeEnd.isValid()) {
    str += QString("%1").arg(IUnit::datetime2string(timeEnd, IUnit::eTimeFormatLong, boundingRect.center()));
  } else {
    str += "-";
  }
  str += "<br />";

  str += tr("Points: %1 (%2)").arg(cntVisiblePoints).arg(cntTotalPoints) % "<br />";

  qreal energyUseCycling = energyCycling.getEnergyUseCycling();
  if (energyCycling.isValid() && energyUseCycling != NOFLOAT) {
    str += tr("Energy Use Cycling: %L1").arg(energyUseCycling, 0, 'f', 0) % "kcal<br/>";
  }

  str += getInfoWarnings();

  if (feature & eFeatureShowFullText) {
    QStringList actNames;
    activities.getActivityNames(actNames);
    if (!actNames.isEmpty()) {
      str += "</div><div>" % tr("Activities: %1").arg(actNames.join(", "));
    }

    QString desc = removeHtml(trk.desc).simplified();
    if (desc.length()) {
      if (!str.isEmpty()) {
        str += "<br/>\n";
      }
      str += desc;
    }

    QString cmt = removeHtml(trk.cmt).simplified();
    if ((cmt != desc) && cmt.length()) {
      if (!str.isEmpty()) {
        str += "<br/>\n";
      }
      str += cmt;
    }
  }

  str += getRatingKeywordInfo();

  return str % "</div>";
}

CTrackData::range_stats_t CGisItemTrk::getRangeStats(const CTrackData::trkpt_t& pt1,
                                                     const CTrackData::trkpt_t& pt2) const {
  CTrackData::range_stats_t stats = CTrackData::getRangeStats(pt1, pt2);
  if (isTrkElevationInvalid()) {
    stats.ascent = NOFLOAT;
    stats.descent = NOFLOAT;
  }
  return stats;
}

QString CGisItemTrk::getInfoSummary() const {
  const bool timeIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidTime) == 0;
  const bool eleIsValid = (allValidFlags & CTrackData::trkpt_t::eInvalidEle) == 0;
  QString val1, unit1, val2, unit2;

  QString str = "<table>";
  const auto row = [&str](const QString& head, const QString& cell1, const QString& cell2 = QString()) {
    str += "<tr><td>" % head % "</td><td>" % cell1 % "</td>";
    str += cell2.isNull() ? QString() : QString("<td>&nbsp;&nbsp;%1</td>").arg(cell2);
    str += "</tr>";
  };

  IUnit::self().meter2distance(totalDistance, val1, unit1);
  const QString length = val1 % " " % unit1;
  QString climb = QString("%1-, %2-").arg(QChar(0x2197)).arg(QChar(0x2198));
  if (eleIsValid && totalAscent != NOFLOAT && totalDescent != NOFLOAT) {
    IUnit::self().meter2elevation(totalAscent, val1, unit1);
    IUnit::self().meter2elevation(totalDescent, val2, unit2);
    climb = QString("%1%2%3, %4%5%6").arg(QChar(0x2197)).arg(val1, unit1).arg(QChar(0x2198)).arg(val2, unit2);
  }
  row(tr("Length"), length, climb);

  const auto timeAndSpeed = [&](const QString& head, quint32 seconds) {
    if (timeIsValid && (seconds != NOTIME) && (seconds != 0)) {
      IUnit::self().seconds2time(seconds, val1, unit1);
      IUnit::self().meter2speed(totalDistance / seconds, val2, unit2);
      row(head, val1 % unit1, val2 % unit2);
    } else {
      row(head, "-", "-");
    }
  };
  timeAndSpeed(tr("Time"), totalElapsedSeconds);
  timeAndSpeed(tr("Moving"), totalElapsedSecondsMoving);

  const auto& [start, end] = getStartEnd();
  row(tr("Start"), start.isEmpty() ? "-" : start);
  row(tr("End"), end.isEmpty() ? "-" : end);
  row(tr("Points"), tr("%1 of %2").arg(cntVisiblePoints).arg(cntTotalPoints));

  const qreal energyUseCycling = energyCycling.getEnergyUseCycling();
  if (energyCycling.isValid() && energyUseCycling != NOFLOAT) {
    row(tr("Energy"), QString("%L1 kcal").arg(energyUseCycling, 0, 'f', 0));
  }
  str += "</table>";
  return str + getInfoWarnings();
}

QString CGisItemTrk::getInfoWarnings() const {
  QString str;
  const auto warn = [&](quint32 valid, quint32 invalid, const QString& text) {
    if ((allValidFlags & (valid | invalid)) == (valid | invalid)) {
      str += CUiTheme::spanBold(CUiTheme::Role::eError, text) % "<br/>";
    }
  };
  warn(CTrackData::trkpt_t::eValidEle, CTrackData::trkpt_t::eInvalidEle, tr("Invalid elevations!"));
  warn(CTrackData::trkpt_t::eValidTime, CTrackData::trkpt_t::eInvalidTime, tr("Invalid timestamps!"));
  warn(CTrackData::trkpt_t::eValidPos, CTrackData::trkpt_t::eInvalidPos, tr("Invalid positions!"));
  warn(CTrackData::trkpt_t::eValidSlope, CTrackData::trkpt_t::eInvalidSlope, tr("Invalid slopes!"));
  return str;
}

QString CGisItemTrk::getInfoRange() const {
  const CTrackData::trkpt_t* pt1 = mouseRange1;
  const CTrackData::trkpt_t* pt2 = mouseRange2;
  if (!trk.getVisibleRange(pt1, pt2) || (pt1 == pt2)) {
    return QString();
  }

  const CTrackData::range_stats_t& stats = getRangeStats(*pt1, *pt2);
  QString val, unit;

  // two lines with aligned columns: the bubble has to fit into a small graph
  QString str = "<table cellspacing='0' cellpadding='0'><tr><td>";
  IUnit::self().meter2distance(stats.distance, val, unit);
  str += getCardFigure(
      val + unit, totalDistance > 0 ? QString("%1%").arg(stats.distance * 100 / totalDistance, 0, 'f', 0) : QString());
  str += "</td>";

  const auto cell = [&str](const QString& figure) { str += "<td>&nbsp;&nbsp;&nbsp;" + figure + "</td>"; };
  if ((stats.seconds != NOFLOAT) && (stats.seconds != 0)) {
    const quint32 seconds = stats.seconds;
    IUnit::self().meter2speed(stats.perSecond(stats.distance), val, unit);
    cell(getCardFigure(getCardTime(seconds, seconds < 3600), val + unit));
  }
  str += "</tr>";

  if ((stats.ascent != NOFLOAT) && (stats.descent != NOFLOAT)) {
    const auto climb = [&](qreal delta, const QChar& arrow) {
      QStringList details;
      if (const qreal slope = stats.slope(delta); slope != NOFLOAT) {
        IUnit::self().slope2string(slope, val, unit);
        details << val + unit;
      }
      if (const qreal rate = stats.climbRate(delta); rate != NOFLOAT) {
        IUnit::self().meter2speed(rate, val, unit);
        details << val + unit;
      }
      IUnit::self().meter2elevation(delta, val, unit);
      return getCardFigure(arrow + val + unit, details.join(", "));
    };
    str += "<tr><td>" + climb(stats.ascent, QChar(0x2197)) + "</td>";
    cell(climb(stats.descent, QChar(0x2198)));
    str += "</tr>";
  }
  return str + "</table>";
}

CGisItemTrk::info_trkpt_t CGisItemTrk::getInfoTrkPt(const CTrackData::trkpt_t& pt) const {
  info_trkpt_t info;
  QString val, unit;

  if (pt.idxTotal == pt.idxVisible) {
    info.index = tr("Index: %1").arg(pt.idxVisible);
  } else {
    info.index = tr("Index: visible %1, total %2").arg(pt.idxVisible).arg(pt.idxTotal);
  }

  if (totalElapsedSeconds != 0) {
    info.time = IUnit::datetime2string(pt.time, IUnit::eTimeFormatShortPlusSecs, QPointF(pt.lon, pt.lat) * DEG_TO_RAD);
  }

  IUnit::self().meter2elevation(pt.ele, val, unit);
  info.mainValues << info_trkpt_t::value_t{tr("Ele."), val + unit};
  if (pt.slope1 != NOFLOAT) {
    IUnit::self().slope2string(pt.slope1, val, unit);
    info.mainValues << info_trkpt_t::value_t{tr("Slope"), val + unit};
  }
  if (pt.speed != NOFLOAT) {
    IUnit::self().meter2speed(pt.speed, val, unit);
    info.mainValues << info_trkpt_t::value_t{tr("Speed"), val + unit};
  }

  if (pt.surfaceClass >= 0) {
    info.rows << info_trkpt_t::value_t{tr("Surface"),
                                       QString("%1 (%2), %3")
                                           .arg(CSurface::labelName(CSurface::label_e(pt.surfaceLabel)),
                                                CSurface::className(CSurface::class_e(pt.surfaceClass)),
                                                CSurface::wayTypeName(CSurface::waytype_e(pt.surfaceWay)))};
  }

  QStringList keys = pt.extensions.keys();
  keys.sort();

  const qsizetype more = keys.size() - 10;
  if (more > 0) {
    keys = keys.mid(0, 10);
  }

  for (const QString& key : std::as_const(keys)) {
    const CKnownExtension& ext = CKnownExtension::get(key);
    if (ext.known) {
      info.rows << info_trkpt_t::value_t{ext.nameLongText,
                                         QString("%1%2").arg(ext.valueFunc(pt) * ext.factor, 0, 'f', 1).arg(ext.unit)};
    } else {
      info.rows << info_trkpt_t::value_t{key.split("|").last(), pt.extensions[key].toString()};
    }
  }

  if (more > 0) {
    info.rows << info_trkpt_t::value_t{"", tr("... and %1 tags not displayed").arg(more)};
  }

  // search for track point information in the neighboring points
  const int idxMin = qMax(pt.idxTotal - 2, 0);
  const int idxMax = qMin(pt.idxTotal + 3, cntTotalPoints);
  for (int idx = idxMin; idx < idxMax; idx++) {
    const QString& desc = trk.getTrkPtByTotalIndex(idx)->desc;
    if (!desc.isEmpty()) {
      info.rows << info_trkpt_t::value_t{tr("Info"), desc};
      break;
    }
  }

  return info;
}

qint32 CGisItemTrk::getElevation(qint32 idx) const {
  const CTrackData::trkpt_t* trkpt = trk.getTrkPtByTotalIndex(idx);
  return trkpt != nullptr ? trkpt->ele : NOINT;
}

IScrOpt* CGisItemTrk::getScreenOptions(const QPoint& origin, IMouse* mouse) {
  if (scrOpt.isNull()) {
    scrOpt = new CScrOptTrk(this, origin, mouse);
  }
  return scrOpt;
}

static qint32 getIdxPointCloseBy(const QPoint& pos, const QPolygonF& line) {
  qint32 idx = 0;
  qint32 bestIdx = NOIDX;
  qint32 bestDst = NOINT;
  for (const QPointF& pt : line) {
    int dst = (pos - pt).manhattanLength();
    if (dst < bestDst) {
      bestIdx = idx;
      bestDst = dst;
    }
    ++idx;
  }

  return bestIdx;
}

QPointF CGisItemTrk::getPointCloseBy(const QPoint& screenPos) {
  QMutexLocker lock(&mutexItems);

  qint32 bestIdx = getIdxPointCloseBy(screenPos, lineSimple);
  return (NOIDX == bestIdx) ? NOPOINTF : lineSimple[bestIdx];
}

bool CGisItemTrk::isRangeSelected() const { return mouseRange1 != mouseRange2; }

static inline void updateExtrema(CGisItemTrk::limits_t& extrema, qreal val, const QPointF& pos) {
  if (NOFLOAT != val) {
    extrema.setMin(val, pos);
    extrema.setMax(val, pos);
  }
}

void CGisItemTrk::updateExtremaAndExtensions() {
  extrema = QHash<QString, limits_t>();
  limits_t extremaSpeed;
  limits_t extremaSlope;
  limits_t extremaEle;
  limits_t extremaProgress;
  limits_t extremaAscentRate;
  limits_t extremaDescentRate;
  limits_t extremaSectionAscentRate;
  limits_t extremaSectionDescentRate;

  existingExtensions = QSet<QString>();
  QSet<QString> nonRealExtensions;

  for (const CTrackData::trkpt_t& pt : trk) {
    if (pt.isHidden()) {
      continue;
    }

    const QStringList& keys = pt.extensions.keys();
    existingExtensions.unite({keys.begin(), keys.end()});

    const QPointF& pos = {pt.lon, pt.lat};
    for (const QString& key : keys) {
      bool isReal = false;
      qreal val = pt.extensions.value(key).toReal(&isReal);

      if (isReal) {
        if (!extrema.contains(key)) {
          extrema[key] = limits_t();
        }
        updateExtrema(extrema[key], val, pos);
      } else {
        nonRealExtensions << key;
      }
    }

    updateExtrema(extremaSpeed, pt.speed, pos);
    updateExtrema(extremaEle, (pt.ele == NOINT) ? NOFLOAT : pt.ele, pos);
    updateExtrema(extremaSlope, pt.slope1, pos);
    updateExtrema(extremaProgress, pt.distance, pos);
    updateExtrema(extremaAscentRate, pt.ascentRate, pos);
    updateExtrema(extremaDescentRate, pt.descentRate, pos);
    updateExtrema(extremaSectionAscentRate, pt.sectionAscentRate, pos);
    updateExtrema(extremaSectionDescentRate, pt.sectionDescentRate, pos);
  }

  if (extremaAscentRate.min < extremaAscentRate.max) {
    existingExtensions << CKnownExtension::internalAscentRate;
    extrema[CKnownExtension::internalAscentRate] = extremaAscentRate;
  }

  if (extremaDescentRate.min < extremaDescentRate.max) {
    existingExtensions << CKnownExtension::internalDescentRate;
    extrema[CKnownExtension::internalDescentRate] = extremaDescentRate;
  }

  if (extremaSectionAscentRate.min < extremaSectionAscentRate.max) {
    existingExtensions << CKnownExtension::internalSectionAscentRate;
    extrema[CKnownExtension::internalSectionAscentRate] = extremaSectionAscentRate;
  }

  if (extremaSectionDescentRate.min < extremaSectionDescentRate.max) {
    existingExtensions << CKnownExtension::internalSectionDescentRate;
    extrema[CKnownExtension::internalSectionDescentRate] = extremaSectionDescentRate;
  }

  if (extremaEle.min < extremaEle.max) {
    existingExtensions << CKnownExtension::internalEle;
    extrema[CKnownExtension::internalEle] = extremaEle;
  }

  if (extremaSlope.min < extremaSlope.max) {
    existingExtensions << CKnownExtension::internalSlope;
    extrema[CKnownExtension::internalSlope] = extremaSlope;
  }

  if (numeric_limits<qreal>::max() != extremaSpeed.min) {
    existingExtensions << CKnownExtension::internalSpeedDist;
    existingExtensions << CKnownExtension::internalSpeedTime;
    extrema[CKnownExtension::internalSpeedDist] = extremaSpeed;
    extrema[CKnownExtension::internalSpeedTime] = extremaSpeed;
  }

  if (numeric_limits<qreal>::max() != extremaProgress.min) {
    existingExtensions << CKnownExtension::internalProgress;
    extrema[CKnownExtension::internalProgress] = extremaProgress;
  }

  existingExtensions.subtract(nonRealExtensions);

  // kept while a new analysis runs, so a chosen color source survives editing the track
  const CSurfaceTrk::state_e stateSurface = surface->getState();
  if (stateSurface == CSurfaceTrk::eStateReady || stateSurface == CSurfaceTrk::eStateAnalyzing) {
    existingExtensions << CKnownExtension::internalSurface << CKnownExtension::internalWayType;
  } else {
    // without a database the chosen color source stays, too: the track details must not
    // reset it behind the user's back, and the user can still switch it there
    const QString& source = getColorizeSource();
    if (CKnownExtension::get(source).isCategorical()) {
      existingExtensions << source;
    }
  }
}

void CGisItemTrk::updateSurface() {
  {
    QMutexLocker lock(&mutexItems);
    surface->update(trk);
    updateExtremaAndExtensions();
  }
  if (propHandler != nullptr) {
    propHandler->setupData();
  }
  // only the details (surfaces, color source), the legend and the table of track points show surfaces
  updateVisuals(eVisualDetails | eVisualColorLegend | eVisualSurface, "updateSurface()");
  // the map shows the surfaces only as color source
  if (CKnownExtension::get(getColorizeSource()).isCategorical()) {
    CSurfaceDbManager::self().triggerCanvasUpdate();
  }
}

void CGisItemTrk::resetInternalData() {
  mouseClickFocus = nullptr;
  mouseMoveFocus = nullptr;
  resetMouseRange();

  delete dlgDetails;
}

void CGisItemTrk::verifyTrkPt(CTrackData::trkpt_t*& last, CTrackData::trkpt_t& trkpt) {
  trkpt.valid =
      (trkpt.ele != NOINT) ? quint32(CTrackData::trkpt_t::eValidEle) : quint32(CTrackData::trkpt_t::eInvalidEle);
  trkpt.valid |= (trkpt.lat < -90) || (trkpt.lat > 90) || (trkpt.lon < -180) || (trkpt.lon > 180)
                     ? quint32(CTrackData::trkpt_t::eInvalidPos)
                     : quint32(CTrackData::trkpt_t::eValidPos);

  if (trkpt.time.isValid()) {
    if (last != nullptr) {
      trkpt.valid |= (trkpt.time.toMSecsSinceEpoch() - last->time.toMSecsSinceEpoch()) < 0
                         ? quint32(CTrackData::trkpt_t::eInvalidTime)
                         : quint32(CTrackData::trkpt_t::eValidTime);
    } else {
      trkpt.valid |= CTrackData::trkpt_t::eValidTime;
    }

    last = &trkpt;
  } else {
    trkpt.valid |= CTrackData::trkpt_t::eInvalidTime;
  }

  trkpt.valid |= (trkpt.slope1 == NOFLOAT) || (trkpt.slope2 == NOFLOAT) ? quint32(CTrackData::trkpt_t::eInvalidSlope)
                                                                        : quint32(CTrackData::trkpt_t::eValidSlope);
}

void CGisItemTrk::consolidatePoints() {
  for (CTrackData::trkseg_t& seg : trk.segs) {
    if (seg.pts.empty()) {
      continue;
    }

    seg.pts.first().unsetFlag(CTrackData::trkpt_t::eFlagSubpt);
    seg.pts.last().unsetFlag(CTrackData::trkpt_t::eFlagSubpt);

    // a point with a description is never hidden; a file may still carry one
    for (CTrackData::trkpt_t& pt : seg.pts) {
      if (!pt.desc.isEmpty()) {
        pt.unsetFlag(CTrackData::trkpt_t::eFlagHidden);
      }
    }
  }
}

/**
   @brief Set the ascent and descent per time at each point: the least-squares slope of the elevation over time
          within ±5 min

   @param lintrk  the visible track points
 */
static void deriveWindowRates(const QVector<CTrackData::trkpt_t*>& lintrk) {
  constexpr qreal kHalfWindow = 300;  // [s]

  // the points with time and elevation: their time [s] and running sums, one more than points
  QVector<qreal> times;
  QVector<qreal> sumT = {0};
  QVector<qreal> sumE = {0};
  QVector<qreal> sumTT = {0};
  QVector<qreal> sumTE = {0};
  QDateTime start;
  for (CTrackData::trkpt_t* pt : lintrk) {
    pt->ascentRate = NOFLOAT;
    pt->descentRate = NOFLOAT;
    if (!pt->time.isValid() || (pt->ele == NOINT)) {
      continue;
    }
    if (!start.isValid()) {
      start = pt->time;
    }
    const qreal t = start.msecsTo(pt->time) / 1000.0;
    times << t;
    sumT << sumT.last() + t;
    sumE << sumE.last() + pt->ele;
    sumTT << sumTT.last() + t * t;
    sumTE << sumTE.last() + t * pt->ele;
  }
  if (times.isEmpty()) {
    return;
  }

  // the window [first, last) moves along with the points, in the order of their time
  qint32 first = 0;
  qint32 last = 0;
  for (CTrackData::trkpt_t* pt : lintrk) {
    if (!pt->time.isValid()) {
      continue;
    }
    const qreal t = start.msecsTo(pt->time) / 1000.0;
    while ((first < times.size()) && (times[first] < t - kHalfWindow)) {
      first++;
    }
    while ((last < times.size()) && (times[last] <= t + kHalfWindow)) {
      last++;
    }
    const qreal n = last - first;
    const qreal st = sumT[last] - sumT[first];
    const qreal se = sumE[last] - sumE[first];
    const qreal stt = sumTT[last] - sumTT[first];
    const qreal ste = sumTE[last] - sumTE[first];
    const qreal denom = n * stt - st * st;
    if ((n >= 3) && (denom > 0)) {
      const qreal rate = (n * ste - st * se) / denom;
      pt->ascentRate = qMax(rate, 0.0);
      pt->descentRate = qMax(-rate, 0.0);
    }
  }
}

/**
   @brief Set the ascent and descent per time of sections with an even climb

   Elevation over time is simplified to straight pieces (Douglas-Peucker). Each point gets the rate of its piece,
   breaks included.

   @param lintrk  the visible track points
 */
static void deriveSectionRates(const QVector<CTrackData::trkpt_t*>& lintrk) {
  // the largest deviation [m] of the elevation from a section's straight climb
  constexpr qreal kMaxEleDeviation = 30;

  // the points with time and elevation: their index into lintrk, time [s] and elevation [m]
  QVector<qint32> idx;
  QVector<qreal> times;
  QVector<qreal> eles;
  QDateTime start;
  for (qint32 i = 0; i < lintrk.size(); i++) {
    lintrk[i]->sectionAscentRate = NOFLOAT;
    lintrk[i]->sectionDescentRate = NOFLOAT;
    if (!lintrk[i]->time.isValid() || (lintrk[i]->ele == NOINT)) {
      continue;
    }
    if (!start.isValid()) {
      start = lintrk[i]->time;
    }
    idx << i;
    times << start.msecsTo(lintrk[i]->time) / 1000.0;
    eles << lintrk[i]->ele;
  }
  if (idx.size() < 2) {
    return;
  }

  QVector<bool> isSectionEnd(idx.size(), false);
  isSectionEnd.first() = true;
  isSectionEnd.last() = true;
  QVector<QPair<qint32, qint32>> stack = {{0, qint32(idx.size()) - 1}};
  while (!stack.isEmpty()) {
    const auto [first, last] = stack.takeLast();
    const qreal dt = times[last] - times[first];
    qreal maxDev = 0;
    qint32 maxK = -1;
    for (qint32 k = first + 1; k < last; k++) {
      const qreal f = dt > 0 ? (times[k] - times[first]) / dt : 0;
      const qreal dev = qAbs(eles[k] - (eles[first] + f * (eles[last] - eles[first])));
      if (dev > maxDev) {
        maxDev = dev;
        maxK = k;
      }
    }
    if (maxDev > kMaxEleDeviation) {
      isSectionEnd[maxK] = true;
      stack << QPair<qint32, qint32>(first, maxK) << QPair<qint32, qint32>(maxK, last);
    }
  }

  qint32 first = 0;
  for (qint32 k = 1; k < idx.size(); k++) {
    if (!isSectionEnd[k]) {
      continue;
    }
    const qreal dt = times[k] - times[first];
    if (dt > 0) {
      const qreal rate = (eles[k] - eles[first]) / dt;
      for (qint32 i = idx[first]; i <= idx[k]; i++) {
        lintrk[i]->sectionAscentRate = qMax(rate, 0.0);
        lintrk[i]->sectionDescentRate = qMax(-rate, 0.0);
      }
    }
    first = k;
  }
}

void CGisItemTrk::deriveSecondaryData() {
  consolidatePoints();

  qreal north = -90;
  qreal east = -180;
  qreal south = 90;
  qreal west = 180;

  // reset all secondary data
  allValidFlags = 0;
  cntInvalidPoints = 0;
  cntTotalPoints = 0;
  cntVisiblePoints = 0;
  timeStart = QDateTime();
  timeEnd = QDateTime();
  totalDistance = NOFLOAT;
  totalAscent = NOFLOAT;
  totalDescent = NOFLOAT;
  totalElapsedSeconds = NOTIME;
  totalElapsedSecondsMoving = NOTIME;

  trk.removeEmptySegments();

  // no data -> nothing to do
  if (trk.isEmpty()) {
    return;
  }

  activities.updateFlags();

  CTrackData::trkpt_t* lastValid = nullptr;
  CTrackData::trkpt_t* lastTrkpt = nullptr;
  qreal timestampStart = NOFLOAT;
  qint32 lastEle = NOINT;

  // linear list of pointers to visible track points
  QVector<CTrackData::trkpt_t*> lintrk;
  QVector<qreal> lons;

  for (CTrackData::trkpt_t& trkpt : trk) {
    trkpt.idxTotal = cntTotalPoints++;

    if (trkpt.isHidden()) {
      trkpt.reset();
      continue;
    }

    trkpt.idxVisible = cntVisiblePoints++;
    lintrk << &trkpt;

    lons << trkpt.lon;
    south = qMin(south, trkpt.lat);
    north = qMax(north, trkpt.lat);

    if (lastTrkpt != nullptr) {
      trkpt.deltaDistance = lastTrkpt->distanceTo(trkpt);
      trkpt.distance = lastTrkpt->distance + trkpt.deltaDistance;
      trkpt.elapsedSeconds = trkpt.time.toMSecsSinceEpoch() / 1000.0 - timestampStart;

      // ascent descent
      trkpt.ascent = lastTrkpt->ascent;
      trkpt.descent = lastTrkpt->descent;

      if (trkpt.ele == NOINT) {
        // no elevation: keep the sums, continue from the last valid elevation
      } else if (lastEle == NOINT) {
        lastEle = trkpt.ele;
      } else {
        qint32 delta = trkpt.ele - lastEle;

        if (qAbs(delta) >= ASCENT_THRESHOLD) {
          const qint32 step = (delta / ASCENT_THRESHOLD) * ASCENT_THRESHOLD;

          if (delta > 0) {
            trkpt.ascent += step;
          } else {
            trkpt.descent -= step;
          }
          lastEle += step;
        }
      }

      // time moving
      trkpt.elapsedSecondsMoving = lastTrkpt->elapsedSecondsMoving;
      qreal dt = (trkpt.time.toMSecsSinceEpoch() - lastTrkpt->time.toMSecsSinceEpoch()) / 1000.0;
      if (dt > 0 && ((trkpt.deltaDistance / dt) > 0.2)) {
        trkpt.elapsedSecondsMoving += dt;
      }
    } else {
      timeStart = trkpt.time;
      timestampStart = timeStart.toMSecsSinceEpoch() / 1000.0;
      lastEle = trkpt.ele;

      trkpt.deltaDistance = 0;
      trkpt.distance = 0;
      trkpt.ascent = 0;
      trkpt.descent = 0;
      trkpt.elapsedSeconds = 0;
      trkpt.elapsedSecondsMoving = 0;
    }

    lastTrkpt = &trkpt;
  }

  lonRange(lons, west, east);
  constexpr qreal kMargin = 0.0001 * DEG_TO_RAD;  // ~5m
  boundingRect = QRectF(QPointF(west * DEG_TO_RAD - kMargin, north * DEG_TO_RAD + kMargin),
                        QPointF(east * DEG_TO_RAD + kMargin, south * DEG_TO_RAD - kMargin));

  for (int p = 0; p < lintrk.size(); p++) {
    CTrackData::trkpt_t& trkpt = *lintrk[p];

    // the first point with a value 25m away in direction step, else the farthest one with a value, else trkpt
    auto pointAt = [&](int step, auto hasValue) -> const CTrackData::trkpt_t& {
      const CTrackData::trkpt_t* found = &trkpt;
      for (int n = p; n < lintrk.size() && (step > 0 || n > 0); n += step) {
        if (!hasValue(*lintrk[n])) {
          continue;
        }
        found = lintrk[n];
        if (qAbs(found->distance - trkpt.distance) >= 25) {
          break;
        }
      }
      return *found;
    };

    auto hasEle = [](const CTrackData::trkpt_t& pt) { return pt.ele != NOINT; };
    const CTrackData::trkpt_t& ele1 = pointAt(-1, hasEle);
    const CTrackData::trkpt_t& ele2 = pointAt(1, hasEle);
    if (hasEle(ele1) && hasEle(ele2) && ele1.distance < ele2.distance) {
      qreal a = qAtan((ele2.ele - ele1.ele) / (ele2.distance - ele1.distance));
      trkpt.slope1 = a * 360.0 / (2 * M_PI);
      trkpt.slope2 = qTan(trkpt.slope1 * DEG_TO_RAD) * 100;
    } else {
      trkpt.slope1 = NOFLOAT;
      trkpt.slope2 = NOFLOAT;
    }

    auto hasTime = [](const CTrackData::trkpt_t& pt) { return pt.time.isValid(); };
    const CTrackData::trkpt_t& time1 = pointAt(-1, hasTime);
    const CTrackData::trkpt_t& time2 = pointAt(1, hasTime);
    if (hasTime(time1) && hasTime(time2) && time1.time < time2.time) {
      trkpt.speed = (time2.distance - time1.distance) / (time1.time.msecsTo(time2.time) / 1000.0);
    } else {
      trkpt.speed = NOFLOAT;
    }

    // verify data
    verifyTrkPt(lastValid, trkpt);
    // add current status to allValidFlags
    allValidFlags |= trkpt.valid;
    if ((trkpt.valid & 0xFFFF0000) != 0) {
      cntInvalidPoints++;
    }
  }

  deriveWindowRates(lintrk);
  deriveSectionRates(lintrk);
  if (nullptr != lastTrkpt) {
    timeEnd = lastTrkpt->time;
    totalDistance = lastTrkpt->distance;
    totalAscent = lastTrkpt->ascent;
    totalDescent = lastTrkpt->descent;
    totalElapsedSeconds = lastTrkpt->elapsedSeconds;
    totalElapsedSecondsMoving = lastTrkpt->elapsedSecondsMoving;
  }

  activities.update();

  surface->update(trk);
  updateExtremaAndExtensions();
  // make sure we have a graph properties object by now
  if (propHandler == nullptr) {
    propHandler = new CPropertyTrk(*this);
  } else {
    propHandler->setupData();
  }

  setupInterpolation(interp.valid, interp.Q);

  energyCycling.compute();

  updateVisuals(eVisualAll, "deriveSecondaryData()");

  //    qDebug() << "--------------" << getName() << "------------------";
  //    qDebug() << "allValidFlags" << Qt::hex << allValidFlags;
  //    qDebug() << "totalDistance" << totalDistance;
  //    qDebug() << "totalAscent" << totalAscent;
  //    qDebug() << "totalDescent" << totalDescent;
  //    qDebug() << "totalElapsedSeconds" << totalElapsedSeconds;
  //    qDebug() << "totalElapsedSecondsMoving" << totalElapsedSecondsMoving;
}

void CGisItemTrk::findWaypointsCloseBy() {
  IGisProject* project = getParentProject();
  if (nullptr == project) {
    return;
  }

  qreal north = -90 * DEG_TO_RAD;
  qreal south = 90 * DEG_TO_RAD;
  QVector<qreal> lons;
  QVector<pointDP> line;
  // combine all segments to a single line
  for (CTrackData::trkpt_t& pt : trk) {
    pt.keyWpt.clear();
    pointDP dp(pt.lon * DEG_TO_RAD, pt.lat * DEG_TO_RAD, 0);
    dp.idx = pt.idxTotal;

    north = qMax(north, dp.y);
    south = qMin(south, dp.y);
    lons << pt.lon;

    line << dp;
  }

  if (line.isEmpty()) {
    return;
  }

  // the line's longitude range: east may pass 180°
  qreal west = 0;
  qreal east = 0;
  lonRange(lons, west, east);
  constexpr qreal OFFSET = 0.1 * DEG_TO_RAD;
  QRectF _boundingRect(QPointF(west * DEG_TO_RAD - OFFSET, north + OFFSET),
                       QPointF(east * DEG_TO_RAD + OFFSET, south - OFFSET));

  // convert coordinates of all waypoints into meter coordinates relative to the first track point
  point3D pt0 = line[0];
  QList<trkwpt_t> trkwpts;
  for (int i = 0; i < project->childCount(); i++) {
    CGisItemWpt* wpt = dynamic_cast<CGisItemWpt*>(project->child(i));
    if (wpt == nullptr) {
      continue;
    }

    // the waypoint east of the range's west end, as the range may pass 180°
    QPointF posRad = wpt->getPosition() * DEG_TO_RAD;
    if (posRad.x() < _boundingRect.left()) {
      posRad.rx() += 2 * M_PI;
    }
    if (!_boundingRect.contains(posRad)) {
      continue;
    }

    QPointF pos = wpt->getPosition();

    qreal a1 = 0, a2 = 0;
    qreal d = GPS_Math_Distance(pt0.x, pt0.y, pos.x() * DEG_TO_RAD, pos.y() * DEG_TO_RAD, a1, a2);

    trkwpt_t trkwpt;
    trkwpt.x = qCos(a1 * DEG_TO_RAD) * d;
    trkwpt.y = qSin(a1 * DEG_TO_RAD) * d;
    trkwpt.name = wpt->getName();
    trkwpt.key = wpt->getKey();

    trkwpts << trkwpt;
  }

  // convert all coordinates into meter relative to the first track point. This is slow, skip it if not needed.
  if (!trkwpts.isEmpty()) {
    for (pointDP& pt1 : line) {
      qreal a1 = 0, a2 = 0;
      qreal d = GPS_Math_Distance(pt0.x, pt0.y, pt1.x, pt1.y, a1, a2);

      pt1.x = qCos(a1 * DEG_TO_RAD) * d;
      pt1.y = qSin(a1 * DEG_TO_RAD) * d;
    }
  }

  bool doDeriveData = false;
  numberOfAttachedWpt = 0;
  for (const trkwpt_t& trkwpt : std::as_const(trkwpts)) {
    qreal minD = WPT_FOCUS_DIST_IN;
    qint32 index = NOIDX;

    for (const pointDP& pt : std::as_const(line)) {
      qreal d = (trkwpt.x - pt.x) * (trkwpt.x - pt.x) + (trkwpt.y - pt.y) * (trkwpt.y - pt.y);

      if (d < WPT_FOCUS_DIST_IN) {
        if (d < minD) {
          index = pt.idx;
          minD = d;
        }
      } else if (d > WPT_FOCUS_DIST_OUT) {
        CTrackData::trkpt_t* trkpt = const_cast<CTrackData::trkpt_t*>(trk.getTrkPtByTotalIndex(index));
        if (trkpt) {
          ++numberOfAttachedWpt;
          trkpt->keyWpt = trkwpt.key;
          if (trkpt->isHidden()) {
            trkpt->unsetFlag(CTrackData::trkpt_t::eFlagHidden);
            doDeriveData = true;
          }
        }

        index = NOIDX;
        minD = WPT_FOCUS_DIST_IN;
      }
    }

    if (index != NOIDX) {
      CTrackData::trkpt_t* trkpt = const_cast<CTrackData::trkpt_t*>(trk.getTrkPtByTotalIndex(index));
      if (trkpt) {
        ++numberOfAttachedWpt;
        trkpt->keyWpt = trkwpt.key;
        if (trkpt->isHidden()) {
          trkpt->unsetFlag(CTrackData::trkpt_t::eFlagHidden);
          doDeriveData = true;
        }
      }
    }
  }

  if (doDeriveData) {
    deriveSecondaryData();
  }
  updateVisuals(eVisualDetails | eVisualPlot, "findWaypointsCloseBy()");
}

bool CGisItemTrk::isCloseTo(const QPointF& pos) {
  QMutexLocker lock(&mutexItems);

  return GPS_Math_DistPointPolyline(lineSimple, pos) < 20;
}

bool CGisItemTrk::isWithin(const QRectF& area, selflags_t flags) {
  QPolygonF l;
  getPolylineDegFromData(l);
  return (flags & eSelectionTrk) ? IGisItem::isWithin(area, flags, l) : false;
}

void CGisItemTrk::gainUserFocus(bool yes) {
  keyUserFocus = yes ? key : key_t();
  widthInfoBox = MIN_WIDTH_INFO_BOX;
  IWksItem::updateItem();
}

void CGisItemTrk::looseUserFocus() {
  if (keyUserFocus == key) {
    keyUserFocus.clear();
  }
  IWksItem::updateItem();
}

void CGisItemTrk::edit() {
  if (dlgDetails.isNull()) {
    dlgDetails = new CDetailsTrk(*this);
    dlgDetails->setObjectName(getName());
  }

  CMainWindow::self().addWidgetToTab(dlgDetails);
}

bool CGisItemTrk::cut() {
  if (nullptr == mouseClickFocus) {
    return false;
  }

  CCutTrk dlg(CMainWindow::getBestWidgetForParent());
  if (dlg.exec() == QDialog::Rejected) {
    return false;
  }

  mouseMoveFocus = nullptr;

  qint32 idxMouse = mouseClickFocus->idxTotal;
  CCutTrk::mode_e mode = dlg.getMode();
  CCutTrk::cutmode_e cutMode = dlg.getCutMode();

  // if the cut action results into cloning a track, the calling method should
  // ask if the original track should be removed. As a track can't delete itself
  // this has to be done from the outside of this method.
  bool askToDeleteOriginal = dlg.createClone() || (mode == CCutTrk::eModeKeepBoth);

  // askToDeleteOriginal = store result as clone
  if (askToDeleteOriginal) {
    // clone first part?
    if ((mode & (CCutTrk::eModeKeepBoth | CCutTrk::eModeKeepFirst)) != 0) {
      int idx = cutMode == CCutTrk::eCutMode1 ? idxMouse - 1 : idxMouse;
      if (idx < 0) {
        idx = 0;
      }

      QString name = getName() % QString(" (%1 - %2)").arg(0).arg(idx);
      IGisProject* project = nullptr;
      if (!getNameAndProject(name, project, tr("track"))) {
        return false;
      }

      new CGisItemTrk(name, 0, idx, trk, project);
    }

    // clone second part?
    if ((mode & (CCutTrk::eModeKeepBoth | CCutTrk::eModeKeepSecond)) != 0) {
      QString name = getName() % QString(" (%1 - %2)").arg(idxMouse).arg(cntTotalPoints - 1);
      IGisProject* project = nullptr;
      if (!getNameAndProject(name, project, tr("track"))) {
        return false;
      }

      new CGisItemTrk(name, idxMouse, cntTotalPoints - 1, trk, project);
    }
  } else {
    // if the result is not a clone, the track's list of segments and trackpoints
    // has to be reduced. This is done by copying points into a new trackpoint list
    // that replaces the original one.
    int removeStart = ((mode & CCutTrk::eModeKeepFirst) != 0) ? idxMouse + 1 : 0;
    int removeEnd = ((mode & CCutTrk::eModeKeepFirst) != 0) ? cntTotalPoints : idxMouse - 1;

    for (CTrackData::trkseg_t& seg : trk.segs) {
      if (seg.isEmpty()) {
        continue;
      }

      if (removeStart <= seg.pts.first().idxTotal && seg.pts.last().idxTotal <= removeEnd) {
        // remove all points for segments, that are completely in [removeStart; removeEnd]
        seg.pts.clear();
      } else if (isInRange(removeStart, seg.pts.first().idxTotal, seg.pts.last().idxTotal) ||
                 isInRange(removeEnd, seg.pts.first().idxTotal, seg.pts.last().idxTotal)) {
        QVector<CTrackData::trkpt_t> pts;

        for (const CTrackData::trkpt_t& pt : std::as_const(seg.pts)) {
          if (!(removeStart <= pt.idxTotal && pt.idxTotal <= removeEnd)) {
            pts << pt;
          }
        }

        seg.pts = pts;
      }
      // else: keep any segments, that are not in [removeStart; removeEnd]
    }
    deriveSecondaryData();
    changed(tr("Permanently removed points %1..%2").arg(removeStart).arg(removeEnd), "://icons/TrkCut.svgt");
  }

  return askToDeleteOriginal;
}

bool CGisItemTrk::addTrkPtDesc() {
  if (nullptr == mouseClickFocus) {
    return false;
  }

  const QString& desc = QInputDialog::getText(CMainWindow::self().getBestWidgetForParent(), tr("Track Point Info..."),
                                              tr("Enter some text to be attached to this track point:"));

  if (desc.isEmpty()) {
    return false;
  }

  if (trk.setTrkPtDesc(mouseClickFocus->idxTotal, desc)) {
    changed(tr("Add track point desc.: %1").arg(desc), "://icons/I.svgt");
    return true;
  }
  return false;
}

bool CGisItemTrk::setTrkPtDesc(int idxTotal, const QString& desc) {
  if (trk.setTrkPtDesc(idxTotal, desc)) {
    changed(tr("Changed track point desc.: %1").arg(desc), "://icons/I.svgt");
    return true;
  }
  return false;
}

bool CGisItemTrk::delTrkPtDesc(const QList<int>& idxTotal) {
  if (trk.delTrkPtDesc(idxTotal)) {
    changed(tr("Removed track point desc."), "://icons/DeleteMultiple.svgt");
    return true;
  }
  return false;
}

void CGisItemTrk::reverse() {
  QString name = getName() % "_rev";
  IGisProject* project = nullptr;
  if (!getNameAndProject(name, project, tr("track"))) {
    return;
  }

  // start with a 1:1 copy of the first track
  CGisItemTrk* trk1 = new CGisItemTrk(*this, project, NOIDX, false);
  trk1->trk.name = name;
  /*
      clear track data, item key and history. To clear the history is important as
      the original track's history would restore the original key

   */
  trk1->trk.segs.clear();
  trk1->key.clear();
  trk1->history.events.clear();
  trk1->flags |= eFlagWriteAllowed;

  for (const CTrackData::trkseg_t& seg : std::as_const(trk.segs)) {
    CTrackData::trkseg_t seg1;
    for (const CTrackData::trkpt_t& pt : seg.pts) {
      CTrackData::trkpt_t pt1 = pt;
      pt1.time = QDateTime();

      seg1.pts.push_front(pt1);
    }
    trk1->trk.segs.push_front(seg1);
  }
  // restore secondary data and create a new history
  trk1->deriveSecondaryData();
  trk1->setupHistory();
  trk1->updateDecoration(eMarkChanged, eMarkNone);
}

void CGisItemTrk::combine(const QList<IGisItem::key_t>& keys) {
  if (keys.isEmpty()) {
    return;
  }

  QString name = getName() % " & other";
  IGisProject* projectNew = nullptr;
  if (!getNameAndProject(name, projectNew, tr("track"))) {
    return;
  }

  // start with a 1:1 copy of the first track
  CGisItemTrk* trk1 = new CGisItemTrk(*this, projectNew, NOIDX, false);
  // replace name
  trk1->trk.name = name;

  /*
      clear track data, item key and history. To clear the history is important as
      the original track's history would restore the original key

   */
  trk1->trk.segs.clear();
  trk1->key.clear();
  trk1->history.events.clear();
  trk1->flags |= eFlagWriteAllowed;

  // copy the segments of all tracks to new track
  CGisWorkspace& gis = CGisWorkspace::self();
  for (const IGisItem::key_t& key : keys) {
    CGisItemTrk* trk2 = dynamic_cast<CGisItemTrk*>(gis.getItemByKey(key));
    if (nullptr == trk2) {
      continue;
    }

    trk1->trk.segs += trk2->trk.segs;
  }

  // restore secondary data and create a new history
  trk1->deriveSecondaryData();
  trk1->setupHistory();
  trk1->updateDecoration(eMarkChanged, eMarkNone);
}

bool CGisItemTrk::adjustIndicesForRemoveOperations(qint32& idx1, qint32& idx2) {
  if (NOIDX == idx1) {
    return false;
  }

  // if first index is the first point adjust index to hide it, too
  if (trk.isTrkPtFirstVisible(idx1)) {
    idx1--;
  }
  // if second index is the last point adjust index to hide it, too
  if (trk.isTrkPtLastVisible(idx2)) {
    idx2++;
  }

  // abort if there is no point between idx1 and idx2
  if (idx1 + 1 == idx2) {
    return false;
  }

  // special case for a single point
  if (idx1 == idx2) {
    --idx1;
    ++idx2;
  }
  return true;
}

void CGisItemTrk::hideSelectedPoints() {
  if (isOnDevice()) {
    return;
  }

  // read start/stop indices
  qint32 idx1, idx2;
  getMouseRange(idx1, idx2, true);

  if (!adjustIndicesForRemoveOperations(idx1, idx2)) {
    return;
  }

  // iterate over all segments and delete points between idx1 and idx2
  for (CTrackData::trkpt_t& trkpt : trk) {
    if ((idx1 < trkpt.idxTotal) && (trkpt.idxTotal < idx2) && trkpt.desc.isEmpty() && trkpt.keyWpt.item.isEmpty()) {
      trkpt.setFlag(CTrackData::trkpt_t::eFlagHidden);
    }
  }
  deriveSecondaryData();
  if (idx1 + 1 == idx2 - 1) {
    changed(tr("Hide point %1.").arg(idx1 + 1), "://icons/PointHide.svgt");
  } else {
    changed(tr("Hide points %1..%2.").arg(idx1 + 1).arg(idx2 - 1), "://icons/PointHide.svgt");
  }
}

void CGisItemTrk::deleteSelectedPoints() {
  if (isOnDevice()) {
    return;
  }

  // read start/stop indices
  qint32 idx1, idx2;
  getMouseRange(idx1, idx2, true);

  if (!adjustIndicesForRemoveOperations(idx1, idx2)) {
    return;
  }

  for (CTrackData::trkseg_t& seg : trk.segs) {
    QVector<CTrackData::trkpt_t> pts;
    for (const CTrackData::trkpt_t& pt : std::as_const(seg.pts)) {
      if (idx1 < pt.idxTotal && pt.idxTotal < idx2) {
        continue;
      }

      pts << pt;
    }

    seg.pts = pts;
  }

  mouseRange1 = trk.getTrkPtByTotalIndex(idx1);
  mouseRange2 = trk.getTrkPtByTotalIndex(idx1 + 1);
  mouseMoveFocus = nullptr;

  deriveSecondaryData();
  if (idx1 + 1 == idx2 - 1) {
    changed(tr("Delete point %1.").arg(idx1 + 1), "://icons/DeleteOne.svgt");
  } else {
    changed(tr("Delete points %1..%2.").arg(idx1 + 1).arg(idx2 - 1), "://icons/DeleteMultiple.svgt");
  }
}

void CGisItemTrk::showSelectedPoints() {
  if (isOnDevice()) {
    return;
  }

  qint32 idx1, idx2;
  getMouseRange(idx1, idx2, true);

  if (NOIDX == idx1) {
    return;
  }

  for (CTrackData::trkpt_t& trkpt : trk) {
    if (isInRange(trkpt.idxTotal, idx1, idx2)) {
      trkpt.unsetFlag(CTrackData::trkpt_t::eFlagHidden);
    }
  }

  deriveSecondaryData();
  changed(tr("Show points."), "://icons/PointShow.svgt");
}

void CGisItemTrk::copySelectedPoints() const {
  qint32 idx1, idx2;
  getMouseRange(idx1, idx2, true);

  if (NOIDX == idx1) {
    return;
  }

  QString name = getName() % QString(" (%1 - %2)").arg(idx1).arg(idx2);
  IGisProject* project = nullptr;
  if (!getNameAndProject(name, project, tr("track"))) {
    return;
  }

  new CGisItemTrk(name, idx1, idx2, trk, project);
}

void CGisItemTrk::drawItem(QPainter& p, const QPolygonF& viewport, QList<QRectF>& blockedAreas, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);

  lineSimple.clear();
  lineFull.clear();

  if (!isVisible(boundingRect, viewport, gis)) {
    return;
  }

  if (trk.segs.isEmpty()) {
    return;
  }

  QPointF pt1;
  QPointF p1 = viewport[0];
  QPointF p2 = viewport[2];
  gis->convertRad2Px(p1);
  gis->convertRad2Px(p2);
  QRectF extViewport(p1, p2);

  if (mode == eModeNormal) {
    // in normal mode the trackline without points marked as deleted is drawn
    for (const CTrackData::trkpt_t& pt : trk) {
      if (pt.isHidden()) {
        continue;
      }

      pt1.setX(pt.lon);
      pt1.setY(pt.lat);
      pt1 *= DEG_TO_RAD;
      lineSimple << pt1;
    }
  } else {
    // in full mode the complete track including points marked as deleted
    // is drawn as gray line first. Then the track without points marked as
    // deleted is drawn with it's configured color
    for (const CTrackData::trkpt_t& pt : trk) {
      pt1.setX(pt.lon);
      pt1.setY(pt.lat);
      pt1 *= DEG_TO_RAD;

      lineFull << pt1;

      if (pt.isHidden()) {
        continue;
      }

      lineSimple << pt1;
    }
  }
  gis->convertRad2Px(lineSimple);
  gis->convertRad2Px(lineFull);

  // draw the full line first
  if (mode == eModeRange) {
    QList<QPolygonF> lines;
    splitLineToViewport(lineFull, extViewport, lines);

    p.setPen(QPen(Qt::lightGray, penWidthBg, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    for (const QPolygonF& l : std::as_const(lines)) {
      p.drawPolyline(l);
    }

    // One ellipse per repaint, then blit it per point: drawEllipse costs 4.2x a drawPixmap with
    // antialiasing on (995ns vs 235ns measured), and a track has thousands of points.
    const QPixmap bullet = makeBullet(p, Qt::darkGray);
    for (const QPolygonF& l : std::as_const(lines)) {
      for (const QPointF& pt : l) {
        p.drawPixmap(pt - QPointF(BULLET_SIZE / 2.0, BULLET_SIZE / 2.0), bullet);
      }
    }
  }
  // -------------------------

  // draw the reduced track line
  QList<QPolygonF> lines;
  splitLineToViewport(lineSimple, extViewport, lines);

  const CMainWindow& w = CMainWindow::self();
  if (key == keyUserFocus && w.isShowTrackHighlight()) {
    p.setPen(QPen(Qt::red, penWidthHi, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const QPolygonF& l : std::as_const(lines)) {
      p.drawPolyline(l);
    }
  }

  p.setBrush(color);
  p.setPen(penBackground);
  for (const QPolygonF& l : std::as_const(lines)) {
    p.drawPolyline(l);
    const QRectF& bounding = l.boundingRect();
    auto area = bounding.width() * bounding.height();
    if (!isNogo() && showArrows.val().toBool() && (area > (100 * 100))) {
      CDraw::arrows(l, extViewport, p, 2, 120, lineScale.val().toDouble());
    }
  }

  if (getColorizeSource().isEmpty()) {
    // use the track's ordinary color
    penForeground.setColor(color);
    p.setPen(penForeground);
    for (const QPolygonF& l : std::as_const(lines)) {
      p.drawPolyline(l);
    }
  } else if (getColorizeSource() == "activity") {
    drawColorizedByActivity(p);
  } else if (CKnownExtension::get(getColorizeSource()).isCategorical()) {
    drawColorizedByCategory(p);
  } else {
    drawColorized(p);
  }

  if (isNogo()) {
    for (const QPolygonF& l : std::as_const(lines)) {
      CDraw::nogos(l, extViewport, p, 80);
    }
  }

  // -------------------------
  bool skipDecorations = (!keyUserFocus.item.isEmpty() && (key != keyUserFocus));
  // draw min/max labels
  if (w.isShowMinMaxTrackLabels() && !skipDecorations) {
    const QStringList& keys = extrema.keys();
    for (const QString& key : keys) {
      if (key == CKnownExtension::internalProgress) {
        continue;
      }

      const limits_t& limit = extrema[key];
      QPointF posMin = limit.posMin * DEG_TO_RAD;
      QPointF posMax = limit.posMax * DEG_TO_RAD;

      gis->convertRad2Px(posMin);
      gis->convertRad2Px(posMax);

      p.setPen(QPen(Qt::white, 2));
      p.setBrush(Qt::darkGreen);
      p.drawEllipse(posMin, 5, 5);
      p.setBrush(Qt::darkRed);
      p.drawEllipse(posMax, 5, 5);
    }
  }

  // draw info points
  if (w.isShowTrackInfoPoints() && !skipDecorations) {
    const QFont& f = w.getMapFont();
    const int pointSize = f.pointSize();
    const int size = (pointSize + (f.bold() ? 3 : 2)) * 2;
    p.setFont(f);

    quint32 cnt = 1;
    QList<cluster> clusters;
    for (const CTrackData::trkpt_t& trkpt : trk) {
      if (trkpt.desc.isEmpty() || trkpt.isHidden()) {
        continue;
      }

      QPointF pos(trkpt.lon, trkpt.lat);
      pos *= DEG_TO_RAD;
      gis->convertRad2Px(pos);

      QRect r(0, 0, size, size);
      r.moveCenter(pos.toPoint());
      cluster::addToCluster(r, clusters, cnt++);
    }

    cluster::draw(clusters, p, size);
  }
}

void CGisItemTrk::drawLimitLabel(limit_type_e type, const QString& name, const QString& value, const QPointF& pos,
                                 QPainter& p, const QFontMetricsF& fm, QList<QRectF>& blockedAreas) {
  constexpr qint32 kGap = 4;
  constexpr qint32 kPaddingX = 6;
  constexpr qint32 kPaddingY = 2;

  const QFont& font = CMainWindow::self().getMapFont();
  QFont fontBold(font);
  fontBold.setBold(true);
  QFont fontSmall(font);
  fontSmall.setPointSizeF(QFontInfo(font).pointSizeF() * 0.85);

  const QString& prefix = type == eLimitTypeMin ? tr("min") : tr("max");
  const qreal xName = QFontMetricsF(fontSmall).horizontalAdvance(prefix) + kGap;
  const qreal xValue = xName + fm.horizontalAdvance(name) + kGap;
  const qreal width = xValue + QFontMetricsF(fontBold).horizontalAdvance(value);

  QRectF rect(0, 0, qCeil(width), qCeil(fm.height()));
  rect.moveBottomLeft(pos.toPoint() + QPoint(10, -10));
  rect.adjust(-kPaddingX, -kPaddingY, kPaddingX, kPaddingY);

  qint32 baseWidth = 10;
  qint32 basePos = 10;

  if (CDraw::doesOverlap(blockedAreas, rect)) {
    rect.moveBottomRight(pos.toPoint() + QPoint(-10, -10));
    basePos = rect.width() - 10;

    if (CDraw::doesOverlap(blockedAreas, rect)) {
      rect.moveTopLeft(pos.toPoint() + QPoint(10, 10));
      basePos = 10;

      if (CDraw::doesOverlap(blockedAreas, rect)) {
        rect.moveTopRight(pos.toPoint() + QPoint(-10, 10));
        basePos = rect.width() - 10;

        if (CDraw::doesOverlap(blockedAreas, rect)) {
          return;
        }
      }
    }
  }

  CDraw::bubble(p, rect.toRect(), pos.toPoint(), baseWidth, basePos);

  // no CDraw::text() here: its white halo is for text over map tiles and would glow on the bubble
  const QPointF baseline = rect.topLeft() + QPointF(kPaddingX, kPaddingY + fm.ascent());
  QColor colorDim = QGuiApplication::palette().color(QPalette::WindowText);
  colorDim.setAlphaF(0.65);
  p.setPen(colorDim);
  p.setFont(fontSmall);
  p.drawText(baseline, prefix);
  p.setPen(CUiTheme::foreground(type == eLimitTypeMin ? CUiTheme::Role::eOk : CUiTheme::Role::eError));
  p.setFont(font);
  p.drawText(baseline + QPointF(xName, 0), name);
  p.setFont(fontBold);
  p.drawText(baseline + QPointF(xValue, 0), value);

  blockedAreas << rect;
}

void CGisItemTrk::setPen(QPainter& p, QPen& pen, trkact_t act) const {
  pen.setColor((act == CTrackData::trkpt_t::eAct20None) ? color : CActivityTrk::getDescriptor(act).color);
  p.setPen(pen);
}

void CGisItemTrk::drawColorizedByActivity(QPainter& p) const {
  QPen pen;
  pen.setWidth(penWidthFg);
  pen.setCapStyle(Qt::RoundCap);

  for (const CTrackData::trkseg_t& segment : trk.segs) {
    const CTrackData::trkpt_t* ptPrev = nullptr;

    for (const CTrackData::trkpt_t& pt : segment.pts) {
      if (pt.isHidden()) {
        continue;
      }
      if (nullptr == ptPrev) {
        setPen(p, pen, pt.getAct());
        ptPrev = &pt;
        continue;
      }

      p.drawLine(lineSimple[ptPrev->idxVisible], lineSimple[pt.idxVisible]);

      if (ptPrev->getAct() != pt.getAct()) {
        setPen(p, pen, pt.getAct());
      }

      ptPrev = &pt;
    }
  }
}

void CGisItemTrk::drawColorizedByCategory(QPainter& p) const {
  const CKnownExtension ext = CKnownExtension::get(getColorizeSource());
  // a stretch without a category (no database, analysis still running) gets the track's ordinary color
  auto colorOf = [&](const CTrackData::trkpt_t& pt) {
    const qreal value = ext.valueFunc(pt);
    const qint32 idx = value == NOFLOAT ? -1 : qRound(value);
    return (idx >= 0 && idx < ext.categories.size()) ? ext.categories[idx].color : color;
  };
  // one point for all changes: the value functions read only its surface fields
  CTrackData::trkpt_t ptChange;
  auto colorOfInfo = [&](const CSurface::info_t& info) {
    ptChange.surfaceClass = info.cls;
    ptChange.surfaceWay = info.way;
    ptChange.surfaceLabel = info.label;
    return colorOf(ptChange);
  };

  QPen pen;
  pen.setWidth(penWidthFg);
  pen.setCapStyle(Qt::RoundCap);
  auto drawPiece = [&](const QPointF& from, const QPointF& to, const QColor& colorPiece) {
    pen.setColor(colorPiece);
    p.setPen(pen);
    p.drawLine(from, to);
  };

  // each leg in the colors of its samples, as the analysis counts them
  for (const CTrackData::trkseg_t& segment : trk.segs) {
    const CTrackData::trkpt_t* ptPrev = nullptr;
    for (const CTrackData::trkpt_t& pt : segment.pts) {
      if (pt.isHidden()) {
        continue;
      }
      if (ptPrev != nullptr) {
        const QPointF& start = lineSimple[ptPrev->idxVisible];
        const QPointF& end = lineSimple[pt.idxVisible];
        QPointF from = start;
        QColor colorPiece = colorOf(*ptPrev);
        for (const CSurfaceAnalyzer::change_t& change : surface->getChanges(ptPrev->idxTotal)) {
          const QPointF to = start + (end - start) * change.fraction;
          drawPiece(from, to, colorPiece);
          from = to;
          colorPiece = colorOfInfo(change.info);
        }
        drawPiece(from, end, colorPiece);
      }
      ptPrev = &pt;
    }
  }
}

void CGisItemTrk::drawColorized(QPainter& p) const {
  auto valueFunc = CKnownExtension::get(getColorizeSource()).valueFunc;

  QImage colors(1, 256, QImage::Format_RGB888);
  QPainter colorsPainter(&colors);

  QLinearGradient colorsGradient(colors.rect().topLeft(), colors.rect().bottomLeft());
  colorsGradient.setColorAt(1.0, QColor(0, 0, 255));    // blue
  colorsGradient.setColorAt(0.6, QColor(0, 255, 0));    // green
  colorsGradient.setColorAt(0.4, QColor(255, 255, 0));  // yellow
  colorsGradient.setColorAt(0.0, QColor(255, 0, 0));    // red
  colorsPainter.fillRect(colors.rect(), colorsGradient);

  const qreal factor = CKnownExtension::get(getColorizeSource()).factor;
  // once per draw: one range for the whole line, even if it changes meanwhile
  const qreal limitLow = getColorizeLimitLow();
  const qreal limitHigh = getColorizeLimitHigh();

  for (const CTrackData::trkseg_t& segment : trk.segs) {
    const CTrackData::trkpt_t* ptPrev = nullptr;
    QColor colorStart;

    for (const CTrackData::trkpt_t& pt : segment.pts) {
      if (pt.isHidden()) {
        continue;
      }
      if (nullptr == ptPrev) {
        ptPrev = &pt;
        continue;
      }

      float colorAt = (factor * valueFunc(pt) - limitLow) / (limitHigh - limitLow);
      colorAt = qMin(qMax(colorAt, 0.f), 1.f);

      const QColor& colorEnd = colors.pixel(0, ((1.f - colorAt) * 255.f));
      if (!colorStart.isValid()) {
        colorStart = colorEnd;
      }

      QLinearGradient grad(lineSimple[ptPrev->idxVisible], lineSimple[pt.idxVisible]);
      grad.setColorAt(0.f, colorStart);
      grad.setColorAt(1.f, colorEnd);

      QPen pen;
      pen.setBrush(QBrush(grad));
      pen.setWidth(penWidthFg);
      pen.setCapStyle(Qt::RoundCap);

      p.setPen(pen);
      p.drawLine(lineSimple[ptPrev->idxVisible], lineSimple[pt.idxVisible]);

      ptPrev = &pt;
      colorStart = colorEnd;
    }
  }
}

ILimitStore& CGisItemTrk::sharedColorLimits() {
  static CLimitShared shared("TrackDetails/Style");
  return shared;
}

/** @return @p val in the shown unit; the extrema of the slope are in degrees */
static qreal shownExtremum(const QString& source, qreal val) {
  if (source == CKnownExtension::internalSlope) {
    QString unit;
    IUnit::self().slope2unit(val, val, unit);
  }
  return val;
}

qreal CGisItemTrk::getMin(const QString& source) const {
  const CKnownExtension ext = CKnownExtension::get(source);
  if (ext.isCategorical()) {
    return ext.minimum;
  }
  return extrema.contains(source) ? shownExtremum(source, extrema.value(source).min * ext.factor) : NOFLOAT;
}

qreal CGisItemTrk::getMax(const QString& source) const {
  const CKnownExtension ext = CKnownExtension::get(source);
  if (ext.isCategorical()) {
    return ext.maximum;
  }
  return extrema.contains(source) ? shownExtremum(source, extrema.value(source).max * ext.factor) : NOFLOAT;
}

qreal CGisItemTrk::getMinProp(const QString& source) const {
  return propHandler == nullptr ? NOFLOAT : propHandler->propBySource(source).min;
}

qreal CGisItemTrk::getMaxProp(const QString& source) const {
  return propHandler == nullptr ? NOFLOAT : propHandler->propBySource(source).max;
}

QString CGisItemTrk::getUnitProp(const QString& source) const {
  return propHandler == nullptr ? QString() : propHandler->propBySource(source).unit;
}

QStringList CGisItemTrk::getExistingDataSources() const {
  QStringList known;
  QStringList unknown;

  for (const QString& key : existingExtensions) {
    if (CKnownExtension::isKnown(key)) {
      known << key;
    } else {
      unknown << key;
    }
  }

  auto stringSort = [](const QString& s1, const QString& s2) { return s1.toLower() < s2.toLower(); };

  std::sort(known.begin(), known.end(), stringSort);
  std::sort(unknown.begin(), unknown.end(), stringSort);

  return known + unknown;
}

void CGisItemTrk::setColorizeSource(QString src) {
  if (src != getColorizeSource()) {
    colorLimit = &colorLimits.get(src);
    updateHistory(eVisualColorLegend | eVisualDetails);
  }
}

void CGisItemTrk::setColorizeLimitLow(qreal limit) {
  colorLimit->setMin(limit);
  updateHistory(eVisualColorLegend | eVisualDetails);
}

void CGisItemTrk::setColorizeLimitHigh(qreal limit) {
  colorLimit->setMax(limit);
  updateHistory(eVisualColorLegend | eVisualDetails);
}

QString CGisItemTrk::getColorizeUnit() const { return CKnownExtension::get(getColorizeSource()).unit; }

void CGisItemTrk::drawItem(QPainter& p, const QRectF& viewport, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);

  if (trk.segs.isEmpty()) {
    return;
  }

  if (hasUserFocus() && mouseMoveFocus && (mode != eModeRange)) {
    drawInfoTrkPt(p, viewport, gis);
  }

  if (!scrOpt.isNull() && mouseClickFocus) {
    QPointF anchor(mouseClickFocus->lon, mouseClickFocus->lat);
    anchor *= DEG_TO_RAD;
    gis->convertRad2Px(anchor);

    // drawn once per repaint, so the ellipse cost does not matter here
    p.save();
    USE_ANTI_ALIASING(p, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QRectF(anchor - QPointF(BULLET_SIZE / 2.0, BULLET_SIZE / 2.0), QSizeF(BULLET_SIZE, BULLET_SIZE)));
    p.restore();
  }

  drawRange(p, gis);
}

/** @brief Draw a thin bar filled up to @p share (0..1), with a knob at the end of the filled part */
static void drawProgressBar(QPainter& p, const QRectF& rect, qreal share) {
  constexpr qreal kKnobRadius = 4;
  const QPalette& palette = QGuiApplication::palette();
  const QColor& colorFilled = palette.color(QPalette::Active, QPalette::Highlight);
  QColor colorGroove = palette.color(QPalette::WindowText);
  colorGroove.setAlphaF(0.18);

  // the round caps add half of the pen's width at both ends
  const qreal cap = rect.height() / 2;
  const QPointF begin(rect.left() + cap, rect.center().y());
  const QPointF end(rect.right() - cap, rect.center().y());
  const QPointF knob = begin + share * (end - begin);
  p.setPen(QPen(colorGroove, rect.height(), Qt::SolidLine, Qt::RoundCap));
  p.drawLine(begin, end);
  p.setPen(QPen(colorFilled, rect.height(), Qt::SolidLine, Qt::RoundCap));
  p.drawLine(begin, knob);
  p.setPen(QPen(CDraw::bubbleBackground(), 1.5));
  p.setBrush(colorFilled);
  p.drawEllipse(knob, kKnobRadius, kKnobRadius);
}

void CGisItemTrk::drawInfoTrkPt(QPainter& p, const QRectF& viewport, CGisDraw* gis) {
  constexpr qint32 kPadding = 6;
  constexpr qint32 kGapBlock = 4;
  constexpr qint32 kGapColumn = 12;
  constexpr qint32 kGapName = 4;
  constexpr qint32 kGapBar = 1;
  constexpr qint32 kBarHeight = 3;
  constexpr qint32 kMaxWidthRow = 400;
  constexpr qint32 kColumns = 3;
  // distance of the box to the track point
  constexpr qint32 kPointerOffset = 50;
  // distance of the box to the border of the canvas
  constexpr qint32 kMargin = 5;
  constexpr qint32 kPointerWidth = 18;
  constexpr qint32 kPointerPos = 21;

  const CTrackData::trkpt_t& pt = *mouseMoveFocus;
  QPointF pos(pt.lon, pt.lat);
  pos *= DEG_TO_RAD;
  gis->convertRad2Px(pos);
  if (!viewport.contains(pos)) {
    // the graphs and the table of points set the focus to points outside of the map, too
    return;
  }
  const QPoint& anchor = pos.toPoint();
  const info_trkpt_t& info = getInfoTrkPt(pt);

  struct bar_t {
    qreal share;
    QString done;
    QString remaining;
  };
  QList<bar_t> bars;
  QString val1, unit1, val2, unit2;
  // hidden points have no distance and no time
  if (!pt.isHidden()) {
    IUnit::self().meter2distance(pt.distance, val1, unit1);
    IUnit::self().meter2distance(totalDistance - pt.distance, val2, unit2);
    bars << bar_t{totalDistance > 0 ? pt.distance / totalDistance : 0, val1 + unit1, val2 + unit2};
  }
  if (!pt.isHidden() && totalElapsedSeconds != 0 && totalElapsedSecondsMoving != 0 &&
      totalElapsedSecondsMoving != NOTIME) {
    IUnit::self().seconds2time(pt.elapsedSecondsMoving, val1, unit1);
    IUnit::self().seconds2time(totalElapsedSecondsMoving - pt.elapsedSecondsMoving, val2, unit2);
    bars << bar_t{pt.elapsedSecondsMoving / totalElapsedSecondsMoving, val1 + unit1, val2 + unit2};
  }

  const QFont& font = CMainWindow::self().getMapFont();
  QFont fontBold(font);
  fontBold.setBold(true);
  QFont fontSmall(font);
  fontSmall.setPointSizeF(QFontInfo(font).pointSizeF() * 0.85);
  const QFontMetrics fm(font);
  const QFontMetrics fmBold(fontBold);
  const QFontMetrics fmSmall(fontSmall);

  // The width only grows while the track has the focus. By that the box does not jump between sizes.
  for (const bar_t& bar : std::as_const(bars)) {
    // the percentage is centered, the wider side counts twice
    const qint32 side = qMax(fmBold.horizontalAdvance(bar.done), fm.horizontalAdvance(bar.remaining));
    widthInfoBox = qMax(widthInfoBox, 2 * (side + kGapColumn) + fm.horizontalAdvance("100%"));
  }
  for (const info_trkpt_t::value_t& value : std::as_const(info.mainValues)) {
    const qint32 width = fmSmall.horizontalAdvance(value.name) + kGapName + fmBold.horizontalAdvance(value.text);
    widthInfoBox = qMax(widthInfoBox, kColumns * (width + kGapColumn));
  }
  widthInfoBox =
      qMax(widthInfoBox, fmSmall.horizontalAdvance(info.time) + kGapColumn + fmSmall.horizontalAdvance(info.index));

  const qint32 maxWidthName = 22 * fm.averageCharWidth();
  const qint32 maxWidthRow = qMax(widthInfoBox, kMaxWidthRow);
  qint32 widthName = 0;
  for (const info_trkpt_t::value_t& row : std::as_const(info.rows)) {
    widthName = qMax(widthName, qMin(fm.horizontalAdvance(row.name), maxWidthName));
  }
  const qint32 xText = widthName + kGapColumn;
  constexpr int kFlagsText = Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap;
  QList<qint32> heights;
  qint32 heightRows = 0;
  for (const info_trkpt_t::value_t& row : std::as_const(info.rows)) {
    const QRect& rect = fm.boundingRect(QRect(0, 0, maxWidthRow - xText, 0), kFlagsText, row.text);
    widthInfoBox = qMax(widthInfoBox, xText + rect.width());
    heights << qMax(rect.height(), fm.height());
    heightRows += heights.last();
  }

  const qint32 width = widthInfoBox;
  const qint32 heightBar = fm.height() + kGapBar + kBarHeight + kGapBlock;
  const qint32 heightMain = fmBold.height() + kGapBlock;
  const qint32 height =
      bars.size() * heightBar + heightMain + (heightRows != 0 ? heightRows + kGapBlock : 0) + fmSmall.height();

  const QRect& area = viewport.toRect().adjusted(kMargin, kMargin, -kMargin, -kMargin);

  // above the track point, below if it does not fit above and there is more space below
  QRect box(0, 0, width + 2 * kPadding, height + 2 * kPadding);
  box.moveBottomLeft(anchor + QPoint(-kPointerOffset, -kPointerOffset));
  if (box.top() < area.top() && area.bottom() - anchor.y() > anchor.y() - area.top()) {
    box.moveTop(anchor.y() + kPointerOffset);
  }
  box.moveLeft(qMax(area.left(), qMin(box.left(), area.right() - box.width())));
  const qint32 pointerPos =
      qBound(kPointerPos, anchor.x() - kPointerOffset + kPointerPos - box.left(), box.width() - kPointerPos);

  p.save();
  USE_ANTI_ALIASING(p, true);
  CDraw::bubble(p, box, anchor, kPointerWidth, pointerPos);
  p.translate(box.topLeft() + QPoint(kPadding, kPadding));

  const QPalette& palette = QGuiApplication::palette();
  const QColor& colorText = palette.color(QPalette::WindowText);
  QColor colorDim = colorText;
  colorDim.setAlphaF(0.65);

  qint32 y = 0;
  for (const bar_t& bar : std::as_const(bars)) {
    const QRect rect(0, y, width, fm.height());
    p.setFont(fontBold);
    p.setPen(colorText);
    p.drawText(rect, Qt::AlignVCenter | Qt::AlignLeft, bar.done);
    p.setFont(font);
    p.setPen(colorDim);
    p.drawText(rect, Qt::AlignCenter, QString("%1%").arg(bar.share * 100, 0, 'f', 0));
    p.drawText(rect, Qt::AlignVCenter | Qt::AlignRight, bar.remaining);
    drawProgressBar(p, QRectF(0, y + fm.height() + kGapBar, width, kBarHeight), bar.share);
    y += heightBar;
  }

  qint32 x = 0;
  for (const info_trkpt_t::value_t& value : std::as_const(info.mainValues)) {
    p.setFont(fontSmall);
    p.setPen(colorDim);
    p.drawText(x, y + fmBold.ascent(), value.name);
    p.setFont(fontBold);
    p.setPen(colorText);
    p.drawText(x + fmSmall.horizontalAdvance(value.name) + kGapName, y + fmBold.ascent(), value.text);
    x += width / kColumns;
  }
  y += heightMain;

  p.setFont(font);
  for (qsizetype i = 0; i < info.rows.size(); i++) {
    const info_trkpt_t::value_t& row = info.rows[i];
    p.setPen(colorDim);
    p.drawText(0, y + fm.ascent(), fm.elidedText(row.name, Qt::ElideRight, maxWidthName));
    p.setPen(colorText);
    p.drawText(QRect(xText, y, width - xText, heights[i]), kFlagsText, row.text);
    y += heights[i];
  }
  if (heightRows != 0) {
    y += kGapBlock;
  }

  const QRect rectFooter(0, y, width, fmSmall.height());
  p.setFont(fontSmall);
  p.setPen(colorDim);
  p.drawText(rectFooter, Qt::AlignVCenter | Qt::AlignLeft, info.time);
  p.drawText(rectFooter, Qt::AlignVCenter | (info.time.isEmpty() ? Qt::AlignLeft : Qt::AlignRight), info.index);
  p.restore();
}

void CGisItemTrk::drawLabel(QPainter& p, const QPolygonF&, QList<QRectF>& blockedAreas, const QFontMetricsF& fm,
                            CGisDraw* gis) {
  if (!keyUserFocus.item.isEmpty() && (key != keyUserFocus)) {
    return;
  }

  const CMainWindow& w = CMainWindow::self();
  if (w.isShowMinMaxTrackLabels()) {
    const QStringList& keys = extrema.keys();
    for (const QString& key : keys) {
      if (key == CKnownExtension::internalSpeedTime) {
        // already handled by CKnownExtension::internalSpeedDist
        continue;
      }

      const CKnownExtension& ext = CKnownExtension::get(key);
      const limits_t& limit = extrema[key];
      QPointF posMin = limit.posMin * DEG_TO_RAD;
      QPointF posMax = limit.posMax * DEG_TO_RAD;

      gis->convertRad2Px(posMin);
      gis->convertRad2Px(posMax);

      const QString& name = ext.getPlainName(key);
      const QString& valueMin = ext.toString(limit.min, key);
      const QString& valueMax = ext.toString(limit.max, key);

      if (!valueMin.isEmpty()) {
        drawLimitLabel(eLimitTypeMin, name, valueMin, posMin, p, fm, blockedAreas);
      }

      if (!valueMax.isEmpty()) {
        drawLimitLabel(eLimitTypeMax, name, valueMax, posMax, p, fm, blockedAreas);
      }
    }
  }
}

void CGisItemTrk::drawHighlight(QPainter& p) {
  QMutexLocker lock(&mutexItems);

  if (lineSimple.isEmpty() || hasUserFocus()) {
    return;
  }

  // draw the reduced track line
  QList<QPolygonF> lines;
  splitLineToViewport(lineSimple, p.viewport(), lines);

  p.setPen(QPen(QColor(255, 0, 0, 100), penWidthHi, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

  for (const QPolygonF& line : std::as_const(lines)) {
    p.drawPolyline(line);
  }
}

void CGisItemTrk::drawRange(QPainter& p, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);

  int idx1, idx2;
  getMouseRange(idx1, idx2, mode == eModeRange);

  if (NOIDX == idx1) {
    return;
  }

  const QPolygonF& line = (mode == eModeRange) ? lineFull : lineSimple;

  QPolygonF seg = line.mid(idx1, idx2 - idx1 + 1);

  if (seg.size() == 1) {
    const auto r1 = qRound(penWidthHi / 2.0);
    const auto r2 = qRound(penWidthFg / 2.0);

    p.setPen(Qt::NoPen);
    p.setBrush(Qt::darkGreen);
    p.drawEllipse(seg[0], r1, r1);
    p.setBrush(Qt::green);
    p.drawEllipse(seg[0], r2, r2);
  } else {
    p.setPen(QPen(Qt::darkGreen, penWidthHi, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(seg);

    p.setPen(QPen(Qt::green, penWidthFg, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(seg);
  }

  if (mouseMoveFocus == mouseRange1 || mouseMoveFocus == mouseRange2) {
    QPointF pt(mouseMoveFocus->lon, mouseMoveFocus->lat);
    pt *= DEG_TO_RAD;
    gis->convertRad2Px(pt);

    const auto r1 = qRound(penWidthHi / 2.0) + 1;
    const auto r2 = qRound(penWidthFg / 2.0) + 1;

    p.setPen(Qt::NoPen);
    p.setBrush(Qt::darkGreen);
    p.drawEllipse(pt, r1, r1);
    p.setBrush(Qt::green);
    p.drawEllipse(pt, r2, r2);
  }
}

bool CGisItemTrk::setMode(mode_e m, const QString& owner) {
  if (!mouseFocusOwner.isEmpty() && owner != mouseFocusOwner) {
    return false;
  }

  mode = m;
  // always reset the range statemachine
  resetMouseRange();
  mouseFocusOwner = (mode == eModeRange) ? owner : "";

  CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);

  if (!dlgDetails.isNull()) {
    dlgDetails->updateTools();
  }

  return true;
}

void CGisItemTrk::setName(const QString& str) {
  name = str;
  trk.name = str;
  changed(tr("Changed name"), "://icons/EditText.svgt");
}

void CGisItemTrk::setComment(const QString& str) {
  trk.cmt = str;
  changed(tr("Changed comment"), "://icons/EditText.svgt");
}

void CGisItemTrk::setDescription(const QString& str) {
  trk.desc = str;
  changed(tr("Changed description"), "://icons/EditText.svgt");
}

void CGisItemTrk::setLinks(const QList<link_t>& links) {
  trk.links = links;
  changed(tr("Changed links"), "://icons/Link.svgt");
}

void CGisItemTrk::setElevation(qint32 idx, qint32 ele) {
  CTrackData::trkpt_t* trkpt = trk.getTrkPtByTotalIndex(idx);
  if ((trkpt != nullptr) && (trkpt->ele != ele)) {
    trkpt->ele = ele;
    deriveSecondaryData();
    changed(tr("Changed elevation of point %1 to %2 %3")
                .arg(idx)
                .arg(ele * IUnit::self().elevationFactor)
                .arg(IUnit::self().elevationUnit),
            "://icons/SetEle.svgt");
  }
}

void CGisItemTrk::setColor(int idx) {
  if (idx < IGisItem::getColorMap().count()) {
    setColor(IGisItem::getColorMap()[idx].color);
    updateHistory(eVisualColorLegend | eVisualDetails);
  }
}

void CGisItemTrk::setActivity(trkact_t act) {
  for (CTrackData::trkpt_t& trkpt : trk) {
    trkpt.setAct(act);
  }

  deriveSecondaryData();

  const CActivityTrk::desc_t& desc = CActivityTrk::getDescriptor(act);
  changed(tr("Changed activity to '%1' for complete track.").arg(desc.name), desc.iconSvg);
}

void CGisItemTrk::setActivityRange(trkact_t act) {
  if (isOnDevice()) {
    return;
  }

  const CActivityTrk::desc_t& desc = CActivityTrk::getDescriptor(act);

  // read start/stop indices
  qint32 idx1, idx2;
  getMouseRange(idx1, idx2, true);

  if (NOIDX == idx1) {
    return;
  }

  // iterate over all segments and set activity flag for points between idx1 and idx2
  for (CTrackData::trkpt_t& trkpt : trk) {
    if ((idx1 <= trkpt.idxTotal) && (trkpt.idxTotal < idx2)) {
      trkpt.setAct(act);
    }
  }

  deriveSecondaryData();
  changed(tr("Changed activity to '%1' for range(%2..%3).").arg(desc.name).arg(idx1).arg(idx2), desc.iconSvg);
}

void CGisItemTrk::setColor(const QColor& c) {
  colorIdx = DEFAULT_COLOR;

  const QVector<IGisItem::color_t>& colorMap = IGisItem::getColorMap();
  const int N = colorMap.count();
  for (int n = 0; n < N; n++) {
    if (c == colorMap[n].color) {
      colorIdx = n;
      break;
    }
  }

  color = colorMap[colorIdx].color;

  setIcon(color2str(color));
}

void CGisItemTrk::setIcon(const QString& iconColor) {
  trk.color = iconColor;
  QPixmap icon = QPixmap("://icons/48x48/Track.png");

  QPixmap mask(icon.size());
  mask.fill(str2color(iconColor));
  mask.setMask(icon.createMaskFromColor(Qt::transparent));
  IGisItem::setIcon(mask);
}

bool CGisItemTrk::setMouseFocusByDistance(qreal dist, focusmode_e fmode, const QString& owner) {
  const CTrackData::trkpt_t* newPointOfFocus = nullptr;

  if (dist != NOFLOAT) {
    qreal delta = totalDistance;

    /// @todo: optimize search by single out segment and then do a binary search

    for (const CTrackData::trkpt_t& pt : trk) {
      if (pt.isHidden()) {
        continue;
      }

      qreal d = qAbs(pt.distance - dist);
      if (d <= delta) {
        newPointOfFocus = &pt;
        delta = d;
      } else {
        break;
      }
    }
  }

  return publishMouseFocus(newPointOfFocus, fmode, owner);
}

bool CGisItemTrk::setMouseFocusByTime(quint32 time, focusmode_e fmode, const QString& owner) {
  const CTrackData::trkpt_t* newPointOfFocus = nullptr;

  if (time != NOTIME) {
    qreal delta = std::numeric_limits<qreal>::max();

    for (const CTrackData::trkpt_t& pt : trk) {
      if (pt.isHidden() || !pt.time.isValid()) {
        continue;
      }

      qreal d = qAbs(qreal(pt.time.toSecsSinceEpoch()) - qreal(time));
      if (d <= delta) {
        newPointOfFocus = &pt;
        delta = d;
      }
    }
  }

  return publishMouseFocus(newPointOfFocus, fmode, owner);
}

QPointF CGisItemTrk::setMouseFocusByPoint(const QPoint& pt, focusmode_e fmode, const QString& owner) {
  QMutexLocker lock(&mutexItems);

  const CTrackData::trkpt_t* newPointOfFocus = nullptr;
  quint32 idx = 0;

  const QPolygonF& line = (mode == eModeRange) ? lineFull : lineSimple;

  if (pt != NOPOINT && GPS_Math_DistPointPolyline(line, pt) < MIN_DIST_FOCUS) {
    /*
        Iterate over the polyline used to draw the track as it contains screen
        coordinates. The polyline is a linear representation of the segments in the
        track. That is why the index into the polyline can't be used directly.
        In a second step we have to iterate over all segments and points of the CTrackData object
        until the index is reached. This is done by either getTrkPtByVisibleIndex(), or
        getTrkPtByTotalIndex(). Depending on the current mode.
     */

    idx = getIdxPointCloseBy(pt, line);
    newPointOfFocus = (mode == eModeRange) ? trk.getTrkPtByTotalIndex(idx) : trk.getTrkPtByVisibleIndex(idx);
  }

  if (!publishMouseFocus(newPointOfFocus, fmode, owner)) {
    newPointOfFocus = nullptr;
  }

  /*
     Test for line size before applying index. This fixes random assertions because
     of an invalid index. The reason for this is unknown.
   */
  return newPointOfFocus ? ((int)idx < line.size() ? line[idx] : NOPOINTF) : NOPOINTF;
}

bool CGisItemTrk::setMouseFocusByTotalIndex(qint32 idx, focusmode_e fmode, const QString& owner) {
  const CTrackData::trkpt_t* newPointOfFocus = trk.getTrkPtByTotalIndex(idx);
  if (nullptr != newPointOfFocus) {
    return publishMouseFocus(newPointOfFocus, fmode, owner);
  }

  return false;
}

bool CGisItemTrk::setMouseRangeByTotalIndex(qint32 idx1, qint32 idx2, const QString& owner) {
  if (mode != eModeRange || mouseFocusOwner != owner) {
    return false;
  }

  mouseRange1 = trk.getTrkPtByTotalIndex(idx1);
  mouseRange2 = trk.getTrkPtByTotalIndex(idx2);
  setMouseFocusVisuals(mouseRange2);
  setMouseRangeFocusVisuals(mouseRange1, mouseRange2);
  return true;
}

bool CGisItemTrk::incMouseRangeBegin(qint32 i, const QString& owner) {
  if (mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }
  const CTrackData::trkpt_t*& pt = mouseRange1->idxTotal < mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  return moveMouseFocus(pt, qMin(cntTotalPoints - 1, pt->idxTotal + i), owner);
}

bool CGisItemTrk::decMouseRangeBegin(qint32 i, const QString& owner) {
  if (mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }
  const CTrackData::trkpt_t*& pt = mouseRange1->idxTotal < mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  return moveMouseFocus(pt, qMax(0, pt->idxTotal - i), owner);
}

bool CGisItemTrk::incMouseRangeEnd(qint32 i, const QString& owner) {
  if (mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }

  const CTrackData::trkpt_t*& pt = mouseRange1->idxTotal > mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  return moveMouseFocus(pt, qMin(cntTotalPoints - 1, pt->idxTotal + i), owner);
}

bool CGisItemTrk::decMouseRangeEnd(qint32 i, const QString& owner) {
  if (mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }
  const CTrackData::trkpt_t*& pt = mouseRange1->idxTotal > mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  return moveMouseFocus(pt, qMax(0, pt->idxTotal - i), owner);
}

bool CGisItemTrk::moveMouseFocus(const CTrackData::trkpt_t*& pt, qint32 idxNext, const QString& owner) {
  if (mode != eModeRange || mouseFocusOwner != owner) {
    return false;
  }

  rangeState = eRangeStateClicked2nd;

  pt = trk.getTrkPtByTotalIndex(idxNext);
  mouseMoveFocus = pt;

  setMouseFocusVisuals(pt);
  setMouseRangeFocusVisuals(mouseRange1, mouseRange2);
  return true;
}

bool CGisItemTrk::newMouseRangeBegin(const QString& owner) {
  if (mode != eModeRange || mouseFocusOwner != owner || mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }

  const CTrackData::trkpt_t* pt = mouseRange1->idxTotal < mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  mouseRange1 = pt;
  mouseRange2 = pt;
  rangeState = eRangeStateClicked2nd;
  setMouseFocusVisuals(pt);
  setMouseRangeFocusVisuals(mouseRange1, mouseRange2);
  return true;
}

bool CGisItemTrk::newMouseRangeEnd(const QString& owner) {
  if (mode != eModeRange || mouseFocusOwner != owner || mouseRange1 == nullptr || mouseRange2 == nullptr) {
    return false;
  }

  const CTrackData::trkpt_t* pt = mouseRange1->idxTotal > mouseRange2->idxTotal ? mouseRange1 : mouseRange2;
  mouseRange1 = pt;
  mouseRange2 = pt;
  rangeState = eRangeStateClicked2nd;
  setMouseFocusVisuals(pt);
  setMouseRangeFocusVisuals(mouseRange1, mouseRange2);
  return true;
}

void CGisItemTrk::resetMouseRange() {
  mouseClickFocus = nullptr;
  mouseMoveFocus = nullptr;
  mouseRange1 = nullptr;
  mouseRange2 = nullptr;
  rangeState = eRangeStateIdle;
  setMouseFocusVisuals(nullptr);
  setMouseRangeFocusVisuals(nullptr, nullptr);
}

bool CGisItemTrk::publishMouseFocus(const CTrackData::trkpt_t* pt, focusmode_e fmode, const QString& owner) {
  if (mode == eModeRange) {
    if (mouseFocusOwner != owner) {
      return false;
    }

    publishMouseFocusRangeMode(pt, fmode);
  } else {
    publishMouseFocusNormalMode(pt, fmode);
  }

  return true;
}

void CGisItemTrk::publishMouseFocusRangeMode(const CTrackData::trkpt_t* pt, focusmode_e fmode) {
  switch (rangeState) {
    case eRangeStateIdle: {
      if (pt == nullptr) {
        break;
      }

      mouseMoveFocus = pt;
      mouseRange1 = pt;
      mouseRange2 = pt;

      if (fmode == eFocusMouseClick) {
        rangeState = eRangeStateClicked1st;
      }
      break;
    }

    case eRangeStateClicked1st: {
      if (pt == nullptr) {
        break;
      }

      mouseMoveFocus = pt;
      mouseRange2 = pt;
      if (fmode == eFocusMouseClick) {
        rangeState = eRangeStateClicked2nd;
      }
      break;
    }

    case eRangeStateClicked2nd: {
      mouseMoveFocus = pt;

      if (fmode == eFocusMouseClick) {
        if (mouseMoveFocus == mouseRange1) {
          rangeState = eRangeStateMove1st;
        } else if (mouseMoveFocus == mouseRange2) {
          rangeState = eRangeStateMove2nd;
        } else {
          resetMouseRange();
        }
      }
      break;
    }

    case eRangeStateMove1st: {
      if (pt == nullptr) {
        break;
      }

      mouseMoveFocus = pt;
      mouseRange1 = pt;
      if (fmode == eFocusMouseClick) {
        rangeState = eRangeStateClicked2nd;
      }

      break;
    }

    case eRangeStateMove2nd: {
      if (pt == nullptr) {
        break;
      }

      mouseMoveFocus = pt;
      mouseRange2 = pt;
      if (fmode == eFocusMouseClick) {
        rangeState = eRangeStateClicked2nd;
      }

      break;
    }
  }

  setMouseFocusVisuals(pt);
  setMouseRangeFocusVisuals(mouseRange1, mouseRange2);
}
void CGisItemTrk::publishMouseFocusNormalMode(const CTrackData::trkpt_t* pt, focusmode_e fmode) {
  switch (fmode) {
    case eFocusMouseMove:
      if (pt != mouseMoveFocus) {
        mouseMoveFocus = pt;
        setMouseFocusVisuals(pt);
        setMouseRangeFocusVisuals(0, 0);
      }
      break;

    case eFocusMouseClick:
      if (pt != mouseClickFocus) {
        mouseClickFocus = pt;
        setMouseClickFocusVisuals(pt);
      }
  }
}

void CGisItemTrk::changed(const QString& what, const QString& icon) {
  IGisItem::changed(what, icon);
  updateVisuals(eVisualAll, "changed()");
}

void CGisItemTrk::setScenarioId(const QString& id) {
  if (id == scenarioId) {
    return;
  }
  scenarioId = id;
  if (!isOnDevice()) {
    // the project sorts its items again while the map can be drawing them
    QMutexLocker lock(&mutexItems);
    // a scenario change is no history change: save it without a new history entry
    IGisItem::updateHistory();
  }
}

void CGisItemTrk::selectScenario(const QString& id) {
  if (CTrkScenarioStore::self().get(scenarioId).id == id) {
    return;
  }
  if (!dlgDetails.isNull()) {
    // a marked range would be lost with the graph it was started in
    if (getMode() == eModeNormal && dlgDetails->askUnsavedScenario()) {
      dlgDetails->selectScenario(id);
    }
    return;
  }
  setScenarioId(id);
  // the profile on the map has the limits of the scenario
  updateGraphs();
}

const CTrkScenario& CGisItemTrk::getScenario() const {
  return dlgDetails.isNull() ? CTrkScenarioStore::self().get(scenarioId).scenario : dlgDetails->getScenario();
}

void CGisItemTrk::setScenarioLimit(const QString& source, const CTrkScenario::limit_t& limit) {
  if (!dlgDetails.isNull()) {
    dlgDetails->setScenarioLimit(source, limit);
  }
}

void CGisItemTrk::updateGraphs() {
  for (INotifyTrk* visual : std::as_const(registeredVisuals)) {
    if (visual->mask & eVisualPlot) {
      visual->updateData();
    }
  }
}

void CGisItemTrk::selectHistory(int idx) {
  // preserve the current scenario id over a history change
  const QString id = scenarioId;
  IGisItem::selectHistory(idx);
  setScenarioId(id);
}

void CGisItemTrk::updateHistory(quint32 visuals) {
  IGisItem::updateHistory();
  updateVisuals(visuals, "updateHistory()");
}

void CGisItemTrk::updateVisuals(quint32 visuals, const QString& who) {
  // qDebug() << "CGisItemTrk::updateVisuals()" << getName() << who << Qt::hex << visuals;

  if (!dlgDetails.isNull() && (visuals & eVisualDetails)) {
    dlgDetails->updateData();
  }

  for (INotifyTrk* visual : std::as_const(registeredVisuals)) {
    if (visuals & visual->mask) {
      visual->updateData();
    }
  }

  const CMainWindow& main = CMainWindow::self();
  const QList<CCanvas*>& allCanvas = main.getCanvas();
  for (CCanvas* canvas : allCanvas) {
    canvas->slotUpdateTrackInfo(false);
  }
}

void CGisItemTrk::setMouseFocusVisuals(const CTrackData::trkpt_t* pt) {
  if (!dlgDetails.isNull()) {
    dlgDetails->setMouseFocus(pt);
  }

  for (INotifyTrk* visual : std::as_const(registeredVisuals)) {
    visual->setMouseFocus(pt);
  }
}

void CGisItemTrk::setMouseRangeFocusVisuals(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) {
  if (!dlgDetails.isNull()) {
    dlgDetails->setMouseRangeFocus(pt1, pt2);
  }

  for (INotifyTrk* visual : std::as_const(registeredVisuals)) {
    visual->setMouseRangeFocus(pt1, pt2);
  }
}

void CGisItemTrk::setMouseClickFocusVisuals(const CTrackData::trkpt_t* pt) {
  if (!dlgDetails.isNull()) {
    dlgDetails->setMouseClickFocus(pt);
  }

  for (INotifyTrk* visual : std::as_const(registeredVisuals)) {
    visual->setMouseClickFocus(pt);
  }
}

void CGisItemTrk::setupInterpolation(bool on, qint32 q) {
  interp.valid = false;
  interp.Q = (quality_e)q;
  interp.spline.reset();

  if (!on) {
    updateVisuals(eVisualPlot, "setupInterpolation()");
    return;
  }

  const qint32 numVisible = getNumberOfVisiblePoints();
  QVector<qreal> x;
  QVector<qreal> y;
  x.reserve(numVisible);
  y.reserve(numVisible);

  for (const CTrackData::trkpt_t& trkpt : trk) {
    if (trkpt.isHidden()) {
      continue;
    }

    if (trkpt.ele == NOINT) {
      continue;
    }

    x << trkpt.distance;
    y << trkpt.ele;
  }

  interp.m = qMax(qint32(interp.Q * x.size() / 10), CSmoothingSpline::minNodes);
  interp.valid = interp.spline.fit(x, y, interp.m, kElevationSmoothing);

  updateVisuals(eVisualPlot, "setupInterpolation()");
}

qreal CGisItemTrk::getElevationInterpolated(qreal d) {
  if (!interp.valid) {
    return NOFLOAT;
  }

  return interp.spline.eval(d);
}

void CGisItemTrk::getMouseRange(int& idx1, int& idx2, bool total) const {
  if (nullptr == mouseRange1 || nullptr == mouseRange2) {
    idx1 = NOIDX;
    idx2 = NOIDX;
  } else {
    idx1 = total ? mouseRange1->idxTotal : mouseRange1->idxVisible;
    idx2 = total ? mouseRange2->idxTotal : mouseRange2->idxVisible;

    if (idx1 > idx2) {
      qSwap(idx1, idx2);
    }
  }
}

void CGisItemTrk::getMouseRange(const CTrackData::trkpt_t*& mr1, const CTrackData::trkpt_t*& mr2) const {
  mr1 = mouseRange1;
  mr2 = mouseRange2;
}

const searchValue_t CGisItemTrk::getValueByKeyword(searchProperty_e keyword) {
  if (keywordLambdaMap.contains(keyword)) {
    return keywordLambdaMap.value(keyword)(this);
  }
  return searchValue_t();
}

bool CGisItemTrk::findPolylineCloseBy(const QPointF& pt1, const QPointF& pt2, qint32& threshold, QPolygonF& polyline) {
  qreal dist1 = GPS_Math_DistPointPolyline(lineSimple, pt1, threshold);
  qreal dist2 = GPS_Math_DistPointPolyline(lineSimple, pt2, threshold);

  if (dist1 < threshold && dist2 < threshold) {
    trk.getPolyline(polyline);
    threshold = qMin(dist1, dist2);
  }

  return !polyline.isEmpty();
}

void CGisItemTrk::checkForInvalidPoints() {
  IGisProject* project = getParentProject();
  if (project && project->getInvalidDataOk()) {
    return;
  }

  if ((cntInvalidPoints != 0) && (cntInvalidPoints < cntVisiblePoints) && !isOnDevice()) {
    CInvalidTrk dlg(*this, CMainWindow::self().getBestWidgetForParent());
    dlg.exec();
  }
}

QMap<searchProperty_e, CGisItemTrk::fSearch> CGisItemTrk::keywordLambdaMap = CGisItemTrk::initKeywordLambdaMap();
QMap<searchProperty_e, CGisItemTrk::fSearch> CGisItemTrk::initKeywordLambdaMap() {
  QMap<searchProperty_e, CGisItemTrk::fSearch> map;

  // General keywords
  map.insert(eSearchPropertyGeneralName, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->trk.name;
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralFullText, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getInfo(eFeatureShowFullText | eFeatureShowName);
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralElevation, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getMin(CKnownExtension::internalEle);
    searchValue.str1 = CKnownExtension::get(CKnownExtension::internalEle).unit;
    searchValue.value2 = item->getMax(CKnownExtension::internalEle);
    searchValue.str2 = CKnownExtension::get(CKnownExtension::internalEle).unit;
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralDate, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    if (item->timeStart.isValid()) {
      searchValue.value1 = item->timeStart.toSecsSinceEpoch();
      searchValue.str1 = "SsE";
    }
    if (item->timeEnd.isValid()) {
      searchValue.value2 = item->timeEnd.toSecsSinceEpoch();
      searchValue.str2 = "SsE";
    }
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralComment, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getComment();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralDescription, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getDescription();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralRating, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getRating();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralKeywords, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = QStringList(item->getTags().values()).join(", ");
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralType, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.str1 = tr("track");
    return searchValue;
  });
  // Route / track keywords
  map.insert(eSearchPropertyRteTrkDistance, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    IUnit::self().meter2distance(item->totalDistance, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkAscent, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->totalAscent, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkDescent, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->totalDescent, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMinElevation, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getMin(CKnownExtension::internalEle);
    searchValue.str1 = CKnownExtension::get(CKnownExtension::internalEle).unit;
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMaxElevation, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getMax(CKnownExtension::internalEle);
    searchValue.str1 = CKnownExtension::get(CKnownExtension::internalEle).unit;
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMaxSpeed, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getMax(CKnownExtension::internalSpeedDist);
    searchValue.str1 = CKnownExtension::get(CKnownExtension::internalSpeedDist).unit;
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMinSpeed, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getMin(CKnownExtension::internalSpeedDist);
    searchValue.str1 = CKnownExtension::get(CKnownExtension::internalSpeedDist).unit;
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkAvgSpeed, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    IUnit::self().meter2speed(item->totalDistance / item->totalElapsedSecondsMoving, searchValue.value1,
                              searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkActivity, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    QStringList strL;
    item->activities.getActivityNames(strL);
    searchValue.str1 = strL.join(", ");
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkTotalTime, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->totalElapsedSeconds;
    searchValue.str1 = "S";
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkTimeMoving, [](CGisItemTrk* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->totalElapsedSecondsMoving;
    searchValue.str1 = "S";
    return searchValue;
  });

  return map;
}

void CGisItemTrk::toRoute() {
  qint32 idx1, idx2;
  QString routeName;
  bool saveSubPts;
  IGisProject* project = getParentProject();

  if (nullptr == project) {
    qCritical("CGisItemTrk::toRoute no project");
    return;
  }

  // A device project cannot store a new item: nothing writes it back to the device.
  if (project->isOnDevice()) {
    project = CGisWorkspace::self().selectProject(true);
    if (nullptr == project) {
      return;
    }
  }

  getMouseRange(idx1, idx2, true);

  if (NOIDX == idx1) {
    routeName = getName();
  } else {
    routeName = getName() % QString(" (%1-%2)").arg(idx1).arg(idx2);
  }

  CTrkToRteDialog dlg(project, routeName, saveSubPts);
  if (dlg.exec() == QDialog::Rejected) {
    return;
  }

  SGisLine points;
  getPolylineRangeFromData(points, idx1, idx2, saveSubPts);

  new CGisItemRte(points, routeName, project, NOIDX);
}

void CGisItemTrk::toArea() {
  qint32 idx1, idx2;
  QString areaName;
  IGisProject* project = getParentProject();

  if (nullptr == project) {
    qCritical("CGisItemTrk::toArea no project");
    return;
  }

  // A device project cannot store a new item: nothing writes it back to the device.
  if (project->isOnDevice()) {
    project = CGisWorkspace::self().selectProject(true);
    if (nullptr == project) {
      return;
    }
  }

  getMouseRange(idx1, idx2, true);

  if (NOIDX == idx1) {
    areaName = getName();
  } else {
    areaName = getName() % QString(" (%1-%2)").arg(idx1).arg(idx2);
  }

  CTrkToAreaDialog dlg(project, areaName);
  if (dlg.exec() == QDialog::Rejected) {
    return;
  }

  SGisLine points;
  getPolylineRangeFromData(points, idx1, idx2, true);

  new CGisItemOvlArea(points, areaName, project, NOIDX);
}

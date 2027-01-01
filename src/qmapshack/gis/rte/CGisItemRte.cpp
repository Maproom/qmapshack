/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2017 Norbert Truchsess <norbert.truchsess@t-online.de>
    Copyright (C) 2019 Henri Hornburg <hrnbg@t-online.de>
    Copyright (C) 2025 Jürgen Beck <>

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

#include "gis/rte/CGisItemRte.h"

#include <QtWidgets>
#include <QtXml>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/CGisDraw.h"
#include "gis/CGisListWks.h"
#include "gis/GeoMath.h"
#include "gis/prj/IGisProject.h"
#include "gis/proj_x.h"
#include "gis/rte/CDetailsRte.h"
#include "gis/rte/CScrOptRte.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CClock.h"
#include "helpers/CDraw.h"
#include "helpers/CWptIconManager.h"
#include "units/IUnit.h"

const QPen CGisItemRte::penBackground(Qt::white, 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
IGisItem::key_t CGisItemRte::keyUserFocus;

#define MIN_DIST_FOCUS 200

void CGisItemRte::rtept_t::updateIcon() {
  if (sym.isEmpty()) {
    icon = QPixmap();
    focus = NOPOINTF;
  } else {
    icon = CWptIconManager::self().getWptIconByName(sym, focus);
  }
}
/// used to create a copy of route with new parent
CGisItemRte::CGisItemRte(const CGisItemRte& parentRte, IGisProject* project, int idx, bool clone)
    : IGisItem(project, eTypeRte, idx) {
  history = parentRte.history;
  loadHistory(history.histIdxCurrent);

  if (clone) {
    rte.name += tr("_Clone");
    genCloneKey();
    history.events.clear();
  }

  if (parentRte.isOnDevice()) {
    flags |= eFlagWriteAllowed;
  } else if (!parentRte.isReadOnly()) {
    flags |= eFlagWriteAllowed;
  } else {
    flags &= ~eFlagWriteAllowed;
  }

  setNogoFlag(parentRte.isNogo());

  setupHistory();
  deriveSecondaryData();
  updateDecoration(eMarkChanged, eMarkNone);
  if (parentRte.isOnDevice()) {
    // the copied history still has the read only state of the device's item
    IGisItem::updateHistory();
  }
}

/// used to create route from GPX file
CGisItemRte::CGisItemRte(const QDomNode& xml, IGisProject* parent) : IGisItem(parent, eTypeRte, parent->childCount()) {
  // --- start read and process data ----
  readRte(xml, rte);
  // --- stop read and process data ----

  setupHistory();
  deriveSecondaryData();
  updateDecoration(eMarkNone, eMarkNone);
}

CGisItemRte::CGisItemRte(const history_t& hist, const QString& dbHash, IGisProject* project)
    : IGisItem(project, eTypeRte, project->childCount()) {
  history = hist;
  loadHistory(hist.histIdxCurrent);
  deriveSecondaryData();
  if (!dbHash.isEmpty()) {
    lastDatabaseHash = dbHash;
  }
}

CGisItemRte::CGisItemRte(quint64 id, QSqlDatabase& db, IGisProject* project) : IGisItem(project, eTypeRte, NOIDX) {
  loadFromDb(id, db);
}

CGisItemRte::CGisItemRte(const SGisLine& l, const QString& name, IGisProject* project, int idx)
    : IGisItem(project, eTypeRte, idx) {
  rte.name = name;
  readRouteDataFromGisLine(l);

  flags |= eFlagCreatedInQms | eFlagWriteAllowed;

  setupHistory();
  updateDecoration(eMarkChanged, eMarkNone);
}

CGisItemRte::~CGisItemRte() {
  // reset user focus if focused on this track
  if (key == keyUserFocus) {
    keyUserFocus.clear();
  }
}

IGisItem* CGisItemRte::createClone() {
  int idx = -1;
  IGisProject* project = getParentProject();
  if (project) {
    idx = project->indexOfChild(this);
  }
  return new CGisItemRte(*this, project, idx, true);
}

bool CGisItemRte::isCalculated() {
  bool yes = true;
  for (const rtept_t& pt : std::as_const(rte.pts)) {
    if ((pt.fakeSubpt.lat == NOFLOAT) || (pt.fakeSubpt.lon == NOFLOAT)) {
      yes = false;
      break;
    }
  }

  return yes;
}

const searchValue_t CGisItemRte::getValueByKeyword(searchProperty_e keyword) {
  if (keywordLambdaMap.contains(keyword)) {
    return keywordLambdaMap.value(keyword)(this);
  }
  return searchValue_t();
}

void CGisItemRte::setElevation(qreal ele, subpt_t& subpt, qreal& lastEle) {
  if (ele == NOFLOAT) {
    subpt.ele = NOINT;
    return;
  }

  subpt.ele = qRound(ele);

  rte.minElevation = qMin(rte.minElevation, subpt.ele);
  rte.maxElevation = qMax(rte.maxElevation, subpt.ele);

  if (lastEle != NOFLOAT) {
    qreal delta = subpt.ele - lastEle;

    if (qAbs(delta) > ASCENT_THRESHOLD) {
      if (delta > 0) {
        rte.ascent += delta;
      } else {
        rte.descent -= delta;
      }
      lastEle = subpt.ele;
    }
  } else {
    lastEle = subpt.ele;
  }
}

void CGisItemRte::deriveSecondaryData() {
  QPolygonF pos;
  QPolygonF ele;
  qreal north = -90;
  qreal east = -180;
  qreal south = 90;
  qreal west = 180;
  QVector<qreal> lons;

  for (rtept_t& rtept : rte.pts) {
    lons << rtept.lon;
    south = qMin(south, rtept.lat);
    north = qMax(north, rtept.lat);

    pos << (QPointF(rtept.lon, rtept.lat) * DEG_TO_RAD);
    rtept.ele = NOINT;
    rtept.fakeSubpt.ele = NOINT;

    for (subpt_t& subpt : rtept.subpts) {
      lons << subpt.lon;
      south = qMin(south, subpt.lat);
      north = qMax(north, subpt.lat);

      pos << (QPointF(subpt.lon, subpt.lat) * DEG_TO_RAD);
      subpt.ele = NOINT;
    }
    rtept.updateIcon();
  }

  ele.resize(pos.size());
  ele.fill(NOPOINTF);
  CMainWindow::self().getElevationAt(pos, ele);

  if (!ele.isEmpty()) {
    qreal lastEle = NOFLOAT;
    int i = 0;
    rte.descent = 0;
    rte.ascent = 0;
    rte.minElevation = NOINT;
    rte.maxElevation = -NOINT;

    for (rtept_t& rtept : rte.pts) {
      setElevation(ele[i++].y(), rtept.fakeSubpt, lastEle);
      rtept.ele = rtept.fakeSubpt.ele;

      for (subpt_t& subpt : rtept.subpts) {
        setElevation(ele[i++].y(), subpt, lastEle);
      }
    }
  }

  lonRange(lons, west, east);
  boundingRect = QRectF(QPointF(west * DEG_TO_RAD, north * DEG_TO_RAD), QPointF(east * DEG_TO_RAD, south * DEG_TO_RAD));
}

void CGisItemRte::edit() {
  CDetailsRte dlg(*this, CMainWindow::getBestWidgetForParent());
  dlg.exec();
}

void CGisItemRte::reverse() {
  QString name = getName() + "_rev";
  IGisProject* project = nullptr;
  if (!getNameAndProject(name, project, tr("route"))) {
    return;
  }

  // start with a 1:1 copy of the first route
  CGisItemRte* rte1 = new CGisItemRte(*this, project, NOIDX, false);
  rte1->rte.name = name;
  rte1->rte.pts.clear();
  rte1->key.clear();
  rte1->history.events.clear();
  rte1->flags |= eFlagWriteAllowed;

  for (rtept_t& rtept : rte.pts) {
    rtept_t rtept1 = rtept;
    rtept1.subpts.clear();
    rtept1.fakeSubpt = subpt_t();
    rte1->rte.pts.push_front(rtept1);
  }

  rte1->mouseMoveFocus = nullptr;

  rte1->setupHistory();

  if (rte.lastRoutedTime.isValid() && project->isVisible()) {
    rte1->calc();
  } else {
    rte1->rte.totalDistance = NOFLOAT;
    rte1->rte.totalTime = 0;
    rte1->rte.lastRoutedTime = QDateTime();
    rte1->rte.lastRoutedWith = "";
    rte1->deriveSecondaryData();
  }
  rte1->updateDecoration(eMarkChanged, eMarkNone);
}

void CGisItemRte::toTrack() {
  QString name{getName()};
  IGisProject* project;

  if (!getNameAndProject(name, project, tr("track"))) {
    return;
  }

  SGisLine line;
  getPolylineFromData(line);

  CCanvas* canvas = CMainWindow::self().getVisibleCanvas();
  if (canvas) {
    canvas->getElevationAt(line);
  }

  new CGisItemTrk(line, name, project, -1);
}

void CGisItemRte::setSymbol() { IGisItem::setIcon(QPixmap("://icons/48x48/Route.png")); }

void CGisItemRte::setName(const QString& str) {
  name = str;
  rte.name = str;
  changed(tr("Changed name."), "://icons/EditText.svgt");
}

void CGisItemRte::setComment(const QString& str) {
  rte.cmt = str;
  changed(tr("Changed comment"), "://icons/EditText.svgt");
}

void CGisItemRte::setDescription(const QString& str) {
  rte.desc = str;
  changed(tr("Changed description"), "://icons/EditText.svgt");
}

void CGisItemRte::setLinks(const QList<link_t>& links) {
  rte.links = links;
  changed(tr("Changed links"), "://icons/Link.svgt");
}

QString CGisItemRte::getInfo(quint32 feature) const {
  QString val1, unit1;
  QString str = "<div>";

  if (feature & eFeatureShowName) {
    str += "<b>" + getName() + "</b><br />";
  }

  if (rte.totalDistance != NOFLOAT) {
    IUnit::self().meter2distance(rte.totalDistance, val1, unit1);
    str += tr("Length: %1%2").arg(val1, unit1);
  } else {
    str += tr("Length: -");
  }

  str += "<br/>\n";
  if (rte.totalTime != 0) {
    IUnit::self().seconds2time(rte.totalTime, val1, unit1);
    str += tr("Time: %1%2").arg(val1, unit1);
  } else {
    str += tr("Time: -");
  }

  if ((rte.ascent != NOFLOAT) && (rte.descent != NOFLOAT)) {
    str += "<br/>\n";
    QString val1, val2, unit1, unit2;
    IUnit::self().meter2elevation(rte.ascent, val1, unit1);
    IUnit::self().meter2elevation(rte.descent, val2, unit2);

    str += tr("%1%2 %3, %4%5 %6").arg(QChar(0x2197)).arg(val1, unit1).arg(QChar(0x2198)).arg(val2, unit2);
  }

  if (!rte.lastRoutedWith.isEmpty()) {
    str += "<br/>\n";
    str += tr("Last time routed:<br/>%1")
               .arg(IUnit::datetime2string(rte.lastRoutedTime, IUnit::eTimeFormatLong, boundingRect.center()));
    str += "<br/>\n";
    str += tr("with %1").arg(rte.lastRoutedWith);
  }

  QString desc = removeHtml(rte.desc).simplified();
  if (desc.length()) {
    if (!str.isEmpty()) {
      str += "<br/>\n";
    }

    if ((feature & eFeatureShowFullText) || (desc.length() < 300)) {
      str += desc;
    } else {
      str += desc.left(297) + "...";
    }
  }

  QString cmt = removeHtml(rte.cmt).simplified();
  if ((cmt != desc) && cmt.length()) {
    if (!str.isEmpty()) {
      str += "<br/>\n";
    }

    if ((feature & eFeatureShowFullText) || cmt.length() < 300) {
      str += cmt;
    } else {
      str += cmt.left(297) + "...";
    }
  }

  if ((feature & eFeatureShowLinks) && !rte.links.isEmpty()) {
    for (const link_t& link : rte.links) {
      if (link.type.isEmpty() || (link.type == "text/html")) {
        str += "<br/>\n";
        str += QString("<a href='%1'>%2</a>").arg(link.uri.toString(), link.text);
      }
    }
  }

  str += getRatingKeywordInfo();

  return str + "</div>";
}

QString CGisItemRte::getInfoCard() const {
  QString val, unit;
  QStringList figures;
  if (rte.totalDistance != NOFLOAT) {
    IUnit::self().meter2distance(rte.totalDistance, val, unit);
    figures << getCardFigure(val + unit);
  }
  // without elevation data ascent and descent are 0
  if (rte.maxElevation != -NOINT) {
    IUnit::self().meter2elevation(rte.ascent, val, unit);
    figures << getCardFigure(QChar(0x2197) + val + unit);
    IUnit::self().meter2elevation(rte.descent, val, unit);
    figures << getCardFigure(QChar(0x2198) + val + unit);
  }
  if (rte.totalTime != 0) {
    figures << getCardFigure(getCardTime(rte.totalTime, rte.totalTime < 3600));
  }

  QStringList foot;
  if (!rte.lastRoutedWith.isEmpty()) {
    // the routers add the calculation time as second line
    const QString& router = removeHtml(rte.lastRoutedWith).section('\n', 0, 0);
    foot << tr("Routed %1 with %2")
                .arg(IUnit::datetime2string(rte.lastRoutedTime, IUnit::eTimeFormatShortPlusSecs, boundingRect.center()),
                     cutLongWords(router).toHtmlEscaped());
  }
  return getCardHead(QIcon("://icons/Route.svgt")) + getCardFigures(figures) + getCardText() + getCardFoot(foot);
}

IScrOpt* CGisItemRte::getScreenOptions(const QPoint& origin, IMouse* mouse) {
  if (scrOpt.isNull()) {
    scrOpt = new CScrOptRte(this, origin, mouse);
  }
  return scrOpt;
}

QPointF CGisItemRte::getPointCloseBy(const QPoint& screenPos) {
  QMutexLocker lock(&mutexItems);

  qint32 d = NOINT;
  QPointF pt = NOPOINTF;
  for (const QPointF& point : std::as_const(line)) {
    int tmp = (screenPos - point).manhattanLength();
    if (tmp < d) {
      pt = point;
      d = tmp;
    }
  }

  return pt;
}

bool CGisItemRte::isCloseTo(const QPointF& pos) {
  QMutexLocker lock(&mutexItems);

  qreal dist = GPS_Math_DistPointPolyline(line, pos);
  return dist < 20;
}

bool CGisItemRte::isWithin(const QRectF& area, selflags_t flags) {
  QPolygonF l;
  getPolylineDegFromData(l);
  return (flags & eSelectionRte) ? IGisItem::isWithin(area, flags, l) : false;
}

void CGisItemRte::gainUserFocus(bool yes) {
  keyUserFocus = yes ? key : key_t();
  IWksItem::updateItem();
}

void CGisItemRte::looseUserFocus() {
  if (keyUserFocus == key) {
    keyUserFocus.clear();
  }
  IWksItem::updateItem();
}

void CGisItemRte::drawItem(QPainter& p, const QPolygonF& viewport, QList<QRectF>& blockedAreas, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);

  line.clear();
  if (!isVisible(boundingRect, viewport, gis)) {
    return;
  }

  QPointF p1 = viewport[0];
  QPointF p2 = viewport[2];
  gis->convertRad2Px(p1);
  gis->convertRad2Px(p2);
  QRectF extViewport(p1, p2);

  QVector<qint32> points;
  QVector<QPixmap> icons;
  QVector<QPointF> focus;

  QVector<qsizetype> idxRtept;
  for (const rtept_t& rtept : std::as_const(rte.pts)) {
    idxRtept << line.size();
    line << QPointF(rtept.lon * DEG_TO_RAD, rtept.lat * DEG_TO_RAD);
    points << 1;
    icons << rtept.icon;
    focus << rtept.focus;

    for (const subpt_t& subpt : rtept.subpts) {
      line << QPointF(subpt.lon * DEG_TO_RAD, subpt.lat * DEG_TO_RAD);
      if (subpt.type != subpt_t::eTypeNone) {
        points << 2;
      } else {
        points << 0;
      }
    }
  }
  // one line: a segment across 180° takes the short way
  gis->convertRad2Px(line);
  for (qsizetype i = 0; i < idxRtept.size(); ++i) {
    blockedAreas << QRectF(line[idxRtept[i]] - focus[i], icons[i].size());
  }

  p.setPen(penBackground);
  p.drawPolyline(line);

  p.setPen(Qt::NoPen);
  p.setBrush(Qt::white);
  for (int i = 0; i < line.size(); i++) {
    switch (points[i]) {
      case 1:
        p.drawEllipse(line[i], 7, 7);
        break;

      case 2:
        p.drawEllipse(line[i], 5, 5);
        break;
    }
  }

  p.setPen(hasUserFocus() ? penForegroundFocus : penForeground);
  p.setBrush(hasUserFocus() ? penForegroundFocus.color() : penForeground.color());
  if (!isNogo()) {
    CDraw::arrows(line, extViewport, p, 10, 120, 1.0);
  }
  p.drawPolyline(line);

  if (isNogo()) {
    CDraw::nogos(line, extViewport, p, 80);
  }

  p.setPen(Qt::NoPen);
  for (int i = 0, n = 0; i < line.size(); i++) {
    switch (points[i]) {
      case 1:
        p.setBrush(Qt::red);
        p.drawEllipse(line[i], 5, 5);
        if (focus[n] != NOPOINTF) {
          p.drawPixmap(line[i] - focus[n], icons[n]);
        }
        n++;
        break;

      case 2:
        p.setBrush(Qt::cyan);
        p.drawEllipse(line[i], 3, 3);
        break;
    }
  }
}

void CGisItemRte::drawItem(QPainter& p, const QRectF& /*viewport*/, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);
  if (rte.pts.isEmpty()) {
    return;
  }

  QDateTime startTime = rte.pts.first().fakeSubpt.time;
  if (!startTime.isValid() && !rte.pts.isEmpty() && !rte.pts.first().subpts.isEmpty()) {
    startTime = rte.pts.first().subpts.first().time;
  }

  if (hasUserFocus() && mouseMoveFocus && mouseMoveFocus->lon != NOFLOAT && mouseMoveFocus->lat != NOFLOAT) {
    QPointF anchor(mouseMoveFocus->lon, mouseMoveFocus->lat);
    anchor *= DEG_TO_RAD;
    gis->convertRad2Px(anchor);
    p.drawEllipse(anchor, 5, 5);

    QString str, val, unit;
    IUnit::self().seconds2time((mouseMoveFocus->time.toSecsSinceEpoch() - startTime.toSecsSinceEpoch()), val, unit);
    str += tr("Time: %1%2").arg(val, unit) + " ";
    IUnit::self().meter2distance(mouseMoveFocus->distance, val, unit);
    str += tr("Distance: %1%2").arg(val, unit);
    str += "\n" + mouseMoveFocus->instruction;

    // calculate bounding box of text
    const CMainWindow& w = CMainWindow::self();
    QFont f = w.getMapFont();
    QFontMetrics fm(f);
    QRect rectText = fm.boundingRect(QRect(0, 0, 500, 0), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, str);
    rectText.adjust(-5, -5, 5, 5);
    rectText.moveBottomLeft(anchor.toPoint() + QPoint(-50, -50));

    p.setFont(f);
    CDraw::bubble(p, rectText, anchor.toPoint(), 18 /* px */, 21 /* px */);

    p.save();
    p.translate(5, 5);
    p.setPen(QGuiApplication::palette().color(QPalette::WindowText));
    p.drawText(rectText, str);
    p.restore();
  }
}

void CGisItemRte::drawLabel(QPainter& p, const QPolygonF& viewport, QList<QRectF>& blockedAreas,
                            const QFontMetricsF& fm, CGisDraw* gis) {
  QMutexLocker lock(&mutexItems);
  if (!isVisible(boundingRect, viewport, gis)) {
    return;
  }

  for (const rtept_t& rtept : std::as_const(rte.pts)) {
    QPointF pt(rtept.lon * DEG_TO_RAD, rtept.lat * DEG_TO_RAD);

    gis->convertRad2Px(pt);
    // pt = pt - rtept.focus;
    // p.drawPixmap(pt, rtept.icon);

    QRectF rect = fm.boundingRect(rtept.name);
    rect.adjust(-2, -2, 2, 2);

    // place label on top
    rect.moveCenter(pt + QPointF(rtept.icon.width() / 2, -fm.height()));
    if (CDraw::doesOverlap(blockedAreas, rect)) {
      // place label on bottom
      rect.moveCenter(pt + QPointF(rtept.icon.width() / 2, +fm.height() + rtept.icon.height()));
      if (CDraw::doesOverlap(blockedAreas, rect)) {
        // place label on right
        rect.moveCenter(pt + QPointF(rtept.icon.width() + rect.width() / 2, +fm.height()));
        if (CDraw::doesOverlap(blockedAreas, rect)) {
          // place label on left
          rect.moveCenter(pt + QPointF(-rect.width() / 2, +fm.height()));
          if (CDraw::doesOverlap(blockedAreas, rect)) {
            // failed to place label anywhere
            return;
          }
        }
      }
    }

    CDraw::text(rtept.name, p, rect.toRect(), Qt::darkBlue);
    blockedAreas << rect;
  }
}

void CGisItemRte::drawHighlight(QPainter& p) {
  QMutexLocker lock(&mutexItems);

  if (line.isEmpty() || hasUserFocus()) {
    return;
  }

  p.setPen(QPen(QColor(255, 0, 0, 100), 11, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.drawPolyline(line);
}

void CGisItemRte::readRouteDataFromGisLine(const SGisLine& l) {
  bool doAutoRouting = !l.first().subpts.isEmpty();
  rte.pts.clear();

  for (int i = 0; i < l.size(); i++) {
    rte.pts << rtept_t();

    rtept_t& rtept = rte.pts.last();
    const point_t& pt = l[i];

    rtept.lon = pt.coord.x() * RAD_TO_DEG;
    rtept.lat = pt.coord.y() * RAD_TO_DEG;
    rtept.ele = pt.ele;
    rtept.name = pt.name;
  }

  if (doAutoRouting) {
    calc();
  }
  deriveSecondaryData();
}

void CGisItemRte::setDataFromPolyline(const SGisLine& l) {
  QMutexLocker lock(&mutexItems);
  mouseMoveFocus = nullptr;

  // [Issue #436] Add histrory entry befor the new GIS line is stored
  // because this will update the current history entry several times.
  // Therefore the new entry must be in place else the updated route
  // is stored in the previous entry as well.
  changed(tr("Changed route points."), "://icons/LineMove.svgt");

  readRouteDataFromGisLine(l);
}

void CGisItemRte::getPolylineFromData(SGisLine& l) const {
  QMutexLocker lock(&mutexItems);
  l.clear();
  for (const rtept_t& rtept : rte.pts) {
    l << point_t(QPointF(rtept.lon * DEG_TO_RAD, rtept.lat * DEG_TO_RAD));

    point_t& pt = l.last();

    pt.subpts.clear();
    for (const subpt_t& subpt : rtept.subpts) {
      pt.subpts << IGisLine::subpt_t(QPointF(subpt.lon * DEG_TO_RAD, subpt.lat * DEG_TO_RAD));
    }
  }
}

void CGisItemRte::getPolylineDegFromData(QPolygonF& polygon) const {
  QMutexLocker lock(&mutexItems);
  polygon.clear();
  for (const rtept_t& rtept : rte.pts) {
    polygon << QPointF(rtept.lon, rtept.lat);

    for (const subpt_t& subpt : rtept.subpts) {
      polygon << QPointF(subpt.lon, subpt.lat);
    }
  }
}

void CGisItemRte::calc() {
  QMutexLocker lock(&mutexItems);
  mouseMoveFocus = nullptr;
  for (int i = 0; i < rte.pts.size(); i++) {
    rte.pts[i].subpts.clear();
  }
  CRouterSetup::self().calcRoute(getKey());
}

void CGisItemRte::reset() {
  QMutexLocker lock(&mutexItems);
  for (int i = 0; i < rte.pts.size(); i++) {
    rtept_t& pt = rte.pts[i];
    pt.subpts.clear();
    pt.fakeSubpt = subpt_t();
  }

  mouseMoveFocus = nullptr;
  rte.totalDistance = NOFLOAT;
  rte.totalTime = 0;
  rte.lastRoutedTime = QDateTime();
  rte.lastRoutedWith = "";
  rte.cmt = "";

  deriveSecondaryData();
  updateHistory();

  if (key == keyUserFocus) {
    gainUserFocus(false);
  }
}

QPointF CGisItemRte::setMouseFocusByPoint(const QPoint& pt, focusmode_e fmode, const QString& owner) {
  QMutexLocker lock(&mutexItems);

  const subpt_t* newPointOfFocus = nullptr;
  quint32 idx = 0;

  if (pt != NOPOINT && GPS_Math_DistPointPolyline(line, pt) < MIN_DIST_FOCUS) {
    quint32 i = 0;
    qint32 d1 = NOINT;

    for (const QPointF& point : std::as_const(line)) {
      int tmp = (pt - point).manhattanLength();
      if (tmp <= d1) {
        idx = i;
        d1 = tmp;
      }
      i++;
    }

    newPointOfFocus = getSubPtByIndex(idx);
  }

  if (newPointOfFocus && (newPointOfFocus->type == subpt_t::eTypeNone)) {
    newPointOfFocus = nullptr;
  }

  mouseMoveFocus = newPointOfFocus;

  return newPointOfFocus ? ((int)idx < line.size() ? line[idx] : NOPOINTF) : NOPOINTF;
}

const CGisItemRte::subpt_t* CGisItemRte::getSubPtByIndex(quint32 idx) {
  quint32 cnt = 0;
  for (const rtept_t& rtept : std::as_const(rte.pts)) {
    if (cnt == idx) {
      return &rtept.fakeSubpt;
    }

    for (const subpt_t& subpt : rtept.subpts) {
      cnt++;
      if (cnt == idx) {
        return &subpt;
      }
    }
    cnt++;
  }

  return nullptr;
}

void CGisItemRte::setResultFromRoutino(Routino_Output* route, const QString& options) {
  QMutexLocker lock(&mutexItems);

  qint32 idxRtept = -1;
  rtept_t* rtept = nullptr;

  QDateTime time = CClock::nowUtc();

  Routino_Output* next = route;
  while (next) {
    if (next->type == ROUTINO_POINT_WAYPOINT) {
      idxRtept++;
      rtept = &rte.pts[idxRtept];
      rtept->subpts.clear();
      rtept->fakeSubpt.lon = next->lon * RAD_TO_DEG;
      rtept->fakeSubpt.lat = next->lat * RAD_TO_DEG;

      rtept->fakeSubpt.turn = next->turn;
      rtept->fakeSubpt.bearing = next->bearing;
      rtept->fakeSubpt.distance = next->dist * 1000;
      rtept->fakeSubpt.time = time.addSecs(next->time * 60);

      rtept->fakeSubpt.type = subpt_t::eTypeWpt;
      rtept->fakeSubpt.instruction = QString(next->desc1) + ".\n" + QString(next->desc2) + ".";

      rte.totalDistance = rtept->fakeSubpt.distance;
      rte.totalTime = rtept->fakeSubpt.time.toSecsSinceEpoch() - time.toSecsSinceEpoch();
    } else if (rtept != nullptr) {
      rtept->subpts << subpt_t();
      subpt_t& subpt = rtept->subpts.last();
      subpt.lon = next->lon * RAD_TO_DEG;
      subpt.lat = next->lat * RAD_TO_DEG;

      subpt.turn = next->turn;
      subpt.bearing = next->bearing;
      subpt.distance = next->dist * 1000;
      subpt.time = time.addSecs(next->time * 60);

      if (next->name != 0) {
        subpt.streets << next->name;
      }

      if (next->type > ROUTINO_POINT_CHANGE) {
        subpt.type = subpt_t::eTypeJunct;
      } else {
        subpt.type = subpt_t::eTypeNone;
      }

      rte.totalDistance = subpt.distance;
      rte.totalTime = subpt.time.toSecsSinceEpoch() - time.toSecsSinceEpoch();
      subpt.instruction = QString(next->desc1) + ".\n" + QString(next->desc2) + ".";
    }

    next = next->next;
  }

  rte.lastRoutedTime = CClock::nowUtc();
  rte.lastRoutedWith = "Routino, " + options;

  deriveSecondaryData();
  updateHistory();
}

void CGisItemRte::setResultFromBRouter(const QDomDocument& xml, const QString& options) {
  QMutexLocker lock(&mutexItems);

  rte.totalDistance = 0.;
  rte.totalTime = 0;

  quint32 totalTime = 0;
  const QDomNodeList& nodes = xml.childNodes();
  for (int i = 0; i < nodes.count(); i++) {
    const QDomNode& node = nodes.at(i);
    if (node.isComment()) {
      const QString& comment = node.toComment().data();
      // ' track-length = 3181 filtered ascend = 70 plain-ascend = 5 cost=8491 energy=.0kwh time=16m 30s '
      // BRouter <= 1.7.8 does not set start point's time extension for route without intermediate points,
      // use comment's time as workaround!
      const QRegularExpressionMatch& match =
          QRegularExpression("time\\s*=\\s*((\\d+)(?:h ))?((\\d+)(?:m ))?((\\d+)(?:s))").match(comment);
      if (match.hasMatch()) {
        totalTime += match.captured(2).toUInt() * 3600;
        totalTime += match.captured(4).toUInt() * 60;
        totalTime += match.captured(6).toUInt();
      }
      break;
    }
  }

  QVector<subpt_t> shape;

  const QDomElement& gpx = xml.documentElement();
  // read the shape
  const QDomElement& xmlShape = gpx.firstChildElement("trk");
  const QDomElement& xmlShapePoints = xmlShape.firstChildElement("trkseg");
  const QDomNodeList& xmlLatLng = xmlShapePoints.elementsByTagName("trkpt");
  const qint32 N = xmlLatLng.size();
  for (int n = 0; n < N; n++) {
    const QDomElement& elem = xmlLatLng.item(n).toElement();
    shape << subpt_t();
    subpt_t& subpt = shape.last();
    subpt.lon = elem.attribute("lon").toDouble();
    subpt.lat = elem.attribute("lat").toDouble();
    subpt.ele = elem.firstChildElement("ele").text().toDouble();
    if (n > 0) {
      const subpt_t& other = shape[n - 1];
      rte.totalDistance += GPS_Math_Distance(subpt.lon * DEG_TO_RAD, subpt.lat * DEG_TO_RAD, other.lon * DEG_TO_RAD,
                                             other.lat * DEG_TO_RAD);
    }
    subpt.distance = rte.totalDistance;
  }

  // build list of maneuvers
  const QDomElement& xmlLeg = gpx.firstChildElement("rte");
  if (!xmlLeg.isNull()) {
    const QDomNodeList& xmlManeuvers = xmlLeg.elementsByTagName("rtept");
    const qint32 M = xmlManeuvers.size();
    const QDateTime& time = CClock::nowUtc();
    int prevIdx = -1;
    QString valDist, unitDist;
    QString valTime, unitTime;
    for (int m = 0; m < M; m++) {
      const QDomNode& xmlManeuver = xmlManeuvers.item(m);
      /* <rtept lat="48.322380" lon="11.601220">
          <desc>right</desc>
          <extensions>
           <time>21</time>
           <turn>TR</turn>
           <turn-angle>45.655945</turn-angle>
           <offset>76</offset>
          </extensions>
         </rtept> */
      const QDomElement& extension = xmlManeuver.firstChildElement("extensions");
      int idx = extension.firstChildElement("offset").text().toInt();
      subpt_t& subpt = shape[idx];
      subpt.type = subpt_t::eTypeJunct;
      subpt.instruction = xmlManeuver.firstChildElement("desc").text();
      const QString& command = extension.firstChildElement("turn").text();
      // commands see at https://github.com/abrensch/brouter/blob/master/docs/features/voicehints.md
      if (command == "C") {
        subpt.bearing = 0;
        subpt.instruction = tr("Go straight");
      } else if (command == "TL") {
        subpt.bearing = -90;
        subpt.instruction = tr("Turn left");
      } else if (command == "TSLL") {
        subpt.bearing = -45;
        subpt.instruction = tr("Turn slightly left");
      } else if (command == "TSHL") {
        subpt.bearing = -135;
        subpt.instruction = tr("Turn sharply left");
      } else if (command == "TR") {
        subpt.bearing = 90;
        subpt.instruction = tr("Turn right");
      } else if (command == "TSLR") {
        subpt.bearing = 45;
        subpt.instruction = tr("Turn slightly right");
      } else if (command == "TSHR") {
        subpt.bearing = 135;
        subpt.instruction = tr("Turn sharply right");
      } else if (command == "KL") {
        subpt.bearing = 0;
        subpt.instruction = tr("Keep left");
      } else if (command == "KR") {
        subpt.bearing = 0;
        subpt.instruction = tr("Keep right");
      } else if (command == "TLU") {
        subpt.bearing = -180;
        subpt.instruction = tr("U-turn left");
      } else if (command == "TU") {
        subpt.bearing = 180;
        subpt.instruction = tr("U-turn");
      } else if (command == "TRU") {
        subpt.bearing = 180;
        subpt.instruction = tr("U-turn right");
      } else if (command.startsWith("RNDB")) {
        subpt.bearing = 0;
        subpt.instruction = tr("Roundabout exit %1").arg(command.mid(4));
      } else if (command.startsWith("RNLB")) {
        subpt.bearing = 0;
        subpt.instruction = tr("Roundabout left exit %1").arg(command.mid(4));
      } else if (command == "EL") {
        subpt.bearing = 0;
        subpt.instruction = tr("Exit left");
      } else if (command == "ER") {
        subpt.bearing = 0;
        subpt.instruction = tr("Exit right");
      } else if (subpt.instruction == "start") {
        subpt.instruction = tr("Start");
      } else if (subpt.instruction == "destination") {
        subpt.instruction = tr("Destination");
      }
      subpt.turn = extension.firstChildElement("turn-angle").text().toInt();
      if (subpt.turn != 0) {
        subpt.instruction += tr(", %1 degrees").arg(subpt.turn);
      }
      subpt.time = time.addSecs(rte.totalTime);
      const QDomElement& timeElement = extension.firstChildElement("time");
      if (!timeElement.isNull()) {
        rte.totalTime += timeElement.text().toUInt();
      } else if (m == 0) {
        rte.totalTime = totalTime;  // use time workaround for start
      }
      if (prevIdx != -1) {
        subpt_t& other = shape[prevIdx];
        IUnit::self().meter2distance(subpt.distance - other.distance, valDist, unitDist);
        IUnit::self().seconds2time(other.time.secsTo(subpt.time), valTime, unitTime);
        other.instruction += "\n" + tr("Follow the route for %1%2 or %3%4").arg(valDist, unitDist, valTime, unitTime);
      }
      prevIdx = idx;
    }
  }

  // match routepoints to shape
  qint32 startIdx = 0;
  qint32 minDistIdx = 0;

  for (qint32 rtIdx = 0; rtIdx < rte.pts.size() - 1; rtIdx++) {
    rtept_t& routePoint = rte.pts[rtIdx];
    const rtept_t& nextRoutePoint = rte.pts[rtIdx + 1];

    qreal minDist = std::pow(nextRoutePoint.lon - shape[minDistIdx].lon, 2) +
                    std::pow(nextRoutePoint.lat - shape[minDistIdx].lat, 2);
    for (qint32 idx = startIdx + 1; idx < shape.size(); idx++) {
      qreal dist = std::pow(nextRoutePoint.lon - shape[idx].lon, 2) + std::pow(nextRoutePoint.lat - shape[idx].lat, 2);
      if (dist < minDist) {
        minDist = dist;
        minDistIdx = idx;
      }
    }
    routePoint.ele = shape[startIdx].ele;
    routePoint.subpts = shape.mid(startIdx, minDistIdx - startIdx);
    routePoint.fakeSubpt.lon = routePoint.lon;
    routePoint.fakeSubpt.lat = routePoint.lat;
    routePoint.fakeSubpt.ele = routePoint.ele;
    startIdx = minDistIdx;
  }

  rtept_t& rtept = rte.pts.last();
  rtept.ele = shape[minDistIdx].ele;
  rtept.subpts << shape.last();
  rtept.fakeSubpt.lon = rtept.lon;
  rtept.fakeSubpt.lat = rtept.lat;
  rtept.fakeSubpt.ele = rtept.ele;

  rte.lastRoutedTime = CClock::nowUtc();
  rte.lastRoutedWith = QString("BRouter %1").arg(options);

  deriveSecondaryData();
  updateHistory();
}

QMap<searchProperty_e, CGisItemRte::fSearch> CGisItemRte::keywordLambdaMap = CGisItemRte::initKeywordLambdaMap();
QMap<searchProperty_e, CGisItemRte::fSearch> CGisItemRte::initKeywordLambdaMap() {
  QMap<searchProperty_e, CGisItemRte::fSearch> map;
  map.insert(eSearchPropertyGeneralName, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->rte.name;
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralFullText, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getInfo(eFeatureShowFullText | eFeatureShowName);
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralElevation, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->rte.minElevation, searchValue.value1, searchValue.str1);
    IUnit::self().meter2elevation(item->rte.maxElevation, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralComment, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getComment();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralDescription, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = item->getDescription();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralRating, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->getRating();
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralKeywords, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = QStringList(item->getTags().values()).join(", ");
    return searchValue;
  });
  map.insert(eSearchPropertyGeneralType, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.str1 = tr("route");
    return searchValue;
  });
  // Route specific
  map.insert(eSearchPropertyRteTrkDistance, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2distance(item->rte.totalDistance, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkAscent, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->rte.ascent, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkDescent, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->rte.descent, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMinElevation, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->rte.minElevation, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkMaxElevation, [](CGisItemRte* item) {
    searchValue_t searchValue;
    IUnit::self().meter2elevation(item->rte.maxElevation, searchValue.value1, searchValue.str1);
    return searchValue;
  });
  map.insert(eSearchPropertyRteTrkTotalTime, [](CGisItemRte* item) {
    searchValue_t searchValue;
    searchValue.value1 = item->rte.maxElevation;
    searchValue.str1 = "s";
    return searchValue;
  });
  return map;
}

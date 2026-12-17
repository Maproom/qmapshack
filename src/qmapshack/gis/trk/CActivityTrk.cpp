/**********************************************************************************************
    Copyright (C) 2014-2015 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "gis/trk/CActivityTrk.h"

#include "gis/CGisWorkspace.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CSettings.h"
#include "svgticon/CSvgtIcon.h"
#include "units/IUnit.h"

namespace {
/** @return the speed, NOFLOAT without time */
qreal speedOf(qreal meter, qreal seconds) { return seconds > 0 ? meter / seconds : NOFLOAT; }
}  // namespace

QVector<CActivityTrk::desc_t> CActivityTrk::actDescriptor;

#define DESCRIPTOR_ENTRY(name, icon, enumAct, colorIdx)                             \
  {                                                                                 \
    CTrackData::trkpt_t::enumAct, name, "://icons/" icon ".svgt",                   \
        IGisItem::getColorMap()[qMin(colorIdx, IGisItem::eColorTransparent)].color, \
        IGisItem::getColorMap()[qMin(colorIdx, IGisItem::eColorTransparent)].line   \
  }

CActivityTrk::desc_t CActivityTrk::dummyDesc;

CActivityTrk::CActivityTrk(CGisItemTrk* trk) : trk(trk) {}

void CActivityTrk::init() {
  dummyDesc = DESCRIPTOR_ENTRY("-", "ActNone", eAct20None, IGisItem::eColorTransparent);

  actDescriptor = {DESCRIPTOR_ENTRY(tr("Foot"), "ActFoot", eAct20Foot, IGisItem::eColorBlack),
                   DESCRIPTOR_ENTRY(tr("Bicycle"), "ActCycle", eAct20Cycle, IGisItem::eColorDarkRed),
                   DESCRIPTOR_ENTRY(tr("Motor Bike"), "ActBike", eAct20Bike, IGisItem::eColorDarkGreen),
                   DESCRIPTOR_ENTRY(tr("Car"), "ActCar", eAct20Car, IGisItem::eColorDarkYellow),
                   DESCRIPTOR_ENTRY(tr("Cable Car"), "ActCable", eAct20Cable, IGisItem::eColorDarkBlue),
                   DESCRIPTOR_ENTRY(tr("Swim"), "ActSwim", eAct20Swim, IGisItem::eColorDarkMagenta),
                   DESCRIPTOR_ENTRY(tr("Ship"), "ActShip", eAct20Ship, IGisItem::eColorDarkCyan),
                   DESCRIPTOR_ENTRY(tr("Aeronautic"), "ActAero", eAct20Aero, IGisItem::eColorLightGray),
                   DESCRIPTOR_ENTRY(tr("Ski/Winter"), "ActSki", eAct20Ski, IGisItem::eColorDarkGray),
                   DESCRIPTOR_ENTRY(tr("Public Transport"), "ActTrain", eAct20Train, IGisItem::eColorRed)};

  SETTINGS;
  cfg.beginGroup("Activities");
  int i = 0;
  for (desc_t& desc : actDescriptor) {
    desc.color = QColor(cfg.value(QString("color%1").arg(i), desc.color.name()).toString());
    desc.line = cfg.value(QString("line%1").arg(i), desc.line).toString();
    ++i;
  }
  cfg.endGroup();  // Activities
}

void CActivityTrk::release() {
  SETTINGS;
  cfg.beginGroup("Activities");
  int i = 0;
  for (desc_t& desc : actDescriptor) {
    cfg.setValue(QString("color%1").arg(i), desc.color.name());
    cfg.setValue(QString("line%1").arg(i), desc.line);
    ++i;
  }
  cfg.endGroup();  // Activities
}

QMenu* CActivityTrk::getMenu(const IGisItem::key_t& key, QWidget* parent, bool execute) {
  QList<IGisItem::key_t> keys;
  keys << key;
  return getMenu(keys, parent, execute);
}

QMenu* CActivityTrk::getMenu(const QList<IGisItem::key_t>& keys, QWidget* parent, bool execute) {
  QMenu* menu = new QMenu(tr("Set Track Activity"), parent);
  menu->setIcon(QIcon("://icons/Activity.svgt"));
  QAction* act;

  act = menu->addAction(QIcon("://icons/ActNone.svgt"), tr("No Activity"));
  act->setObjectName("actionActivity_" + QString::number(CTrackData::trkpt_t::eAct20None));
  auto func = [keys]() { CGisWorkspace::self().slotActivityTrkByKey(keys, CTrackData::trkpt_t::eAct20None); };
  QAction::connect(act, &QAction::triggered, &CGisWorkspace::self(), func);

  for (const desc_t& desc : std::as_const(actDescriptor)) {
    act = menu->addAction(QIcon(desc.iconSvg), desc.name);
    // The act20_e value; the name is translated.
    act->setObjectName("actionActivity_" + QString::number(desc.activity));
    auto func = [keys, desc]() { CGisWorkspace::self().slotActivityTrkByKey(keys, desc.activity); };
    QAction::connect(act, &QAction::triggered, &CGisWorkspace::self(), func);
  }

  if (execute) {
    menu->exec(QCursor::pos());
    delete menu;
    return nullptr;
  }

  return menu;
}

void CActivityTrk::updateFlags() {
  const CTrackData& data = trk->getTrackData();
  trkact_t lastAct = CTrackData::trkpt_t::eAct20Bad;

  for (const CTrackData::trkpt_t& pt : data) {
    pt.unsetFlag(CTrackData::trkpt_t::eFlagActivity);
    if (lastAct != pt.getAct()) {
      pt.setActivityFlag();
      lastAct = pt.getAct();
    }
  }

  const CTrackData::trkpt_t* last = data.last();
  if (last != nullptr) {
    last->setActivityFlag();
  }
}

void CActivityTrk::update() {
  allActivities.clear();
  activityRanges.clear();
  activitySummary.clear();

  const CTrackData& data = trk->getTrackData();
  const CTrackData::trkpt_t* lastTrkpt = nullptr;
  const CTrackData::trkpt_t* startTrkpt = nullptr;

  trkact_t lastAct = CTrackData::trkpt_t::eAct20Bad;
  for (const CTrackData::trkpt_t& pt : data) {
    allActivities << pt.getAct();

    lastTrkpt = &pt;
    if (pt.getAct() != lastAct) {
      if (startTrkpt != nullptr) {
        summary_t& summary = activitySummary[lastAct];
        summary.distance += lastTrkpt->distance - startTrkpt->distance;
        summary.ascent += lastTrkpt->ascent - startTrkpt->ascent;
        summary.descent += lastTrkpt->descent - startTrkpt->descent;
        summary.ellapsedSeconds += lastTrkpt->elapsedSeconds - startTrkpt->elapsedSeconds;
        summary.ellapsedSecondsMoving += lastTrkpt->elapsedSecondsMoving - startTrkpt->elapsedSecondsMoving;

        activityRanges << range_t();
        range_t& activity = activityRanges.last();

        activity.idxTotalBeg = startTrkpt->idxTotal;
        activity.idxTotalEnd = lastTrkpt->idxTotal;
        activity.activity = lastAct;
      }

      startTrkpt = &pt;
      lastAct = pt.getAct();
    }
  }

  if (lastTrkpt == nullptr || startTrkpt == nullptr) {
    return;
  }

  summary_t& summary = activitySummary[lastAct];
  summary.distance += lastTrkpt->distance - startTrkpt->distance;
  summary.ascent += lastTrkpt->ascent - startTrkpt->ascent;
  summary.descent += lastTrkpt->descent - startTrkpt->descent;
  summary.ellapsedSeconds += lastTrkpt->elapsedSeconds - startTrkpt->elapsedSeconds;
  summary.ellapsedSecondsMoving += lastTrkpt->elapsedSecondsMoving - startTrkpt->elapsedSecondsMoving;

  activityRanges << range_t();
  range_t& activity = activityRanges.last();

  activity.idxTotalBeg = startTrkpt->idxTotal;
  activity.idxTotalEnd = lastTrkpt->idxTotal;
  activity.activity = lastAct;

  //    for(int i = 0; i < 9; i++)
  //    {
  //        summary_t& stat   = summaries[i];
  //        qDebug() << "--------------" << i << "--------------";
  //        qDebug() << "stat.distance" << stat.distance;
  //        qDebug() << "stat.ascent" << stat.ascent;
  //        qDebug() << "stat.descent" << stat.descent;
  //        qDebug() << "stat.timeMoving" << stat.ellapsedSecondsMoving;
  //        qDebug() << "stat.timeTotal" << stat.ellapsedSeconds;
  //    }
}

void CActivityTrk::printTable(QString& str) const {
  const auto row = [&str](const QString& head, const summary_t& s) {
    QString val, unit;
    str += "<tr><td>" + head + "</td>";
    IUnit::self().meter2distance(s.distance, val, unit);
    str += QString("<td align='right'>&nbsp;&nbsp;%1 %2</td>").arg(val, unit);
    IUnit::self().meter2elevation(qMin(s.ascent, NOFLOAT), val, unit);
    str += QString("<td align='right'>&nbsp;&nbsp;%1%2</td>").arg(val, unit);
    IUnit::self().meter2elevation(qMin(s.descent, NOFLOAT), val, unit);
    str += QString("<td align='right'>&nbsp;&nbsp;%1%2</td>").arg(val, unit);
    for (const qreal seconds : {s.ellapsedSecondsMoving, s.ellapsedSeconds}) {
      QString val2, unit2;
      IUnit::self().seconds2time(seconds, val, unit);
      IUnit::self().meter2speed(speedOf(s.distance, seconds), val2, unit2);
      str += QString("<td align='right'>&nbsp;&nbsp;%1%2, %3%4</td>").arg(val, unit, val2, unit2);
    }
    str += "</tr>";
  };

  str += "<table>";
  str += "<tr><th></th><th align='right'>" + tr("Distance") + "</th><th align='right'>" + QChar(0x2197) +
         "</th><th align='right'>" + QChar(0x2198) + "</th><th align='right'>" + tr("Moving") +
         "</th><th align='right'>" + tr("Total") + "</th></tr>";

  summary_t total;
  const auto add = [&total](const summary_t& s) {
    total.distance += s.distance;
    total.ascent += s.ascent;
    total.descent += s.descent;
    total.ellapsedSeconds += s.ellapsedSeconds;
    total.ellapsedSecondsMoving += s.ellapsedSecondsMoving;
  };
  for (const desc_t& desc : std::as_const(actDescriptor)) {
    if (allActivities.contains(desc.activity)) {
      const summary_t& s = activitySummary[desc.activity];
      // the icon is a themable .svgt, baked for rich text; the line is the colour swatch, a raster
      row(QString("<img width=16 height=16 src='%1'/>&nbsp;<img src='%2'/>")
              .arg(CSvgtIcon::htmlImageSrc(desc.iconSvg), desc.line),
          s);
      add(s);
    }
  }
  const summary_t& none = activitySummary[CTrackData::trkpt_t::eAct20None];
  if (none.distance != 0) {
    row(QString("<img width=16 height=16 src='%1'/>").arg(CSvgtIcon::htmlImageSrc("://icons/ActNone.svgt")), none);
    add(none);
  }
  row("&Sigma;", total);
  str += "</table>";
}

void CActivityTrk::sumUp(QMap<trkact_t, summary_t>& summary) const {
  const QList<trkact_t>& acts = activitySummary.keys();
  for (const trkact_t& act : acts) {
    const summary_t& src = activitySummary[act];
    summary_t& dst = summary[act];

    dst.distance += src.distance;
    dst.ascent += src.ascent;
    dst.descent += src.descent;
    dst.ellapsedSeconds += src.ellapsedSeconds;
    dst.ellapsedSecondsMoving += src.ellapsedSecondsMoving;
  }
}

const CActivityTrk::desc_t& CActivityTrk::getDescriptor(trkact_t act) {
  for (const desc_t& desc : std::as_const(actDescriptor)) {
    if (desc.activity == act) {
      return desc;
    }
  }

  return dummyDesc;
}

void CActivityTrk::setColor(trkact_t act, const IGisItem::color_t& color) {
  for (desc_t& desc : actDescriptor) {
    if (desc.activity == act) {
      desc.color = color.color;
      desc.line = color.line;
      return;
    }
  }
}

void CActivityTrk::getActivityNames(QStringList& names) const {
  for (const desc_t& desc : std::as_const(actDescriptor)) {
    if (allActivities.contains(desc.activity)) {
      names << desc.name;
    }
  }
}

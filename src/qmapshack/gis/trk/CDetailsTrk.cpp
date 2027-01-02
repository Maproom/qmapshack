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

#include "gis/trk/CDetailsTrk.h"

#include <QtWidgets>
#include <limits>
#include <memory>

#include "CMainWindow.h"
#include "gis/trk/CEnergyCyclingDialog.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CTrkArrangeDialog.h"
#include "gis/trk/CTrkFilterWindow.h"
#include "gis/trk/CTrkInfoPanel.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "gis/trk/CTrkStyleWindow.h"
#include "gis/trk/surface/CSurface.h"
#include "helpers/CWaitCursor.h"
#include "plot/CPlotController.h"
#include "plot/CPlotLimitsDialog.h"
#include "plot/CPlotSetupDialog.h"
#include "plot/CPlotWidget.h"
#include "svgticon/CSvgtIcon.h"
#include "theme/CUiTheme.h"
#include "units/IUnit.h"
#include "widgets/CHistoryListWidget.h"

/** Height of the history window when it opens first; its width follows the entries */
static constexpr qint32 kHeightHistory = 300;
static constexpr qint32 kMaxScenarioChars = 24;
static constexpr QLatin1StringView kScenarioMark{" *"};

static void showToolWindow(QWidget* window) {
  window->show();
  window->raise();
  window->activateWindow();
}

static QString withUnit(const QString& val, const QString& unit) {
  return unit.isEmpty() ? val : QString("%1 %2").arg(val, unit);
}

static QString distanceText(qreal meter) {
  if (meter == NOFLOAT) {
    return "";
  }
  QString val, unit;
  IUnit::self().meter2distance(meter, val, unit);
  return withUnit(val, unit);
}

static QString elevationText(qreal meter) {
  if (meter == NOFLOAT) {
    return "";
  }
  QString val, unit;
  IUnit::self().meter2elevation(meter, val, unit);
  return withUnit(val, unit);
}

static QString speedText(qreal meterPerSecond) {
  if (meterPerSecond == NOFLOAT) {
    return "";
  }
  QString val, unit;
  IUnit::self().meter2speed(meterPerSecond, val, unit);
  return withUnit(val, unit);
}

static QString slopeText(qreal slope) {
  if (slope == NOFLOAT) {
    return "";
  }
  QString val, unit;
  IUnit::self().slope2string(slope, val, unit);
  return withUnit(val, unit);
}

static QString timeText(qreal seconds) {
  if (seconds == NOFLOAT) {
    return "";
  }
  QString val, unit;
  IUnit::self().seconds2time(seconds, val, unit);
  return withUnit(val, unit);
}

static QString percentage(qreal value, qreal total) {
  return (value == NOFLOAT) || (total <= 0) ? QString() : QString("%1%").arg(value * 100 / total, 0, 'f', 0);
}

static QString extensionText(const CTrackData::trkpt_t& pt, const QString& key) {
  const CKnownExtension& ext = CKnownExtension::get(key);
  // a value derived by QMapShack is a member of the point, not an extension
  if (ext.known && ext.derivedQMS) {
    const qreal val = ext.valueFunc(pt);
    return val == NOFLOAT ? "" : withUnit(QString::number(val * ext.factor, 'f', 0), ext.unit);
  }
  if (!pt.extensions.contains(key)) {
    return "";
  }
  return ext.known ? withUnit(QString::number(ext.valueFunc(pt) * ext.factor, 'f', 1), ext.unit)
                   : pt.extensions[key].toString().simplified();
}

/** Values with a column of their own in the readout */
static const QSet<QString>& readoutInternalKeys() {
  static const QSet<QString> keys = {CKnownExtension::internalSlope,     CKnownExtension::internalEle,
                                     CKnownExtension::internalSpeedDist, CKnownExtension::internalSpeedTime,
                                     CKnownExtension::internalProgress,  CKnownExtension::internalSurface,
                                     CKnownExtension::internalWayType};
  return keys;
}

CDetailsTrk::CDetailsTrk(CGisItemTrk& trk) : INotifyTrk(CGisItemTrk::eVisualDetails), trk(trk) {
  setupUi(this);
  CSvgtIcon::load(labelNogo, "://icons/NoGo.svgt");

  labelHelpTrackPointInfo->setText(
      tr("<b>Track Point Information</b><br/>"
         "Add a short description to a track point: right click on it in the graphs, "
         "or left click on it on the map. Points with a description get numbered bullets along the track. "
         "Waypoints of the project close to the track are listed as well."));

  connect(treeTrackPointInfo, &CTableTrkInfo::sigHasTrkPtInfo, this, &CDetailsTrk::slotHasTrkPtInfo);
  treeTrackPoint->enableColumnSelection();
  treeTrackPoint->enableContextMenu();
  treeTrackPoint->setTrack(&trk);
  connect(treeTrackPoint, &CTableTrk::sigColumnsChanged, this, [this](const QStringList& keys) {
    scenario.setPointColumns(keys);
    updateScenarioActions();
  });

  // a tool bar moves the buttons that do not fit into a menu, it does not widen the panel
  QToolBar* toolBarPoints = new QToolBar(this);
  QActionGroup* actionGroupPoints = new QActionGroup(toolBarPoints);
  auto addPointFilter = [&](const QString& name, CTableTrk::filter_e filter) {
    QAction* action = actionGroupPoints->addAction(name);
    action->setCheckable(true);
    action->setChecked(filter == CTableTrk::eFilterVisible);
    toolBarPoints->addAction(action);
    connect(action, &QAction::triggered, this, [this, filter]() { treeTrackPoint->setFilter(filter); });

    auto showCount = [this, action, name, filter]() {
      action->setText(QString("%1 (%2)").arg(name).arg(treeTrackPoint->getCntPoints(filter)));
    };
    connect(treeTrackPoint, &CTableTrk::sigUpdated, action, showCount);
    showCount();
  };
  addPointFilter(tr("All points"), CTableTrk::eFilterAll);
  addPointFilter(tr("Visible"), CTableTrk::eFilterVisible);
  addPointFilter(tr("Hidden"), CTableTrk::eFilterHidden);
  addPointFilter(tr("Invalid"), CTableTrk::eFilterInvalid);
  addPointFilter(tr("With description"), CTableTrk::eFilterDesc);
  verticalLayout_4->insertWidget(0, toolBarPoints);

  treeTrackPointInfo->setTrack(&trk);

  if (trk.isOnDevice()) {
    toolReadOnly->setDisabled(true);
  }

  infoPanel = new CTrkInfoPanel(trk, this);
  setupScenarioMenu();
  loadScenario(trk.getScenarioId());
  connect(comboScenario, &QComboBox::activated, this, &CDetailsTrk::slotSelectScenario);
  connect(&CTrkScenarioStore::self(), &CTrkScenarioStore::sigChanged, this, &CDetailsTrk::slotScenariosChanged);

  connect(toolReadOnly, &QToolButton::toggled, this, &CDetailsTrk::slotChangeReadOnlyMode);

  connect(toolActivity, &QToolButton::clicked, this, &CDetailsTrk::slotSetActivities);
  connect(toolSetEnergyCycling, &QToolButton::clicked, this, &CDetailsTrk::slotSetEnergyCycling);

  connect(lineName, &QLineEdit::textEdited, this, &CDetailsTrk::slotNameChanged);
  connect(lineName, &QLineEdit::editingFinished, this, &CDetailsTrk::slotNameChangeFinished);

  windowStyle = new CTrkStyleWindow(trk, this);
  connect(toolStyle, &QToolButton::clicked, this, [this]() { showToolWindow(windowStyle); });

  listHistory = new CHistoryListWidget(this);
  listHistory->setObjectName("listHistory");
  listHistory->setWindowFlags(Qt::Tool);
  listHistory->resize(0, kHeightHistory);
  connect(listHistory, &CHistoryListWidget::sigChanged, this, &CDetailsTrk::updateData);
  connect(toolHistory, &QToolButton::clicked, this, &CDetailsTrk::slotShowHistory);

  windowFilter = new CTrkFilterWindow(trk, this);
  connect(toolFilter, &QToolButton::clicked, this, [this]() { showToolWindow(windowFilter); });
  connect(toolHelp, &QToolButton::clicked, this, []() { CMainWindow::self().showHelp("pages/track-details.html"); });

  updateData();
}

void CDetailsTrk::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);

  // rebuilds the comment browser, the getInfoSummary() markup and the themed tooltip, none
  // of which can be repaired from the content they already hold
  if (CUiTheme::isPaletteChange(e)) {
    updateData();
  }
}

CDetailsTrk::~CDetailsTrk() {
  // Note: Maybe we have a race condition here.
  // Usually the QPointer to "dlgDetails" should be cleared if the object is destroyed.
  trk.clearDlgDetails();
  // the profile on the map has the limits of the stored scenario from now on
  if (trk.getScenario().limits() != scenario.limits()) {
    trk.updateGraphs();
  }
}

void CDetailsTrk::slotHasTrkPtInfo(bool yes) {
  scrollHelpTrackPointInfo->setVisible(!yes);
  treeTrackPointInfo->setVisible(yes);
}

void CDetailsTrk::updateData() {
  if (originator) {
    return;
  }
  const CWaitCursor waitCursor;
  originator = true;

  bool isReadOnly = trk.isReadOnly();

  treeTrackPointInfo->updateData();

  setupReadout();
  toolReadOnly->setChecked(isReadOnly);
  labelNogo->setVisible(trk.isNogo());

  lineName->setText(trk.getName());
  lineName->setReadOnly(isReadOnly);

  plotTrack->setTrack(&trk);
  listHistory->setupHistory(trk);
  listHistory->setWindowTitle(tr("History: %1").arg(trk.getName()));

  QTabWidget* tabWidget_ = dynamic_cast<QTabWidget*>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
  if (nullptr != tabWidget_) {
    int idx = tabWidget_->indexOf(this);
    if (idx != NOIDX) {
      setObjectName(trk.getName());
      tabWidget_->setTabText(idx, trk.getName());
    }
  }

  for (const auto& [id, graph] : graphs) {
    if (!graph.controller.isNull()) {
      graph.controller->updateData();
    }
  }

  infoPanel->updateData();
  windowStyle->updateData();
  windowFilter->updateData();

  QString tooltip = tr("Set parameters to compute \"Energy Use Cycling\" for a cycling tour");
  if (!trk.getEnergyCycling().isValid()) {
    tooltip +=
        CUiTheme::spanBold(CUiTheme::Role::eError, tr(" - Computation needs valid time, elevation and slope data."));
  }
  toolSetEnergyCycling->setToolTip(tooltip);

  updateTools();
  originator = false;
}

void CDetailsTrk::setMouseFocus(const CTrackData::trkpt_t* pt) {
  plotTrack->setMouseFocus(pt);
  widgetReadout->setPoint(pt != nullptr ? readoutPoint(*pt) : CTrkReadout::row_t());
  updateHoverText();
}

void CDetailsTrk::setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) {
  const bool isRange = trk.getTrackData().getVisibleRange(pt1, pt2);
  widgetReadout->setRange(isRange ? readoutRange(*pt1, *pt2) : CTrkReadout::row_t());
  updateHoverText();
  plotTrack->setMouseRangeFocus(isRange ? pt1 : nullptr, isRange ? pt2 : nullptr);
}

void CDetailsTrk::updateHoverText() {
  const QString& text = widgetReadout->toToolTip();
  for (const auto& [id, graph] : graphs) {
    graph.widget->setHoverText(text);
  }
}

void CDetailsTrk::setupReadout() {
  const CTrackData& data = trk.getTrackData();
  const auto hasPoint = [&data](const std::function<bool(const CTrackData::trkpt_t&)>& cond) {
    return data.getTrkPtByCondition(cond) != nullptr;
  };
  const bool hasElevation = hasPoint([](const CTrackData::trkpt_t& pt) { return pt.ele != NOINT; });
  const bool hasClimb = hasElevation && !trk.isTrkElevationInvalid();
  const bool hasTime = trk.getTimeStart().isValid();
  const bool hasSpeed = hasPoint([](const CTrackData::trkpt_t& pt) { return pt.speed != NOFLOAT; });
  const bool hasSlope = hasPoint([](const CTrackData::trkpt_t& pt) { return pt.slope1 != NOFLOAT; });
  const bool hasSurface = hasPoint([](const CTrackData::trkpt_t& pt) { return pt.surfaceClass >= 0; });

  QList<CTrkReadout::column_t> columns;
  columnsReadout.clear();
  const auto add = [&](bool has, column_e column, CTrkReadout::drop_e drop, const QString& name,
                       const QString& nameLong) {
    if (has) {
      columnsReadout << column;
      columns << CTrkReadout::column_t{drop, name, nameLong};
    }
  };
  add(true, eColDistance, CTrkReadout::eDropNever, tr("Distance"), tr("Distance"));
  add(hasElevation, eColElevation, CTrkReadout::eDropNever, tr("Elevation"), tr("Elevation"));
  add(hasClimb, eColAscent, CTrkReadout::eDropNever, tr("Ascent"), tr("Ascent"));
  add(hasClimb, eColDescent, CTrkReadout::eDropNever, tr("Descent"), tr("Descent"));
  add(hasTime, eColTime, CTrkReadout::eDropDuration, tr("Time"), tr("Time"));
  add(hasTime, eColMoving, CTrkReadout::eDropDuration, tr("Moving"), tr("Time moving"));
  add(hasTime, eColClock, CTrkReadout::eDropClock, tr("Clock"), tr("Clock time"));
  add(hasSpeed, eColSpeed, CTrkReadout::eDropSpeed, tr("Speed"), tr("Speed"));
  add(hasSlope, eColSlope, CTrkReadout::eDropSlope, tr("Slope"), tr("Slope"));
  add(hasSurface, eColSurface, CTrkReadout::eDropSurface, tr("Surface"), tr("Surface"));

  keysReadout.clear();
  const QStringList& sources = trk.getExistingDataSources();
  for (const QString& key : sources) {
    if (readoutInternalKeys().contains(key)) {
      continue;
    }
    keysReadout << key;
    const CKnownExtension& ext = CKnownExtension::get(key);
    const QString tag = key.split("|").last();
    columns << CTrkReadout::column_t{CTrkReadout::eDropSensor, ext.known ? ext.nameShortText : tag,
                                     ext.known ? ext.nameLongText : tag};
  }
  widgetReadout->setColumns(columns);

  // the sums are longest at the end of the track
  const CTrackData::trkpt_t* first = data.getTrkPtByTotalIndex(0);
  const CTrackData::trkpt_t* last = data.last();
  if (data.getVisibleRange(first, last)) {
    widgetReadout->reserve(readoutPoint(*last));
    widgetReadout->reserve(readoutRange(*first, *last));
  }

  const CTrackData::trkpt_t *pt1 = nullptr, *pt2 = nullptr;
  trk.getMouseRange(pt1, pt2);
  setMouseFocus(trk.getMouseMoveFocusPoint());
  setMouseRangeFocus(pt1, pt2);
}

CTrkReadout::row_t CDetailsTrk::readoutPoint(const CTrackData::trkpt_t& pt) const {
  CTrkReadout::row_t row;
  const bool isHidden = pt.idxVisible == NOIDX;
  const bool hasTime = pt.time.isValid();

  row.title = tr("Point %1").arg(isHidden ? pt.idxTotal : pt.idxVisible);

  for (const column_e column : columnsReadout) {
    CTrkReadout::cell_t cell;
    switch (column) {
      case eColDistance:
        cell = {distanceText(pt.distance), percentage(pt.distance, trk.getTotalDistance()), ""};
        break;
      case eColElevation:
        cell.text = pt.ele != NOINT ? elevationText(pt.ele) : "";
        break;
      case eColAscent:
        cell = {elevationText(pt.ascent), percentage(pt.ascent, trk.getTotalAscent()), ""};
        break;
      case eColDescent:
        cell = {elevationText(pt.descent), percentage(pt.descent, trk.getTotalDescent()), ""};
        break;
      case eColTime:
        cell.text = hasTime ? timeText(pt.elapsedSeconds) : "";
        break;
      case eColMoving:
        if (hasTime) {
          cell = {timeText(pt.elapsedSecondsMoving),
                  percentage(pt.elapsedSecondsMoving, trk.getTotalElapsedSecondsMoving()), ""};
        }
        break;
      case eColClock:
        cell.text = hasTime ? IUnit::datetime2string(pt.time, IUnit::eTimeFormatTime, pt.radPoint()) : "";
        break;
      case eColSpeed:
        cell.text = speedText(pt.speed);
        break;
      case eColSlope:
        cell.text = slopeText(pt.slope1);
        break;
      case eColSurface:
        cell.text = pt.surfaceClass >= 0 ? CSurface::labelName(CSurface::label_e(pt.surfaceLabel)) : "";
        break;
    }
    row.cells << cell;
  }
  for (const QString& key : keysReadout) {
    row.cells << CTrkReadout::cell_t{extensionText(pt, key), "", ""};
  }

  if (hasTime) {
    row.extras << CTrkReadout::extra_t{tr("Date"),
                                       IUnit::datetime2string(pt.time, IUnit::eTimeFormatShortPlusSecs, pt.radPoint())};
  }
  if (pt.surfaceClass >= 0) {
    row.extras << CTrkReadout::extra_t{tr("Surface class"), CSurface::className(CSurface::class_e(pt.surfaceClass))}
               << CTrkReadout::extra_t{tr("Way type"), CSurface::wayTypeName(CSurface::waytype_e(pt.surfaceWay))};
  }
  // without a column: tags with text
  QStringList keys = pt.extensions.keys();
  keys.sort();
  for (const QString& key : std::as_const(keys)) {
    if (!keysReadout.contains(key)) {
      const CKnownExtension& ext = CKnownExtension::get(key);
      row.extras << CTrkReadout::extra_t{ext.known ? ext.nameLongText : key.split("|").last(), extensionText(pt, key)};
    }
  }
  if (pt.idxVisible != pt.idxTotal) {
    row.extras << CTrkReadout::extra_t{tr("Index in all points"), QString::number(pt.idxTotal)};
  }
  return row;
}

CTrkReadout::row_t CDetailsTrk::readoutRange(const CTrackData::trkpt_t& pt1, const CTrackData::trkpt_t& pt2) const {
  CTrkReadout::row_t row;
  const CTrackData::range_stats_t& stats = trk.getRangeStats(pt1, pt2);

  row.title = tr("Range");
  for (const column_e column : columnsReadout) {
    CTrkReadout::cell_t cell;
    switch (column) {
      case eColDistance:
        cell = {distanceText(stats.distance), percentage(stats.distance, trk.getTotalDistance()), ""};
        break;
      case eColAscent:
        cell = {elevationText(stats.ascent), percentage(stats.ascent, trk.getTotalAscent()),
                speedText(stats.climbRate(stats.ascent))};
        break;
      case eColDescent:
        cell = {elevationText(stats.descent), percentage(stats.descent, trk.getTotalDescent()),
                speedText(stats.climbRate(stats.descent))};
        break;
      case eColTime:
        cell.text = timeText(stats.seconds);
        break;
      case eColSpeed:
        cell.text = speedText(stats.perSecond(stats.distance));
        break;
      default:
        break;
    }
    row.cells << cell;
  }
  row.extras = {{tr("From"), distanceText(qMin(pt1.distance, pt2.distance))},
                {tr("To"), distanceText(qMax(pt1.distance, pt2.distance))}};
  return row;
}

void CDetailsTrk::updateTools() {
  const bool isNormal = trk.getMode() == CGisItemTrk::eModeNormal;
  const bool canChange = !trk.isReadOnly() && isNormal;
  toolStyle->setEnabled(canChange);
  windowStyle->setEnabled(canChange);
  toolActivity->setEnabled(canChange);
  toolSetEnergyCycling->setEnabled(canChange && trk.getEnergyCycling().isValid());
  toolFilter->setEnabled(canChange);
  windowFilter->setEnabled(canChange);
  updateScenarioActions();
}

void CDetailsTrk::setMouseClickFocus(const CTrackData::trkpt_t* pt) {
  if (nullptr != pt) {
    treeTrackPoint->selectPoint(pt->idxTotal);
  }
}

void CDetailsTrk::slotNameChanged(const QString& name) {
  QTabWidget* tabWidget_ = dynamic_cast<QTabWidget*>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
  if (nullptr != tabWidget_) {
    int idx = tabWidget_->indexOf(this);
    if (idx != NOIDX) {
      const QString shownName = name.isEmpty() ? CGisItemTrk::noName : QString(name).replace('&', "&&");
      setObjectName(shownName);
      tabWidget_->setTabText(idx, shownName);
    }
  }
}

void CDetailsTrk::slotNameChangeFinished() {
  lineName->clearFocus();

  const QString& name = lineName->text();
  slotNameChanged(name);

  if (name != trk.getName()) {
    trk.setName(name);
    updateData();
  }
}

void CDetailsTrk::slotChangeReadOnlyMode(bool on) {
  trk.setReadOnlyMode(on);
  // as setReadOnlyMode() is a method of IGisItem it will bypass updateHistory() of the track
  // Therefore we have to call updateVisuals() explicitly.
  trk.updateVisuals(CGisItemTrk::eVisualProject, "CDetailsTrk::slotChangeReadOnlyMode()");
  updateData();
}

void CDetailsTrk::slotSetActivities() {
  const std::unique_ptr<QMenu> menu(CActivityTrk::getMenu(trk.getKey(), this));
  menu->exec(QCursor::pos());
}

void CDetailsTrk::slotShowHistory() {
  if (!listHistory->isVisible()) {
    // wide enough for the longest entry, also with a vertical scroll bar; never narrower than the user made it
    const qint32 width = listHistory->sizeHintForColumn(0) + 2 * listHistory->frameWidth() +
                         listHistory->verticalScrollBar()->sizeHint().width();
    listHistory->resize(qMax(listHistory->width(), qMin(width, screen()->availableGeometry().width())),
                        listHistory->height());
  }
  showToolWindow(listHistory);
}

void CDetailsTrk::slotArrange() {
  const CTrkScenario before = scenario;
  QHash<qint32, CPlotData::extent_t> xViews;
  for (const auto& [id, graph] : graphs) {
    xViews[id] = graph.widget->xView();
  }
  const QPointer<CTrkArrangeDialog> dlg = new CTrkArrangeDialog(trk, before, this);
  connect(dlg, &CTrkArrangeDialog::sigChanged, this, &CDetailsTrk::setScenario);
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }
  delete dlg;
  if (!isAccepted && (scenario != before)) {
    setScenario(before);
    for (const auto& [id, graph] : graphs) {
      graph.widget->setXView(xViews[id]);
    }
  }
}

void CDetailsTrk::slotSetEnergyCycling() {
  if (!trk.getEnergyCycling().isValid()) {
    return;
  }

  const QPointer<CEnergyCyclingDialog> dlg = new CEnergyCyclingDialog(trk.getEnergyCycling(), this);
  dlg->exec();
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }
  delete dlg;
  trk.updateVisuals(CGisItemTrk::eVisualDetails, "CDetailsTrk::slotSetEnergyCycling()");
}

QWidget* CDetailsTrk::widgetOf(CTrkScenario::Part part) const {
  switch (part) {
    case CTrkScenario::Part::eMap:
      return plotTrack;
    case CTrkScenario::Part::eSummary:
    case CTrkScenario::Part::eActivities:
    case CTrkScenario::Part::eComment:
    case CTrkScenario::Part::eSummaryComment:
    case CTrkScenario::Part::eSurface:
      return infoPanel->widget(part);
    case CTrkScenario::Part::ePointInfo:
      return frameTrackPointInfo;
    case CTrkScenario::Part::ePoints:
      return widgetTrackPoints;
    case CTrkScenario::Part::eGraph:
      break;
  }
  return nullptr;
}

CDetailsTrk::graph_t& CDetailsTrk::findOrCreateGraph(qint32 id) {
  const auto [it, isNew] = graphs.try_emplace(id);
  graph_t& graph = it->second;
  if (!isNew) {
    return graph;
  }

  const QString& name = QString("plotGraph%1").arg(id);

  graph.widget = new CPlotWidget(this);
  graph.widget->setObjectName(name);
  graph.widget->setStyle(CPlotStyle::normal(CMainWindow::self().getMapFont()));
  connect(graph.widget, &CPlotWidget::sigViewChanged, this, [this, &graph]() { linkXView(graph); });
  // the values at the focus in a box only while the mouse is over one of the graphs
  graph.widget->setValueBoxShown(false);
  connect(graph.widget, &CPlotWidget::sigMouseInside, this, [this](bool inside) {
    for (const auto& [id, other] : graphs) {
      other.widget->setValueBoxShown(inside);
    }
  });

  graph.controller = new CPlotController(trk, graph.widget, "CDetailsTrk_" + name, graph.widget);
  graph.controller->setClickMode(CPlotController::ClickMode::eRange);
  graph.controller->addTrackActions(true);
  graph.controller->setLockedByReadOnly(true);
  connect(graph.controller, &CPlotController::sigShowLabels, this, [this](bool on) {
    if (scenario.areLabelsShown() == on) {
      return;
    }
    scenario.setLabelsShown(on);
    for (const auto& [id, other] : graphs) {
      other.controller->setShowLabels(on);
    }
    updateScenarioActions();
  });
  QMenu* menu = graph.widget->getMenu();
  menu->addSeparator();
  QAction* actionGraph =
      menu->addAction(QIcon("://icons/TrkProfile.svgt"), tr("Graph..."), this, [this, id]() { editGraph(id); });
  actionGraph->setObjectName("actionGraphSetup");
  QAction* actionLimits =
      menu->addAction(QIcon("://icons/Limit.svgt"), tr("Limits..."), this, [this, &graph]() { editLimits(graph); });
  actionLimits->setObjectName("actionGraphLimits");
  connect(graph.widget, &CPlotWidget::sigMenuAboutToShow, actionLimits,
          [&graph, actionLimits]() { actionLimits->setEnabled(!graph.widget->getData().series().isEmpty()); });

  const CTrackData::trkpt_t *ptRange1 = nullptr, *ptRange2 = nullptr;
  trk.getMouseRange(ptRange1, ptRange2);
  graph.controller->setMouseRangeFocus(ptRange1, ptRange2);
  // a graph without values gets no setup, but has its hint to show
  graph.controller->updateData();
  return graph;
}

void CDetailsTrk::setScenario(const CTrkScenario& newScenario) {
  using Part = CTrkScenario::Part;
  const QMap<QString, CTrkScenario::limit_t> limitsBefore = scenario.limits();
  scenario = newScenario;
  const QList<CTrkScenario::part_t>& parts = scenario.parts();

  for (auto it = graphs.begin(); it != graphs.end();) {
    const bool isUsed = std::any_of(parts.cbegin(), parts.cend(), [it](const CTrkScenario::part_t& part) {
      return (part.type == Part::eGraph) && (part.graphId == it->first);
    });
    if (isUsed) {
      ++it;
    } else {
      // out of the map first: its controller may reset the range of the track, which comes back to all graphs in it
      const CPlotWidget* widget = it->second.widget;
      it = graphs.erase(it);
      delete widget;
    }
  }

  // a new one, as a grid layout never drops the rows and columns it once had
  const int spacing = layoutParts->spacing();
  delete layoutParts;
  layoutParts = new QGridLayout();
  layoutParts->setSpacing(spacing);
  verticalLayout_8->addLayout(layoutParts);
  for (qint32 row = 0; row < scenario.rows(); row++) {
    layoutParts->setRowStretch(row, scenario.rowStretch()[row]);
  }
  for (qint32 column = 0; column < scenario.columns(); column++) {
    layoutParts->setColumnStretch(column, scenario.columnStretch()[column]);
  }

  for (const CTrkScenario::part_t& part : parts) {
    QWidget* widget = widgetOf(part.type);
    if (part.type == Part::eGraph) {
      graph_t& graph = findOrCreateGraph(part.graphId);
      if (!graph.controller.isNull() && (graph.controller->getSetup() != part.setup)) {
        showGraphSetup(graph, part.setup);
      }
      if (!graph.controller.isNull()) {
        graph.controller->setShowLabels(scenario.areLabelsShown());
      }
      widget = graph.widget;
    }
    // the stretches alone decide the size
    widget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    widget->setMinimumSize(0, 0);
    layoutParts->addWidget(widget, part.cells.y(), part.cells.x(), part.cells.height(), part.cells.width());
    widget->show();
  }
  const QList<Part>& unused = scenario.unusedParts();
  for (const Part part : unused) {
    widgetOf(part)->hide();
  }
  treeTrackPoint->setColumns(scenario.pointColumns());
  widgetReadout->setVisible(scenario.isReadoutShown());
  updateHoverText();
  updateScenarioActions();
  if (scenario.limits() != limitsBefore) {
    trk.updateGraphs();
  }
}

void CDetailsTrk::setScenarioLimit(const QString& key, const CTrkScenario::limit_t& limit) {
  scenario.setLimit(key, limit);
  updateScenarioActions();
}

void CDetailsTrk::setupScenarioMenu() {
  QMenu* menu = new QMenu(this);
  const auto add = [this, menu](const QString& name, const QString& icon, const QString& text, auto slot) {
    QAction* action = menu->addAction(QIcon(icon), text, this, slot);
    action->setObjectName(name);
    return action;
  };
  actionArrange = add("actionArrange", "://icons/Scenario.svgt", tr("Arrange..."), &CDetailsTrk::slotArrange);
  menu->addSeparator();
  actionSaveScenario = add("actionSaveScenario", "://icons/Save.svgt", tr("Save"), &CDetailsTrk::slotSaveScenario);
  add("actionSaveScenarioAs", "://icons/SaveGISAs.svgt", tr("Save as..."), &CDetailsTrk::slotSaveScenarioAs);
  actionRenameScenario =
      add("actionRenameScenario", "://icons/EditText.svgt", tr("Rename..."), &CDetailsTrk::slotRenameScenario);
  actionDeleteScenario =
      add("actionDeleteScenario", "://icons/DeleteOne.svgt", tr("Delete..."), &CDetailsTrk::slotDeleteScenario);
  actionResetScenario =
      add("actionResetScenario", "://icons/Reset.svgt", tr("Reset..."), &CDetailsTrk::slotResetScenario);
  toolScenario->setMenu(menu);
}

void CDetailsTrk::loadScenario(const QString& id) {
  const CTrkScenarioStore::entry_t& entry = CTrkScenarioStore::self().get(id);
  shownScenarioId = entry.id;
  scenarioStored = entry.scenario;
  fillScenarioCombo();
  setScenario(scenarioStored);
}

void CDetailsTrk::selectScenario(const QString& id) {
  trk.setScenarioId(id);
  loadScenario(id);
}

void CDetailsTrk::fillScenarioCombo() {
  comboScenario->clear();
  const QList<CTrkScenarioStore::entry_t>& entries = CTrkScenarioStore::self().list();
  for (const CTrkScenarioStore::entry_t& entry : entries) {
    comboScenario->addItem(entry.name, entry.id);
  }
  fitScenarioWidth();
  comboScenario->setCurrentIndex(comboScenario->findData(shownScenarioId));
  updateScenarioActions();
}

void CDetailsTrk::fitScenarioWidth() {
  const QFontMetrics& metrics = comboScenario->fontMetrics();
  qint32 width = 0;
  for (const CTrkScenarioStore::entry_t& entry : CTrkScenarioStore::self().list()) {
    width = qMax(width, metrics.horizontalAdvance(entry.name + kScenarioMark));
  }
  // the combo box counts in this character
  const qint32 widthChar = metrics.horizontalAdvance('X');
  comboScenario->setMinimumContentsLength(qMin((width + widthChar - 1) / widthChar, kMaxScenarioChars));
}

void CDetailsTrk::updateScenarioActions() {
  const CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const bool isStandard = shownScenarioId == CTrkScenarioStore::kStandard;
  const bool isChanged = hasUnsavedChanges();
  isScenarioGone = isScenarioGone && isChanged;
  const QString& name = scenarios.get(shownScenarioId).name;
  comboScenario->setItemText(comboScenario->currentIndex(), isChanged ? name + kScenarioMark : name);
  actionSaveScenario->setEnabled(isChanged);
  // a marked range would be lost with the graph it was started in
  const bool canShowOther = trk.getMode() == CGisItemTrk::eModeNormal;
  comboScenario->setEnabled(canShowOther);
  actionArrange->setEnabled(canShowOther);
  actionDeleteScenario->setEnabled(canShowOther);
  actionRenameScenario->setVisible(!isStandard);
  actionDeleteScenario->setVisible(!isStandard);
  actionResetScenario->setVisible(isStandard);
  actionResetScenario->setEnabled(canShowOther && (isChanged || scenarios.isStandardChanged()));
}

void CDetailsTrk::slotSelectScenario(int idx) {
  const QString& id = comboScenario->itemData(idx).toString();
  if (id == shownScenarioId) {
    return;
  }
  // show the present one while asking
  comboScenario->setCurrentIndex(comboScenario->findData(shownScenarioId));
  if (askUnsavedScenario()) {
    selectScenario(id);
  }
}

void CDetailsTrk::slotScenariosChanged() {
  const bool isChanged = hasUnsavedChanges();
  // without unsaved changes show the track's scenario, its file can have been missing before
  const CTrkScenarioStore::entry_t& entry =
      CTrkScenarioStore::self().get(isChanged ? shownScenarioId : trk.getScenarioId());
  const bool isOther = entry.scenario != scenarioStored;
  // "Standard" if it was deleted
  isScenarioGone = isScenarioGone || (entry.id != shownScenarioId);
  shownScenarioId = entry.id;
  scenarioStored = entry.scenario;
  fillScenarioCombo();
  // unsaved changes stay
  if (isOther && !isChanged) {
    setScenario(scenarioStored);
  }
}

// The track can go away while a dialog is open, and this and the dialog with it: no dialog on the stack.

bool CDetailsTrk::askScenarioFolder() {
  if (!CTrkScenarioStore::folder().isEmpty()) {
    return true;
  }
  const QPointer<QFileDialog> dlg =
      new QFileDialog(this, tr("Select the folder for your scenarios..."), QDir::homePath());
  dlg->setFileMode(QFileDialog::Directory);
  dlg->setOption(QFileDialog::ShowDirsOnly);
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    return false;
  }
  const QString& path = dlg->selectedFiles().value(0);
  delete dlg;
  if (!isAccepted || path.isEmpty()) {
    return false;
  }
  CTrkScenarioStore::self().setFolder(path);
  return true;
}

QString CDetailsTrk::askScenarioName(const QString& title, const QString& name) {
  const QPointer<QInputDialog> dlg = new QInputDialog(this);
  dlg->setWindowTitle(title);
  dlg->setLabelText(tr("Enter a name for the scenario."));
  dlg->setTextValue(name);
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    return {};
  }
  const QString& text = dlg->textValue().trimmed();
  delete dlg;
  return isAccepted ? text : QString();
}

bool CDetailsTrk::askYesNo(const QString& title, const QString& text) {
  const QPointer<QMessageBox> dlg =
      new QMessageBox(QMessageBox::Question, title, text, QMessageBox::Yes | QMessageBox::No, this);
  dlg->setDefaultButton(QMessageBox::No);
  const bool isYes = dlg->exec() == QMessageBox::Yes;
  if (dlg.isNull()) {
    return false;
  }
  delete dlg;
  return isYes;
}

bool CDetailsTrk::askReplaceScenario(const QString& id) {
  return askYesNo(tr("Save scenario..."),
                  tr("\"%1\" exists already. Do you want to replace it?").arg(CTrkScenarioStore::self().get(id).name));
}

void CDetailsTrk::showScenarioMessage(const QString& title, const QString& text) {
  QMessageBox* dlg = new QMessageBox(QMessageBox::Warning, title, text, QMessageBox::Ok, this);
  dlg->setAttribute(Qt::WA_DeleteOnClose);
  dlg->exec();
}

void CDetailsTrk::showScenarioFolderError(const QString& text) {
  showScenarioMessage(tr("Scenario..."), text + " " +
                                             tr("Please check if you can write to this folder:\n%1")
                                                 .arg(QDir::toNativeSeparators(CTrkScenarioStore::folder())));
}

bool CDetailsTrk::askUnsavedScenario() {
  if (!hasUnsavedChanges()) {
    return true;
  }
  const QString& name = CTrkScenarioStore::self().get(shownScenarioId).name;
  const QPointer<QMessageBox> dlg =
      new QMessageBox(QMessageBox::Question, tr("Scenario..."),
                      tr("The scenario \"%1\" of the track \"%2\" has unsaved changes. Do you want to save them?")
                          .arg(name, trk.getName()),
                      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
  dlg->setDefaultButton(QMessageBox::Cancel);
  const int answer = dlg->exec();
  if (dlg.isNull()) {
    return false;
  }
  delete dlg;
  return (answer == QMessageBox::Discard) || ((answer == QMessageBox::Save) && saveScenario());
}

bool CDetailsTrk::saveScenario() {
  if (isScenarioGone) {
    // the changes were not made to "Standard"
    return saveScenarioAs();
  }
  const bool isNewFolder = CTrkScenarioStore::folder().isEmpty();
  if (!askScenarioFolder()) {
    return false;
  }
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  // it can be the folder of another computer
  if (isNewFolder && scenarios.hasFile(shownScenarioId) && !askReplaceScenario(shownScenarioId)) {
    return false;
  }
  if (!scenarios.save(shownScenarioId, scenario)) {
    showScenarioFolderError(tr("The scenario could not be saved."));
    return false;
  }
  return true;
}

void CDetailsTrk::slotSaveScenario() { saveScenario(); }

void CDetailsTrk::slotSaveScenarioAs() { saveScenarioAs(); }

bool CDetailsTrk::saveScenarioAs() {
  // a new folder can have another "Standard", which would be shown then
  const CTrkScenario current = scenario;
  if (!askScenarioFolder()) {
    return false;
  }
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QString& title = tr("Save scenario...");
  const bool isStandard = shownScenarioId == CTrkScenarioStore::kStandard;
  const QString& name = askScenarioName(title, isStandard ? QString() : scenarios.get(shownScenarioId).name);
  if (name.isEmpty()) {
    return false;
  }

  QString id = scenarios.idOf(name);
  if (id == CTrkScenarioStore::kStandard) {
    showScenarioMessage(title, tr("\"%1\" exists already. Please enter another name.").arg(name));
    return false;
  }
  bool isSaved = false;
  if (id.isEmpty()) {
    id = scenarios.saveAs(name, current);
    isSaved = !id.isEmpty();
  } else {
    if (!askReplaceScenario(id)) {
      return false;
    }
    isSaved = scenarios.save(id, current);
  }
  if (!isSaved) {
    showScenarioFolderError(tr("The scenario could not be saved."));
    return false;
  }
  selectScenario(id);
  return true;
}

void CDetailsTrk::slotRenameScenario() {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  const QString& title = tr("Rename scenario...");
  const QString oldName = scenarios.get(shownScenarioId).name;
  const QString& name = askScenarioName(title, oldName);
  if (name.isEmpty() || (name == oldName)) {
    return;
  }
  const QString& idSameName = scenarios.idOf(name);
  if (!idSameName.isEmpty() && (idSameName != shownScenarioId)) {
    showScenarioMessage(title, tr("\"%1\" exists already. Please enter another name.").arg(name));
  } else if (!scenarios.rename(shownScenarioId, name)) {
    showScenarioFolderError(tr("The scenario could not be changed."));
  }
}

void CDetailsTrk::slotDeleteScenario() {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  if (!askYesNo(tr("Delete scenario..."),
                tr("Do you want to delete \"%1\"? Tracks with this scenario will show \"%2\".")
                    .arg(scenarios.get(shownScenarioId).name, scenarios.get(CTrkScenarioStore::kStandard).name))) {
    return;
  }
  if (scenarios.remove(shownScenarioId)) {
    selectScenario(CTrkScenarioStore::kStandard);
  } else {
    showScenarioFolderError(tr("The scenario could not be changed."));
  }
}

void CDetailsTrk::slotResetScenario() {
  CTrkScenarioStore& scenarios = CTrkScenarioStore::self();
  if (!askYesNo(tr("Reset scenario..."),
                tr("Do you want to reset \"%1\" to its default?").arg(scenarios.get(shownScenarioId).name))) {
    return;
  }
  if (scenarios.resetStandard()) {
    loadScenario(CTrkScenarioStore::kStandard);
  } else {
    showScenarioFolderError(tr("The scenario could not be changed."));
  }
}

void CDetailsTrk::showGraphSetup(graph_t& graph, const CPlotSetup& setup) {
  graph.controller->setSetup(setup, true);
  adoptXView(graph);
}

void CDetailsTrk::editGraph(qint32 id) {
  graph_t& graph = graphs.at(id);
  const CPlotSetup before = graph.controller->getSetup();
  const CPlotData::extent_t viewBefore = graph.widget->xView();
  const QPointer<CPlotSetupDialog> dlg = new CPlotSetupDialog(trk, before, this);
  connect(dlg, &CPlotSetupDialog::sigChanged, this,
          [this, &graph](const CPlotSetup& setup) { showGraphSetup(graph, setup); });
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }

  const CPlotSetup after = dlg->getSetup();
  delete dlg;
  if (isAccepted) {
    scenario.setGraphSetup(id, after);
    updateScenarioActions();
  } else if (after != before) {
    showGraphSetup(graph, before);
    graph.widget->setXView(viewBefore);
  }
}

void CDetailsTrk::editLimits(const graph_t& graph) {
  QStringList keys;
  for (const CPlotData::series_t& series : graph.widget->getData().series()) {
    keys << series.limitKey;
  }
  keys.removeDuplicates();
  // on the heap: if the track goes away meanwhile, it takes the dialog along
  CPlotLimitsDialog* dlg = new CPlotLimitsDialog(trk, keys, this);
  dlg->setAttribute(Qt::WA_DeleteOnClose);
  dlg->exec();
}

void CDetailsTrk::adoptXView(const graph_t& graph) {
  for (const auto& [id, other] : graphs) {
    if ((&other != &graph) && other.widget->getData().xExtent().isValid() &&
        (other.widget->getData().xKind == graph.widget->getData().xKind)) {
      linkXView(other);
      return;
    }
  }
}

void CDetailsTrk::linkXView(const graph_t& source) {
  if (linkingXView) {
    return;
  }

  const CPlotData& data = source.widget->getData();
  CPlotData::extent_t view = source.widget->xView();
  const CPlotData::extent_t extent = data.xExtent();
  if ((view.min == extent.min) && (view.max == extent.max)) {
    // a graph showing all of its x shows all of the others' too, though their extents may differ
    view = {std::numeric_limits<qreal>::lowest(), std::numeric_limits<qreal>::max()};
  }

  linkingXView = true;
  for (const auto& [id, graph] : graphs) {
    if ((&graph != &source) && (graph.widget->getData().xKind == data.xKind)) {
      graph.widget->setXView(view);
    }
  }
  linkingXView = false;
}

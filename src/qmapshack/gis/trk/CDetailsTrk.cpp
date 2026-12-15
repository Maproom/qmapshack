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

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/trk/CEnergyCyclingDialog.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/filter/CFilterChangeStartPoint.h"
#include "gis/trk/filter/CFilterDelete.h"
#include "gis/trk/filter/CFilterDeleteExtension.h"
#include "gis/trk/filter/CFilterDouglasPeuker.h"
#include "gis/trk/filter/CFilterInterpolateElevation.h"
#include "gis/trk/filter/CFilterInvalid.h"
#include "gis/trk/filter/CFilterLoopsCut.h"
#include "gis/trk/filter/CFilterMedian.h"
#include "gis/trk/filter/CFilterNewDate.h"
#include "gis/trk/filter/CFilterObscureDate.h"
#include "gis/trk/filter/CFilterOffsetElevation.h"
#include "gis/trk/filter/CFilterReplaceElevation.h"
#include "gis/trk/filter/CFilterReset.h"
#include "gis/trk/filter/CFilterSpeed.h"
#include "gis/trk/filter/CFilterSplitSegment.h"
#include "gis/trk/filter/CFilterSplitTrack.h"
#include "gis/trk/filter/CFilterSubPt2Pt.h"
#include "gis/trk/filter/CFilterTerrainSlope.h"
#include "gis/trk/filter/CFilterZeroSpeedDriftCleaner.h"
#include "gis/trk/surface/CSurface.h"
#include "helpers/CLinksDialog.h"
#include "helpers/CSettings.h"
#include "helpers/Signals.h"
#include "plot/CPlotController.h"
#include "plot/CPlotLimitsDialog.h"
#include "plot/CPlotSetupDialog.h"
#include "plot/CPlotWidget.h"
#include "svgticon/CSvgtIcon.h"
#include "theme/CUiTheme.h"
#include "units/IUnit.h"
#include "widgets/CTextEditWidget.h"

/** Width of a graph's name in the tab "Graphs", in characters; a longer one is cut */
static constexpr qint32 kWidthGraphName = 30;

/** @brief Add a group header to the filter selection: it names the group and cannot be selected. */
static void addFilterGroup(QComboBox* combo, const QString& text, const QString& icon) {
  combo->addItem(QIcon(icon), text);
  QStandardItem* item = qobject_cast<QStandardItemModel*>(combo->model())->item(combo->count() - 1);
  item->setFlags(Qt::NoItemFlags);
  QFont font = item->font();
  font.setBold(true);
  item->setFont(font);
}

/** @brief Add a filter to the selection; the entry stores the index of the filter's page in the layout. */
template <typename filter>
static void addFilter(QComboBox* combo, QLayout* layout, CGisItemTrk& trk, const QString& name, const QString& icon) {
  layout->addWidget(new filter(trk, layout->parentWidget()));
  combo->addItem(QIcon(icon), name, layout->count() - 1);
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
  if (!pt.extensions.contains(key)) {
    return "";
  }
  const CKnownExtension& ext = CKnownExtension::get(key);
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
  QPixmap icon(14, 14);
  const int N = IGisItem::getColorMap().count();
  for (int i = 0; i < N; ++i) {
    const IGisItem::color_t& color = IGisItem::getColorMap()[i];
    icon.fill(color.color);
    comboColor->addItem(icon, color.label, color.color);
  }

  labelHelpTrackPointInfo->setText(
      tr("<b>Track Point Information</b><br/>"
         "Add a short description to a track point: right click on it in the graphs, "
         "or left click on it on the map. Points with a description get numbered bullets along the track. "
         "Waypoints of the project close to the track are listed as well."));

  widgetColorLayout->setAlignment(Qt::AlignTop);

  widgetColorActivity->setTrack(&trk);

  connect(treeTrackPointInfo, &CTableTrkInfo::sigHasTrkPtInfo, this, &CDetailsTrk::slotHasTrkPtInfo);
  treeTrackPoint->enableColumnSelection();
  treeTrackPoint->setTrack(&trk);

  // a tool bar moves the buttons that do not fit into a menu, it does not widen the panel
  QToolBar* toolBarPoints = new QToolBar(this);
  QActionGroup* actionGroupPoints = new QActionGroup(toolBarPoints);
  auto addPointFilter = [&](const QString& name, CTableTrk::filter_e filter) {
    QAction* action = actionGroupPoints->addAction(name);
    action->setCheckable(true);
    action->setChecked(filter == CTableTrk::eFilterAll);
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

  graphs[0].checkShow = checkGraph1;
  graphs[1].checkShow = checkGraph2;
  graphs[2].checkShow = checkGraph3;

  const CTrackData::trkpt_t *ptRange1 = nullptr, *ptRange2 = nullptr;
  trk.getMouseRange(ptRange1, ptRange2);
  const QFont& font = CMainWindow::self().getMapFont();
  for (qsizetype i = 0; i < qsizetype(graphs.size()); i++) {
    graph_t& graph = graphs[i];
    graph.number = i + 1;
    const QString& name = QString("plotGraph%1").arg(graph.number);

    graph.widget = new CPlotWidget(framePlot);
    graph.widget->setObjectName(name);
    graph.widget->setStyle(CPlotStyle::normal(font));
    graph.widget->setMinimumSize(QSize(0, 100));
    graph.widget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding);
    framePlot->layout()->addWidget(graph.widget);
    connect(graph.widget, &CPlotWidget::sigViewChanged, this, [this, &graph]() { linkXView(graph); });

    graph.controller = new CPlotController(trk, graph.widget, "CDetailsTrk_" + name, graph.widget);
    graph.controller->setClickMode(CPlotController::ClickMode::eRange);
    graph.controller->addTrackActions(true);
    connect(graph.controller, &CPlotController::sigShowLabels, this, [this](bool on) {
      for (const graph_t& other : graphs) {
        other.controller->setShowLabels(on);
      }
    });
    QMenu* menu = graph.widget->getMenu();
    menu->addSeparator();
    QAction* actionGraph = menu->addAction(QIcon("://icons/TrkProfile.svgt"), tr("Graph..."), this,
                                           [this, &graph]() { editGraph(graph); });
    actionGraph->setObjectName("actionGraphSetup");
    QAction* actionLimits =
        menu->addAction(QIcon("://icons/Limit.svgt"), tr("Limits..."), this, [this, &graph]() { editLimits(graph); });
    actionLimits->setObjectName("actionGraphLimits");
    connect(graph.widget, &CPlotWidget::sigMenuAboutToShow, actionLimits,
            [&graph, actionLimits]() { actionLimits->setEnabled(!graph.widget->getData().series().isEmpty()); });
    graph.controller->setMouseRangeFocus(ptRange1, ptRange2);
  }

  if (trk.isOnDevice()) {
    toolReadOnly->setDisabled(true);
  }

  SETTINGS;
  cfg.beginGroup("TrackDetails");
  for (const graph_t& graph : graphs) {
    graph.checkShow->setChecked(cfg.value(QString("showGraph%1").arg(graph.number), true).toBool());
  }
  splitter1->restoreState(cfg.value("splitterSizes1").toByteArray());
  splitter2->restoreState(cfg.value("splitterSizes2").toByteArray());
  splitter3->restoreState(cfg.value("splitterSizes3").toByteArray());
  restoreVisibleTab(cfg.value("visibleTabName"), cfg.value("visibleTab"));
  cfg.endGroup();

  for (const graph_t& graph : graphs) {
    connect(graph.checkShow, &QCheckBox::clicked, this, &CDetailsTrk::slotShowPlots);
  }

  connect(toolReadOnly, &QToolButton::toggled, this, &CDetailsTrk::slotChangeReadOnlyMode);
  connect(textCmtDesc, &QTextBrowser::anchorClicked, this, &CDetailsTrk::slotLinkActivated);

  connect(pushSetActivities, &QPushButton::clicked, this, &CDetailsTrk::slotSetActivities);
  connect(widgetSurface, &CSurfaceWidget::sigSetup, &CMainWindow::self(), &CMainWindow::slotCreateSurfaceDatabase);
  connect(toolSetEnergyCycling, &QPushButton::clicked, this, &CDetailsTrk::slotSetEnergyCycling);

  connect(lineName, &QLineEdit::textEdited, this, &CDetailsTrk::slotNameChanged);
  connect(lineName, &QLineEdit::editingFinished, this, &CDetailsTrk::slotNameChangeFinished);

  connect(spinLineWidth, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this,
          &CDetailsTrk::slotLineWidth);
  connect(checkWithArrows, &QCheckBox::toggled, this, &CDetailsTrk::slotWithArrows);

  setupStyleLimits();

  for (QComboBox* combo : {comboLineWidthMode, comboArrowsMode}) {
    combo->addItem(tr("This track"), QVariant::fromValue(CValue::eModeUser));
    combo->addItem(tr("All tracks"), QVariant::fromValue(CValue::eModeSys));
  }
  connect(comboLineWidthMode, &QComboBox::activated, this, &CDetailsTrk::slotLineWidthMode);
  connect(comboArrowsMode, &QComboBox::activated, this, &CDetailsTrk::slotWithArrowsMode);

  connect(listHistory, &CHistoryListWidget::sigChanged, this, &CDetailsTrk::updateData);

  connect(comboColor, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
          &CDetailsTrk::slotColorChanged);
  connect(comboColorSource, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
          &CDetailsTrk::slotColorSourceChanged);

  const std::array<CPlotSetup, 3> setupsDefault = {
      CPlotController::profileSetup(), CPlotSetup{{{CKnownExtension::internalSpeedDist}}, CPlotAxis::Kind::eLinear},
      CPlotSetup{{{CKnownExtension::internalProgress}}, CPlotAxis::Kind::eTime}};
  for (graph_t& graph : graphs) {
    const QStringList& stored = cfg.value(QString("TrackDetails/graph%1").arg(graph.number)).toStringList();
    setGraphSetup(graph, CPlotSetup::fromStringList(stored).value_or(setupsDefault[graph.number - 1]));
  }

  addFilterGroup(comboFilter, tr("Reduce visible track points"), "://icons/PointHide.svgt");
  addFilter<CFilterDouglasPeuker>(comboFilter, layoutFilter, trk, tr("Hide Points (Douglas Peuker)"),
                                  "://icons/PointHide.svgt");
  addFilter<CFilterZeroSpeedDriftCleaner>(comboFilter, layoutFilter, trk, tr("Hide Zero Speed Drift"),
                                          "://icons/FilterZeroSpeedDriftCleaner.svgt");
  addFilter<CFilterInvalid>(comboFilter, layoutFilter, trk, tr("Hide Invalid Points"), "://icons/PointHide.svgt");
  addFilter<CFilterReset>(comboFilter, layoutFilter, trk, tr("Reset Hidden Track Points"), "://icons/PointHide.svgt");
  addFilter<CFilterDelete>(comboFilter, layoutFilter, trk, tr("Remove Track Points"), "://icons/PointHide.svgt");

  addFilterGroup(comboFilter, tr("Change elevation of track points"), "://icons/SetEle.svgt");
  addFilter<CFilterMedian>(comboFilter, layoutFilter, trk, tr("Smooth Profile (Median Method)"),
                           "://icons/SetEle.svgt");
  addFilter<CFilterInterpolateElevation>(comboFilter, layoutFilter, trk, tr("Interpolate Elevation Data"),
                                         "://icons/SetEle.svgt");
  addFilter<CFilterReplaceElevation>(comboFilter, layoutFilter, trk, tr("Replace Elevation Data"),
                                     "://icons/SetEle.svgt");
  addFilter<CFilterOffsetElevation>(comboFilter, layoutFilter, trk, tr("Offset Elevation"), "://icons/SetEle.svgt");

  addFilterGroup(comboFilter, tr("Change timestamp of track points"), "://icons/Time.svgt");
  addFilter<CFilterNewDate>(comboFilter, layoutFilter, trk, tr("Change Time"), "://icons/Time.svgt");
  addFilter<CFilterObscureDate>(comboFilter, layoutFilter, trk, tr("Obscure Timestamps"), "://icons/Time.svgt");
  addFilter<CFilterSpeed>(comboFilter, layoutFilter, trk, tr("Change Speed"), "://icons/Time.svgt");

  addFilterGroup(comboFilter, tr("Miscellaneous"), "://icons/CSrcUnknown.svgt");
  addFilter<CFilterDeleteExtension>(comboFilter, layoutFilter, trk, tr("Remove Extension from all Track Points"),
                                    "://icons/FilterModifyExtension.svgt");
  addFilter<CFilterSplitSegment>(comboFilter, layoutFilter, trk, tr("Split Segments into Tracks"),
                                 "://icons/TrkCut.svgt");
  addFilter<CFilterSubPt2Pt>(comboFilter, layoutFilter, trk, tr("Convert track subpoints to points"),
                             "://icons/FilterSubPt2Pt.svgt");
  addFilter<CFilterTerrainSlope>(comboFilter, layoutFilter, trk, tr("Calculate Terrain Slope"),
                                 "://icons/CSrcSlope.svgt");
  addFilter<CFilterChangeStartPoint>(comboFilter, layoutFilter, trk, tr("Change Start Point"),
                                     "://icons/FilterChangeStartPoint.svgt");
  addFilter<CFilterLoopsCut>(comboFilter, layoutFilter, trk, tr("Cut Loops"), "://icons/FilterLoopsCut.svgt");
  addFilter<CFilterSplitTrack>(comboFilter, layoutFilter, trk, tr("Split Track"), "://icons/FilterSplitTrack.svgt");

  connect(comboFilter, &QComboBox::currentIndexChanged, this, &CDetailsTrk::slotFilterSelected);
  // Entry 0 is the first group's header.
  comboFilter->setCurrentIndex(1);

  slotShowPlots();
}

void CDetailsTrk::slotFilterSelected(int index) {
  const int page = comboFilter->itemData(index).toInt();
  // Not a QStackedWidget: its height for a width is the largest of all pages. A layout skips hidden widgets.
  for (int i = 0; i < layoutFilter->count(); i++) {
    layoutFilter->itemAt(i)->widget()->setVisible(i == page);
  }
}

void CDetailsTrk::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);

  // rebuilds the comment browser, the getInfo() markup in labelInfo and the themed tooltip, none
  // of which can be repaired from the content they already hold
  if (CUiTheme::isPaletteChange(e)) {
    updateData();
  }
}

CDetailsTrk::~CDetailsTrk() {
  SETTINGS;
  cfg.beginGroup("TrackDetails");
  for (const graph_t& graph : graphs) {
    cfg.setValue(QString("showGraph%1").arg(graph.number), graph.checkShow->isChecked());
  }
  cfg.setValue("splitterSizes1", splitter1->saveState());
  cfg.setValue("splitterSizes2", splitter2->saveState());
  cfg.setValue("splitterSizes3", splitter3->saveState());
  // by name, so adding a tab does not shift it
  cfg.setValue("visibleTabName", tabWidget->currentWidget()->objectName());
  cfg.endGroup();

  // Note: Maybe we have a race condition here.
  // Usually the QPointer to "dlgDetails" should be cleared if the object is destroyed.
  trk.clearDlgDetails();
}

void CDetailsTrk::slotHasTrkPtInfo(bool yes) {
  scrollHelpTrackPointInfo->setVisible(!yes);
  treeTrackPointInfo->setVisible(yes);
}

void CDetailsTrk::slotSetLimitModeStyle() {
  trk.getColorLimit().setMode(comboLimitStyle->currentData().value<CLimit::mode_e>());
  trk.updateVisuals(CGisItemTrk::eVisualColorLegend | CGisItemTrk::eVisualDetails,
                    "CDetailsTrk::slotSetLimitModeStyle()");
}

void CDetailsTrk::setupStyleLimits() {
  connect(radioColorSolid, &QRadioButton::clicked, this, [this]() { trk.setColorizeSource(QString()); });
  connect(radioColorActivity, &QRadioButton::clicked, this, [this]() { trk.setColorizeSource("activity"); });
  connect(radioColorValue, &QRadioButton::clicked, this,
          [this]() { trk.setColorizeSource(comboColorSource->currentData().toString()); });

  CPlotLimitsDialog::fillModes(comboLimitStyle, tr("Automatic (track's range)"));
  connect(comboLimitStyle, &QComboBox::activated, this, &CDetailsTrk::slotSetLimitModeStyle);
  setTabOrder(comboLimitStyle, spinLimitHigh);
  setTabOrder(spinLimitHigh, spinLimitLow);

  connect(spinLimitHigh, &CDoubleSpinBox::valueChangedByStep, this, &CDetailsTrk::slotColorLimitHighChanged);
  connect(spinLimitHigh, &CDoubleSpinBox::editingFinished, this, &CDetailsTrk::slotColorLimitHighChanged);
  connect(spinLimitLow, &CDoubleSpinBox::valueChangedByStep, this, &CDetailsTrk::slotColorLimitLowChanged);
  connect(spinLimitLow, &CDoubleSpinBox::editingFinished, this, &CDetailsTrk::slotColorLimitLowChanged);
}

void CDetailsTrk::updateData() {
  if (originator) {
    return;
  }
  CCanvasCursorLock cursorLock(Qt::WaitCursor, __func__);
  originator = true;

  bool isReadOnly = trk.isReadOnly();
  bool isNogo = trk.isNogo();

  treeTrackPointInfo->updateData();

  tabWidget->widget(eTabFilter)->setEnabled(!isReadOnly);

  labelInfo->setText(trk.getInfo(IGisItem::eFeatureNone));
  widgetSurface->setData(trk.getSurface());
  setupReadout();
  comboColor->setCurrentIndex(trk.getColorIdx());
  toolReadOnly->setChecked(isReadOnly);
  labelNogo->setVisible(isNogo);

  lineName->setText(trk.getName());
  lineName->setReadOnly(isReadOnly);

  textCmtDesc->document()->clear();
  textCmtDesc->append(IGisItem::createText(isReadOnly, trk.getComment(), trk.getDescription(), trk.getLinks()));
  textCmtDesc->moveCursor(QTextCursor::Start);
  textCmtDesc->ensureCursorVisible();

  QString str;
  trk.getActivities().printSummary(str);
  labelActivityInfo->setText(str);

  bool hasActivity = !trk.getActivities().getAllActivities().isEmpty();
  helpBlockActivity->setVisible(!hasActivity);
  labelActivityInfo->setVisible(hasActivity);
  pushSetActivities->setEnabled(!isReadOnly);

  plotTrack->setTrack(&trk);
  listHistory->setupHistory(trk);

  QTabWidget* tabWidget_ = dynamic_cast<QTabWidget*>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
  if (nullptr != tabWidget_) {
    int idx = tabWidget_->indexOf(this);
    if (idx != NOIDX) {
      setObjectName(trk.getName());
      tabWidget_->setTabText(idx, trk.getName());
    }
  }

  for (const graph_t& graph : graphs) {
    if (!graph.controller.isNull()) {
      graph.controller->updateData();
    }
  }

  X______________BlockAllSignals______________X(this);

  spinLineWidth->setValue(trk.lineScale.val().toDouble());
  comboLineWidthMode->setCurrentIndex(comboLineWidthMode->findData(QVariant::fromValue(trk.lineScale.getMode())));

  checkWithArrows->setEnabled(!isNogo);
  checkWithArrows->setChecked(!isNogo && trk.showArrows.val().toBool());
  comboArrowsMode->setEnabled(!isNogo);
  comboArrowsMode->setCurrentIndex(comboArrowsMode->findData(QVariant::fromValue(trk.showArrows.getMode())));

  // the value selected last stays selected if the track is colored by something else
  QString value = comboColorSource->currentData().toString();
  comboColorSource->clear();
  const QList<QString>& keys = trk.getExistingDataSources();
  for (const QString& key : keys) {
    const CKnownExtension& ext = CKnownExtension::get(key);
    QIcon icon(ext.icon);
    comboColorSource->addItem(icon, ext.known ? ext.nameLongText : key, key);
  }

  QString source = trk.getColorizeSource();
  const bool enabledActivity = source == "activity";
  if (!source.isEmpty() && !enabledActivity) {
    if (keys.contains(source)) {
      value = source;
    } else {
      trk.setColorizeSource(QString());
      source.clear();
    }
  }
  comboColorSource->setCurrentIndex(qMax(0, comboColorSource->findData(value)));

  const CKnownExtension extColor = CKnownExtension::get(source);
  const bool enabledSolid = source.isEmpty();
  const bool enabledValue = !enabledSolid && !enabledActivity;
  const bool enabledColorize = enabledValue && !extColor.isCategorical();

  radioColorSolid->setChecked(enabledSolid);
  radioColorActivity->setChecked(enabledActivity);
  radioColorValue->setChecked(enabledValue);
  radioColorValue->setEnabled(!keys.isEmpty());

  labelColorSource->setVisible(enabledValue);
  comboColorSource->setVisible(enabledValue);
  labelColor->setVisible(!enabledValue);
  comboColor->setVisible(enabledSolid);
  widgetColorLabel->setVisible(enabledValue);
  widgetColorLabel->setEnabled(enabledValue);
  widgetColorLabel->setCategories(extColor.categories);

  // another colorize source has other limits
  disconnect(connectionColorLimit);
  connectionColorLimit = connect(&trk.getColorLimit(), &CLimit::sigChanged, this, [this]() {
    spinLimitLow->setValue(trk.getColorizeLimitLow());
    spinLimitHigh->setValue(trk.getColorizeLimitHigh());
  });

  const CLimit::mode_e limitMode = trk.getColorLimit().getMode();
  labelLimitStyle->setVisible(enabledColorize);
  comboLimitStyle->setVisible(enabledColorize);
  comboLimitStyle->setCurrentIndex(comboLimitStyle->findData(QVariant::fromValue(limitMode)));
  spinLimitLow->setVisible(enabledColorize);
  spinLimitLow->setEnabled(limitMode != CLimit::eModeAuto);
  spinLimitHigh->setVisible(enabledColorize);
  spinLimitHigh->setEnabled(limitMode != CLimit::eModeAuto);

  if (enabledColorize) {
    const CKnownExtension& ext = CKnownExtension::get(source);

    spinLimitLow->setMinimum(ext.minimum);
    spinLimitLow->setMaximum(ext.maximum);
    spinLimitLow->setSuffix(ext.unit);
    spinLimitLow->setValue(trk.getColorizeLimitLow());

    spinLimitHigh->setMinimum(ext.minimum);
    spinLimitHigh->setMaximum(ext.maximum);
    spinLimitHigh->setSuffix(ext.unit);
    spinLimitHigh->setValue(trk.getColorizeLimitHigh());

    widgetColorLabel->setMinimum(spinLimitLow->value());
    widgetColorLabel->setMaximum(spinLimitHigh->value());
    widgetColorLabel->setUnit(ext.unit);
  }

  widgetColorActivity->updateData();
  widgetColorActivity->setVisible(enabledActivity);
  widgetColorActivity->setEnabled(enabledActivity);

  X_____________UnBlockAllSignals_____________X(this);

  CFilterDeleteExtension* filterDeleteExtension = widgetFilter->findChild<CFilterDeleteExtension*>();
  if (nullptr != filterDeleteExtension) {
    filterDeleteExtension->updateUi();
  }

  CFilterReplaceElevation* filterReplaceElevation = widgetFilter->findChild<CFilterReplaceElevation*>();
  if (nullptr != filterReplaceElevation) {
    filterReplaceElevation->updateUi();
  }

  CFilterSpeed* filterSpeed = tabWidget->findChild<CFilterSpeed*>("IFilterSpeed");
  if (nullptr != filterSpeed) {
    filterSpeed->updateUi();
  }

  CFilterChangeStartPoint* filterChangeStartPoint =
      tabWidget->findChild<CFilterChangeStartPoint*>("IFilterChangeStartPoint");
  if (nullptr != filterChangeStartPoint) {
    filterChangeStartPoint->updateUi();
  }

  QString tooltip = tr("Set parameters to compute \"Energy Use Cycling\" for a cycling tour");
  if (trk.getEnergyCycling().isValid()) {
    toolSetEnergyCycling->setEnabled(true);
  } else {
    toolSetEnergyCycling->setEnabled(false);
    tooltip +=
        CUiTheme::spanBold(CUiTheme::Role::eError, tr(" - Computation needs valid time, elevation and slope data."));
  }
  toolSetEnergyCycling->setToolTip(tooltip);

  enableTabFilter();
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
  for (const graph_t& graph : graphs) {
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
                                       IUnit::datetime2string(pt.time, IUnit::eTimeFormatLong, pt.radPoint())};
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

void CDetailsTrk::restoreVisibleTab(const QVariant& name, const QVariant& index) {
  QWidget* tab = name.isValid() ? tabWidget->findChild<QWidget*>(name.toString()) : nullptr;
  if (tab != nullptr && tabWidget->indexOf(tab) >= 0) {
    tabWidget->setCurrentWidget(tab);
    return;
  }

  if (!name.isValid() && index.isValid()) {
    // an index saved by 1.21 or older counts without the Surface tab
    qint32 idx = index.toInt();
    if (idx >= eTabSurface) {
      idx++;
    }
    if (idx >= 0 && idx < tabWidget->count()) {
      tabWidget->setCurrentIndex(idx);
      return;
    }
  }

  // nothing saved, or a tab that is gone: never the one the .ui file was last saved with
  tabWidget->setCurrentIndex(eTabInfo);
}

void CDetailsTrk::enableTabFilter() {
  if (trk.isReadOnly()) {
    return;
  }

  switch (trk.getMode()) {
    case CGisItemTrk::eModeNormal:
      tabWidget->widget(eTabFilter)->setEnabled(true);
      break;

    case CGisItemTrk::eModeRange:
      tabWidget->widget(eTabFilter)->setEnabled(false);
      break;
  }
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

void CDetailsTrk::slotShowPlots() {
  for (const graph_t& graph : graphs) {
    graph.widget->setVisible(graph.checkShow->isChecked());
  }
  CDetailsTrk::updateData();
}

void CDetailsTrk::slotColorChanged(int idx) {
  if (trk.getColorIdx() != idx) {
    trk.setColor(idx);
  }
}

void CDetailsTrk::slotColorSourceChanged(int idx) {
  trk.setColorizeSource(comboColorSource->itemData(idx).toString());
  updateData();
}

void CDetailsTrk::slotColorLimitHighChanged() {
  const double val = spinLimitHigh->value();
  trk.setColorizeLimitHigh(val);
  widgetColorLabel->setMaximum(val);
}

void CDetailsTrk::slotColorLimitLowChanged() {
  const double val = spinLimitLow->value();
  trk.setColorizeLimitLow(val);
  widgetColorLabel->setMinimum(val);
}

void CDetailsTrk::slotChangeReadOnlyMode(bool on) {
  trk.setReadOnlyMode(on);
  // as setReadOnlyMode() is a method of IGisItem it will bypass updateHistory() of the track
  // Therefore we have to call updateVisuals() explicitly.
  trk.updateVisuals(CGisItemTrk::eVisualProject, "CDetailsTrk::slotChangeReadOnlyMode()");
  updateData();
}

void CDetailsTrk::slotLinkActivated(const QUrl& url) {
  if (url.toString() == "comment") {
    CTextEditWidget dlg(trk.getComment(), this);
    if (dlg.exec() == QDialog::Accepted) {
      trk.setComment(dlg.getHtml());
    }
    updateData();
  } else if (url.toString() == "description") {
    CTextEditWidget dlg(trk.getDescription(), this);
    if (dlg.exec() == QDialog::Accepted) {
      trk.setDescription(dlg.getHtml());
    }
    updateData();
  } else if (url.toString() == "links") {
    QList<IGisItem::link_t> links = trk.getLinks();
    CLinksDialog dlg(links, this);
    if (dlg.exec() == QDialog::Accepted) {
      trk.setLinks(links);
    }
    updateData();
  } else {
    QDesktopServices::openUrl(url);
  }
}

void CDetailsTrk::slotSetActivities() { CActivityTrk::getMenu(trk.getKey(), this, true); }

void CDetailsTrk::slotSetEnergyCycling() {
  if (!trk.getEnergyCycling().isValid()) {
    return;
  }

  CEnergyCyclingDialog energyCyclingDlg(trk.getEnergyCycling(), this);

  qint32 ret = energyCyclingDlg.exec();

  if (ret == QDialog::Accepted || ret == QDialog::Rejected) {
    trk.updateVisuals(CGisItemTrk::eVisualDetails, "CDetailsTrk::slotSetEnergyCycling()");
  }
}

void CDetailsTrk::setGraphSetup(graph_t& graph, const CPlotSetup& setup) {
  graph.controller->setSetup(setup, true);
  adoptXView(graph);

  QStringList names;
  for (const CPlotSetup::value_t& value : setup.values) {
    names << CPlotController::valueName(value.key);
  }
  const QString& text = names.join(", ");
  const QFontMetrics fm(graph.checkShow->font());
  graph.checkShow->setText(fm.elidedText(text, Qt::ElideRight, kWidthGraphName * fm.averageCharWidth()));
  graph.checkShow->setToolTip(text);
}

void CDetailsTrk::editGraph(graph_t& graph) {
  const CPlotSetup before = graph.controller->getSetup();
  const CPlotData::extent_t viewBefore = graph.widget->xView();
  const QPointer<CPlotSetupDialog> dlg = new CPlotSetupDialog(trk, before, this);
  connect(dlg, &CPlotSetupDialog::sigChanged, this,
          [this, &graph](const CPlotSetup& setup) { setGraphSetup(graph, setup); });
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }

  const CPlotSetup after = dlg->getSetup();
  delete dlg;
  if (isAccepted) {
    SETTINGS;
    cfg.setValue(QString("TrackDetails/graph%1").arg(graph.number), after.toStringList());
  } else if (after != before) {
    setGraphSetup(graph, before);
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
  for (const graph_t& other : graphs) {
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
  for (const graph_t& graph : graphs) {
    if ((&graph != &source) && (graph.widget->getData().xKind == data.xKind)) {
      graph.widget->setXView(view);
    }
  }
  linkingXView = false;
}

void CDetailsTrk::slotLineWidthMode() {
  trk.lineScale.setMode(comboLineWidthMode->currentData().value<CValue::mode_e>());
  spinLineWidth->setValue(trk.lineScale.val().toDouble());
}

void CDetailsTrk::slotLineWidth(int f) { trk.lineScale = f; }

void CDetailsTrk::slotWithArrowsMode() {
  trk.showArrows.setMode(comboArrowsMode->currentData().value<CValue::mode_e>());
  checkWithArrows->setChecked(trk.showArrows.val().toBool());
}

void CDetailsTrk::slotWithArrows(bool yes) { trk.showArrows = yes; }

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

#ifndef CDETAILSTRK_H
#define CDETAILSTRK_H

#include <QPointer>
#include <QWidget>
#include <array>

#include "gis/trk/CGisItemTrk.h"
#include "helpers/CLimit.h"
#include "ui_IDetailsTrk.h"

class CPlotController;
class CPlotSetup;
class CPlotWidget;

class CDetailsTrk : public QWidget, public INotifyTrk, private Ui::IDetailsTrk {
  Q_OBJECT
 public:
  CDetailsTrk(CGisItemTrk& trk);
  virtual ~CDetailsTrk();

  void setMouseFocus(const CTrackData::trkpt_t* pt) override;
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override;
  void enableTabFilter();
  void setMouseClickFocus(const CTrackData::trkpt_t* pt) override;

 public slots:
  void updateData() override;

 protected:
  void changeEvent(QEvent* e) override;

 private slots:
  void slotFilterSelected(int index);
  void slotNameChanged(const QString& name);
  void slotNameChangeFinished();
  void slotShowPlots();
  void slotColorChanged(int idx);
  void slotChangeReadOnlyMode(bool on);
  void slotLinkActivated(const QUrl& url);
  void slotSetActivities();
  void slotSetEnergyCycling();

  void slotColorSourceChanged(int idx);
  void slotColorLimitHighChanged();
  void slotColorLimitLowChanged();

  void slotSetLimitModeStyle();

  void slotLineWidthMode();
  void slotLineWidth(int f);
  void slotWithArrowsMode();
  void slotWithArrows(bool yes);

  void slotHasTrkPtInfo(bool yes);

 private:
  /** the widgets in the tab "Graphs" to edit the limits of one graph */
  struct limit_widgets_t {
    QComboBox* comboMode;
    QDoubleSpinBox* spinMin;
    QDoubleSpinBox* spinMax;
    /** the limits of the graph's first value, nullptr if there is no value */
    CLimit* limit = nullptr;
    QMetaObject::Connection connection;
  };

  /** one graph in the plot frame with its widgets in the tab "Graphs" */
  struct graph_t {
    /** 1 for the first graph, as in the settings */
    qint32 number = 0;
    CPlotWidget* widget = nullptr;
    /** deleted by the track before this dialog */
    QPointer<CPlotController> controller;
    QCheckBox* checkShow = nullptr;
    limit_widgets_t limits;
  };

  /** @brief Show @p setup in the graph and its values in the tab "Graphs" */
  void setGraphSetup(graph_t& graph, const CPlotSetup& setup);
  /** @brief Let the user change the graph's setup; the graph follows each change */
  void editGraph(graph_t& graph);
  /** @brief Give the graph the x view of another one with the same x axis, if there is one */
  void adoptXView(const graph_t& graph);
  /** @brief Show the x view of @p source on the other graphs with the same x axis */
  void linkXView(const graph_t& source);

  void setupGraphLimits(limit_widgets_t& graph);
  /** @brief Let the widgets of a graph edit the limits of another value. */
  void setGraphLimit(limit_widgets_t& graph, const QString& source);
  void updateGraphLimits(const limit_widgets_t& graph);
  void setupStyleLimits();

  enum tabs_t { eTabInfo, eTabStyle, eTabGraphs, eTabActivity, eTabSurface, eTabPoints, eTabFilter, eTabHistory };

  /** @brief select the tab visible when the dialog was closed last time */
  void restoreVisibleTab(const QVariant& name, const QVariant& index);

  /**
     @brief Pointer to track item

     It is ok to store the pointer as this widget is created by the track item. The
     track item will destroy this object on it's own destruction.
   */
  CGisItemTrk& trk;

  bool originator = false;

  std::array<graph_t, 3> graphs;
  /** true while linkXView() sets the other graphs, whose sigViewChanged() it ignores */
  bool linkingXView = false;

  /** to the limits of the current colorize source */
  QMetaObject::Connection connectionColorLimit;
};

#endif  // CDETAILSTRK_H

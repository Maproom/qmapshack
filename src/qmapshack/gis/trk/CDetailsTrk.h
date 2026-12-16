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
#include <list>

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CTrkReadout.h"
#include "gis/trk/CTrkScenario.h"
#include "ui_IDetailsTrk.h"

class CTrkFilterWindow;
class CHistoryListWidget;
class CTrkInfoPanel;
class CPlotController;
class CPlotWidget;
class CTrkStyleWindow;

class CDetailsTrk : public QWidget, public INotifyTrk, private Ui::IDetailsTrk {
  Q_OBJECT
 public:
  CDetailsTrk(CGisItemTrk& trk);
  virtual ~CDetailsTrk();

  void setMouseFocus(const CTrackData::trkpt_t* pt) override;
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override;
  /** @brief Enable the tools that change the track: not if it is read-only or while a range is selected */
  void updateTools();
  void setMouseClickFocus(const CTrackData::trkpt_t* pt) override;

  const CTrkScenario& getScenario() const { return scenario; }
  /** @brief Show the parts and graphs of @p newScenario; a graph with the same id stays, with its zoom */
  void setScenario(const CTrkScenario& newScenario);

 public slots:
  void updateData() override;

 protected:
  void changeEvent(QEvent* e) override;

 private slots:
  void slotNameChanged(const QString& name);
  void slotNameChangeFinished();
  void slotChangeReadOnlyMode(bool on);
  void slotSetActivities();
  void slotSetEnergyCycling();
  void slotShowHistory();

  void slotHasTrkPtInfo(bool yes);

 private:
  /** one graph in the grid */
  struct graph_t {
    /** as in the scenario */
    qint32 id = 0;
    CPlotWidget* widget = nullptr;
    /** deleted by the track before this dialog */
    QPointer<CPlotController> controller;
  };

  /** what the readout can have a column for, besides the extensions */
  enum column_e {
    eColDistance,
    eColElevation,
    eColAscent,
    eColDescent,
    eColTime,
    eColMoving,
    eColClock,
    eColSpeed,
    eColSlope,
    eColSurface
  };

  /** @brief The columns of the readout for what the track has, with the values at the current focus and range */
  void setupReadout();
  CTrkReadout::row_t readoutPoint(const CTrackData::trkpt_t& pt) const;
  CTrkReadout::row_t readoutRange(const CTrackData::trkpt_t& pt1, const CTrackData::trkpt_t& pt2) const;
  /** @brief Give the graphs the readout's values as their tooltip */
  void updateHoverText();

  /** @return the widget of a part that is no graph */
  QWidget* widgetOf(CTrkScenario::Part part) const;
  /** @return the graph with this id, a new one if there is none */
  graph_t& provideGraph(qint32 id);
  /** @brief Show @p setup in the graph */
  void setGraphSetup(graph_t& graph, const CPlotSetup& setup);
  /** @brief Let the user change the graph's setup; the graph follows each change */
  void editGraph(graph_t& graph);
  /** @brief Let the user change the limits of the graph's values */
  void editLimits(const graph_t& graph);
  /** @brief Give the graph the x view of another one with the same x axis, if there is one */
  void adoptXView(const graph_t& graph);
  /** @brief Show the x view of @p source on the other graphs with the same x axis */
  void linkXView(const graph_t& source);

  /**
     @brief Pointer to track item

     It is ok to store the pointer as this widget is created by the track item. The
     track item will destroy this object on it's own destruction.
   */
  CGisItemTrk& trk;

  bool originator = false;

  CTrkScenario scenario;
  /** the graphs of the scenario; a list, as connections hold references to its elements */
  std::list<graph_t> graphs;
  /** track point extensions with a column in the readout */
  QStringList keysReadout;
  /** the other columns of the readout, before the extensions */
  QList<column_e> columnsReadout;
  /** true while linkXView() sets the other graphs, whose sigViewChanged() it ignores */
  bool linkingXView = false;

  CTrkInfoPanel* infoPanel = nullptr;

  // windows of their own, opened from the header
  CTrkStyleWindow* windowStyle = nullptr;
  CHistoryListWidget* listHistory = nullptr;
  CTrkFilterWindow* windowFilter = nullptr;
};

#endif  // CDETAILSTRK_H

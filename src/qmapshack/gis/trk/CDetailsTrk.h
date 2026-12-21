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
#include <map>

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
  /** @brief Change the limits of a value in the scenario */
  void setScenarioLimit(const QString& key, const CTrkScenario::limit_t& limit);

  /**
     @brief Ask to save or discard unsaved changes of the scenario

     @return false if the changes have to stay: cancelled, not saved, or the track went away meanwhile, and this with it
   */
  bool askUnsavedScenario();
  /** @brief Show the stored scenario with this id, and store the id with the track */
  void selectScenario(const QString& id);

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
  void slotArrange();
  void slotSelectScenario(int idx);
  void slotSaveScenario();
  void slotSaveScenarioAs();
  void slotRenameScenario();
  void slotDeleteScenario();
  void slotResetScenario();
  /** @brief Follow a change of the stored scenarios, also by the details of another track */
  void slotScenariosChanged();

  void slotHasTrkPtInfo(bool yes);

 private:
  /** one graph in the grid */
  struct graph_t {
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

  /** @brief Fill the menu of the scenarios in the header */
  void setupScenarioMenu();
  /** @brief Show the stored scenario with this id, "Standard" if there is none */
  void loadScenario(const QString& id);
  /** @return true if the scenario has unsaved changes */
  bool hasUnsavedChanges() const { return scenario != scenarioStored; }
  /** @brief List the scenarios in the header and mark the selected one if it has unsaved changes */
  void fillScenarioCombo();
  /** @brief Make the list as wide as the longest name with a mark, up to kMaxScenarioChars; it shrinks in a narrow
   * window */
  void fitScenarioWidth();
  /** @brief The mark of the selected scenario and the entries of the menu for it */
  void updateScenarioActions();

  // these return false or an empty string, too, if the track went away meanwhile, and this with it

  /** @return true if there is a folder for the scenarios; without one the user is asked */
  bool askScenarioFolder();
  /** @return true if the scenario was saved */
  bool saveScenario();
  /** @return true if the scenario was saved under the name the user entered */
  bool saveScenarioAs();
  /** @return the name; empty if cancelled */
  QString askScenarioName(const QString& title, const QString& name);
  /** @return true if the answer is yes */
  bool askYesNo(const QString& title, const QString& text);
  /** @return true if the stored scenario may be replaced */
  bool askReplaceScenario(const QString& id);

  void showScenarioMessage(const QString& title, const QString& text);
  /** @brief Show @p text and the folder to check */
  void showScenarioFolderError(const QString& text);

  /** @return the widget of a part that is no graph */
  QWidget* widgetOf(CTrkScenario::Part part) const;
  /** @return the graph with this id, a new one if there is none */
  graph_t& findOrCreateGraph(qint32 id);
  /** @brief Show @p setup in the graph */
  void showGraphSetup(graph_t& graph, const CPlotSetup& setup);
  /** @brief Let the user change the graph's setup; the graph follows each change */
  void editGraph(qint32 id);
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
  /** the scenario as it is stored under shownScenarioId */
  CTrkScenario scenarioStored;
  /** "Standard" if the one of the track is missing, while the track keeps its id */
  QString shownScenarioId;
  /** the unsaved changes belong to a scenario that was deleted, and not to the one of shownScenarioId */
  bool isScenarioGone = false;
  QAction* actionArrange = nullptr;
  QAction* actionSaveScenario = nullptr;
  QAction* actionRenameScenario = nullptr;
  QAction* actionDeleteScenario = nullptr;
  QAction* actionResetScenario = nullptr;
  /** the graphs of the scenario by their id; a std::map, as connections hold references to its elements */
  std::map<qint32, graph_t> graphs;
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

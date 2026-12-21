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

#ifndef CPLOTCONTROLLER_H
#define CPLOTCONTROLLER_H

#include <QObject>
#include <QPointer>

#include "gis/trk/CGisItemTrk.h"
#include "plot/CPlotData.h"
#include "plot/CPlotSetup.h"

class CPlotRenderer;
class CPlotWidget;
class CScrOptRangeTrk;
class QAction;

/**
   @brief Connects the plot classes to a track

   Builds the data of a graph from the track and resolves units, fonts and limits for the plot classes. An instance
   drives one widget: it shows the values of a CPlotSetup, follows the track's focus and range, sets the
   track's focus from hover and click or selects a range, and offers the track's actions in the widget's context menu.
 */
class CPlotController : public QObject, public INotifyTrk {
  Q_OBJECT
 public:
  /** What a left click on the graph does */
  enum class ClickMode {
    eNone,  /**< nothing; the user of the widget may connect its own */
    eFocus, /**< set the track's focus */
    eRange  /**< select a range by two clicks, its options in a bubble; a third click ends it */
  };

  /** @param ownerTag  acts on the track as this owner of its mouse focus and range mode */
  CPlotController(CGisItemTrk& trk, CPlotWidget* widget, const QString& ownerTag, QObject* parent);
  virtual ~CPlotController();

  /**
     @brief Show the values of @p setup

     @param withLimit  show y within the track's graph limits of the values, and follow their changes
   */
  void setSetup(const CPlotSetup& setup, bool withLimit);
  const CPlotSetup& getSetup() const { return setup; }

  void setClickMode(ClickMode mode) { clickMode = mode; }
  /**
     @brief Add the track's actions to the widget's context menu

     @param withLabels  also "Show Labels" of the markers, off at first
   */
  void addTrackActions(bool withLabels);
  /** @brief Disable the actions that change the track while it is read-only */
  void setLockedByReadOnly(bool on) { lockedByReadOnly = on; }
  /** @brief Switch "Show Labels", if there is one */
  void setShowLabels(bool on);

  /** @return true between the first click of a range and its end */
  bool isSelectingRange() const { return rangeState != RangeState::eIdle; }

  void updateData() override;
  void setMouseFocus(const CTrackData::trkpt_t* pt) override;
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override;
  void setMouseClickFocus(const CTrackData::trkpt_t* /*pt*/) override {}

  /** @return elevation and DEM over distance */
  static CPlotSetup profileSetup();

  /** @return the long name of the value @p key */
  static QString valueName(const QString& key);

  /**
     @return the values a graph of @p trk can show: elevation, DEM, then the track's other sources

     Speed is one value, a source with categories is none.
   */
  static QList<CPlotSetup::choice_t> choices(const CGisItemTrk& trk);

  /**
     @brief The values of @p setup with their axes and the activities as x ranges; hidden points are left out

     A value the track lacks is left out, and one whose unit is not that of its axis. With elevation come its
     interpolation, while that is enabled, and the waypoints and track point infos as markers.
   */
  static CPlotData plotData(CGisItemTrk& trk, const CPlotSetup& setup);

  /**
     @return the y range on @p side that holds the range of each of its values: the track's graph limit, the data's
             extent where the limit sets no bound; invalid if there is none
   */
  static CPlotData::extent_t limitRange(CGisItemTrk& trk, const CPlotData& data, CPlotData::YSide side);

 signals:
  /** "Show Labels" is switched */
  void sigShowLabels(bool on);

 public slots:
  /** @brief End a range this controller started, and give the track's range mode back */
  void slotStopRange();

 private slots:
  void slotHover(qreal x);
  void slotClicked(qreal x, const QPoint& pos);
  void slotMouseInside(bool inside);
  void slotMenuAboutToShow(qreal x);
  void slotSave();
  void slotAddWpt();
  void slotAddTrkPtInfo();
  void slotCutTrk();
  void slotShowLabels(bool on);

 private:
  enum class RangeState { eIdle, e1st, e2nd };

  /** @return true for a range click that was taken; false refuses it */
  bool clickRange(qreal x, const QPoint& pos);
  /** @brief The bubble with the range's options at @p pos, kept inside the widget */
  void openBubble(const QPoint& pos);
  /** @brief Enable the bubble's options that change the track, if the track can be changed */
  void updateBubble();
  void closeBubble();
  /** @brief Set the track's focus at @p x; @return false if the track refused */
  bool setTrackFocus(qreal x, CGisItemTrk::focusmode_e mode);
  /** @return true if the actions that change the track are offered */
  bool canChange() const;
  /** @brief The widget's selection from the stored range ends */
  void applySelection();

  CGisItemTrk& trk;
  /** gone first when it is a sibling of the controller */
  QPointer<CPlotWidget> widget;
  const QString ownerTag;
  CPlotSetup setup;
  /** y within the graph limits of the values */
  bool withLimit = false;
  QList<QMetaObject::Connection> connectionsLimit;
  ClickMode clickMode = ClickMode::eFocus;
  RangeState rangeState = RangeState::eIdle;
  /** no changes of a read-only track */
  bool lockedByReadOnly = false;
  QPointer<CScrOptRangeTrk> bubble;
  /** x where the context menu opened, NOFLOAT outside the graph */
  qreal menuX = NOFLOAT;
  /** the widget's cursor is on the override stack; enter and leave of the widget do not always come in pairs */
  bool isCursorSet = false;

  QAction* actionStopRange = nullptr;
  QAction* actionSave = nullptr;
  QAction* actionAddWpt = nullptr;
  QAction* actionAddTrkPtInfo = nullptr;
  QAction* actionCutTrk = nullptr;
  QAction* actionShowLabels = nullptr;

  /** range ends as track indices (idxTotal), NOIDX if none; kept across data updates */
  qint32 idxSel1 = NOIDX;
  qint32 idxSel2 = NOIDX;
  /** the focused track point's index, NOIDX if none */
  qint32 idxFocus = NOIDX;
};

#endif  // CPLOTCONTROLLER_H

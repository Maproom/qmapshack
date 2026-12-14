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
#include "gis/trk/CPropertyTrk.h"
#include "plot/CPlotData.h"

class CLimit;
class CPlotRenderer;
class CPlotWidget;
class CScrOptRangeTrk;
class QAction;

/**
   @brief Connects the plot classes to a track

   Builds the data of a graph from the track and resolves units, fonts and limits for the plot classes. An instance
   drives one widget: it shows a property or the elevation profile of the track there, follows the track's focus and
   range, sets the track's focus from hover and click or selects a range, and offers the track's actions in the
   widget's context menu.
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
     @brief Show the property with @p key, e.g. CKnownExtension::internalEle

     @param withLimit  show y within the track's graph limit of @p key, and follow its changes
   */
  void setProperty(const QString& key, bool withLimit);
  /** @brief Show the elevation profile (profileData()) within the elevation limit, the track's name as title */
  void setProfile();

  void setClickMode(ClickMode mode) { clickMode = mode; }
  /**
     @brief Add the track's actions to the widget's context menu

     @param withLabels  also "Show Labels" of the markers, kept in the settings
   */
  void addTrackActions(bool withLabels);

  /** @return true between the first click of a range and its end */
  bool isSelectingRange() const { return rangeState != RangeState::eIdle; }

  void updateData() override;
  void setMouseFocus(const CTrackData::trkpt_t* pt) override;
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override;
  void setMouseClickFocus(const CTrackData::trkpt_t* /*pt*/) override {}

  /**
     @brief The elevation profile over distance: elevation, DEM and interpolated elevation as series, waypoints
            and track point infos as markers, activities as x ranges

     Hidden points are left out.
   */
  static CPlotData profileData(CGisItemTrk& trk);

  /** @brief One property of the track over distance or time, activities as x ranges; hidden points are left out */
  static CPlotData propertyData(const CGisItemTrk& trk, const CPropertyTrk::property_t& prop);

  /**
     @brief Show the left y axis within @p limit, the data's extent where it sets no bound

     @param factor  shown unit of the limit per stored unit of the data
   */
  static void applyLimit(CPlotRenderer& renderer, const CPlotData& data, const CLimit& limit, qreal factor);
  /** @return the left y range within @p limit as for applyLimit(), invalid if the limit gives none */
  static CPlotData::extent_t limitRange(const CPlotData& data, const CLimit& limit, qreal factor);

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

  const CPropertyTrk::property_t* property() const;
  /** @return true if a track point has an x on the shown axis */
  bool hasX() const { return isProfile || (property() != nullptr); }
  /** @return x of @p pt on the shown axis; call only if hasX() */
  qreal xOf(const CTrackData::trkpt_t& pt) const;
  /** @return true for a range click that was taken; false refuses it */
  bool clickRange(qreal x, const QPoint& pos);
  /** @brief The bubble with the range's options at @p pos, kept inside the widget */
  void openBubble(const QPoint& pos);
  void closeBubble();
  /** @brief Set the track's focus at @p x as the old plot did; @return false if the track refused */
  bool setTrackFocus(qreal x, CGisItemTrk::focusmode_e mode);
  /** @brief The widget's selection from the stored range ends */
  void applySelection();

  CGisItemTrk& trk;
  /** gone first when it is a sibling of the controller */
  QPointer<CPlotWidget> widget;
  const QString ownerTag;
  QString key;
  bool isProfile = false;
  /** a property's y within its graph limit */
  bool withLimit = false;
  QMetaObject::Connection connectionLimit;
  ClickMode clickMode = ClickMode::eFocus;
  RangeState rangeState = RangeState::eIdle;
  QPointer<CScrOptRangeTrk> bubble;
  /** x where the context menu opened, NOFLOAT outside the graph */
  qreal menuX = NOFLOAT;

  QAction* actionStopRange = nullptr;
  QAction* actionSave = nullptr;
  QAction* actionAddWpt = nullptr;
  QAction* actionAddTrkPtInfo = nullptr;
  QAction* actionCutTrk = nullptr;

  /** range ends as track indices (idxTotal), NOIDX if none; kept across data updates */
  qint32 idxSel1 = NOIDX;
  qint32 idxSel2 = NOIDX;
  /** the focused track point's index, NOIDX if none */
  qint32 idxFocus = NOIDX;
};

#endif  // CPLOTCONTROLLER_H

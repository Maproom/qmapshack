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

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CPropertyTrk.h"
#include "plot/CPlotData.h"

class CLimit;
class CPlotRenderer;
class CPlotWidget;

/**
   @brief Connects the plot classes to a track

   Builds the data of a graph from the track and resolves units, fonts and limits for the plot classes. An instance
   drives one widget: it shows a property of the track there, follows the track's focus and range, and sets the
   track's focus from hover and click.
 */
class CPlotController : public QObject, public INotifyTrk {
  Q_OBJECT
 public:
  /** @param ownerTag  acts on the track as this owner of its mouse focus */
  CPlotController(CGisItemTrk& trk, CPlotWidget* widget, const QString& ownerTag, QObject* parent);
  virtual ~CPlotController();

  /** @brief Show the property with @p key, e.g. CKnownExtension::internalEle */
  void setProperty(const QString& key);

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

 private slots:
  void slotHover(qreal x);
  void slotClicked(qreal x, const QPoint& pos);
  void slotMouseInside(bool inside);

 private:
  const CPropertyTrk::property_t* property() const;
  /** @brief Set the track's focus at @p x as the old plot did; @return false if the track refused */
  bool setTrackFocus(qreal x, CGisItemTrk::focusmode_e mode);
  /** @brief The widget's selection from the stored range ends */
  void applySelection();

  CGisItemTrk& trk;
  CPlotWidget* widget;
  const QString ownerTag;
  QString key;

  /** range ends as track indices (idxTotal), NOIDX if none; kept across data updates */
  qint32 idxSel1 = NOIDX;
  qint32 idxSel2 = NOIDX;
  /** the focused track point's index, NOIDX if none */
  qint32 idxFocus = NOIDX;
};

#endif  // CPLOTCONTROLLER_H

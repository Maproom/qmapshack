/**********************************************************************************************
    Copyright (C) 2016 Oliver Eichler <oliver.eichler@gmx.de>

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

#ifndef CTABLETRK_H
#define CTABLETRK_H

#include <gis/trk/CGisItemTrk.h>

#include <QTreeView>

class CTrkPtModel;

class CTableTrk : public QTreeView, public INotifyTrk {
  Q_OBJECT
 public:
  CTableTrk(QWidget* parent);
  virtual ~CTableTrk();

  /**
     @brief Let the user select the columns, all values of the track included

     Call it before setTrack(). Without it the table shows the fixed columns.
   */
  void enableColumnSelection();

  void setTrack(CGisItemTrk* track);

  void updateData() override;
  void setMouseFocus(const CTrackData::trkpt_t* pt) override {}
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override {}
  void setMouseClickFocus(const CTrackData::trkpt_t* pt) override {}

  enum columns_t {
    eColNum,
    eColTime,
    eColEle,
    eColDelta,
    eColDist,
    eColSpeed,
    eColSlope,
    eColAscent,
    eColDescent,
    eColPosition,
    eColMax
  };

  void showTopItem();
  void showNextInvalid();

  /** @brief Select a point without moving the focus of the track. */
  void selectPoint(qint32 idxTotal);

 private slots:
  void slotSelectionChanged();
  void slotDoubleClicked(const QModelIndex& index);
  void slotHeaderMenu(const QPoint& pos);

 private:
  /** @brief Show and hide the columns as selected by the user. */
  void updateColumns();
  /** @brief Set the width to the content of the column, but not below the minimum. */
  void widenColumn(qint32 column, qint32 minWidth);

  CGisItemTrk* trk = nullptr;
  CTrkPtModel* model;
  bool moveFocus = true;
  bool hasSavedColumns = false;
  bool canSelectColumns = false;
  /** The user's selection by CTrkPtModel::columnKey(). By default only the fixed columns are visible. */
  QHash<QString, bool> columnVisibility;
};

#endif  // CTABLETRK_H

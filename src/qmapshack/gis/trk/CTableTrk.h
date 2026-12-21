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

  /** @brief Offer the actions of the track for the selected point or range in a context menu */
  void enableContextMenu();

  /** @brief Show the columns with these keys in this order, see CTrkScenario::pointColumns() */
  void setColumns(const QStringList& keys);

  void setTrack(CGisItemTrk* track);

  void updateData() override;
  /** @brief Center the row of the point and draw a frame around it. The selection does not change. */
  void setMouseFocus(const CTrackData::trkpt_t* pt) override;
  /** @brief Select the rows of a range selected in a graph or on the map. */
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override;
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

  enum filter_e { eFilterAll, eFilterVisible, eFilterHidden, eFilterInvalid, eFilterDesc };

  /** @brief Show only the points matching the filter. */
  void setFilter(filter_e filter);
  /** @return The number of points matching the filter, also if another one is set. */
  qint32 getCntPoints(filter_e filter) const;

  void showTopItem();
  void showNextInvalid();

  /** @brief Select a point without moving the focus of the track, nothing if the point does not match the filter. */
  void selectPoint(qint32 idxTotal);

 signals:
  /** @brief The table has read the track again. */
  void sigUpdated();
  /** @brief The user has shown, hidden or moved a column. */
  void sigColumnsChanged(const QStringList& keys);

 protected:
  void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

 private slots:
  void slotSelectionChanged();
  void slotDoubleClicked(const QModelIndex& index);
  void slotHeaderMenu(const QPoint& pos);
  void slotContextMenu(const QPoint& pos);

 private:
  struct column_t {
    QString key; /**< CTrkPtModel::columnKey() */
    bool isVisible;
    qint32 width; /**< 0 if the column was never shown */
  };

  /** @return the keys of the visible columns, also those of values the track does not have */
  QStringList visibleColumns() const;
  column_t* findColumn(const QString& key);
  /** @brief Add the columns of the track that are not known yet, hidden and next to their neighbour in the model. */
  void addMissingColumns();
  /** @brief Take over order and widths from the header. */
  void columnsFromHeader();
  /** @brief Set order, visibility and widths of the header. */
  void columnsToHeader();
  /** @brief Set the width to the content of the column, but not below the minimum. */
  void widenColumn(qint32 column, qint32 minWidth);

  /** @return The first column of the row with the point, an invalid index if the point does not match the filter. */
  QModelIndex indexByPoint(qint32 idxTotal) const;
  /** @return The index of the selected point within the complete track, NOIDX if none is selected. */
  qint32 selectedPoint() const;
  /** @brief Show the context menu for the range of the track. Its actions end a range selected in the table. */
  void showRangeMenu(const QPoint& pos);

  /** @brief Select a row without moving the focus of the track. */
  void selectRow(qint32 row);
  /** @brief Select the rows of the track's range without changing the range. @return False if the track has no range.
   */
  bool selectRange();

  CGisItemTrk* trk = nullptr;
  CTrkPtModel* model;
  qint32 idxMouseFocus = NOIDX; /**< the point under the mouse in a graph or on the map */
  bool isSyncing = false;       /**< the selection follows the track or the other way round, ignore the echo */
  bool ownsRange = false;       /**< the range of the track was selected in this table */
  bool canSelectColumns = false;
  bool isSettingHeader = false;
  QList<column_t> columns; /**< all known ones from left to right, also those of values the track does not have */
};

#endif  // CTABLETRK_H

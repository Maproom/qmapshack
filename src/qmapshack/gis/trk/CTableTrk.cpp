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

#include "gis/trk/CTableTrk.h"

#include <QtWidgets>

#include "gis/proj_x.h"
#include "gis/trk/CKnownExtension.h"
#include "helpers/CElevationDialog.h"
#include "helpers/CSettings.h"
#include "theme/CUiTheme.h"
#include "units/IUnit.h"

/**
   The points of a track, the row is the index within the complete track.

   The fixed columns (CTableTrk::columns_t) come first, followed by one column for each other value of the track.
 */
class CTrkPtModel : public QAbstractTableModel {
 public:
  explicit CTrkPtModel(QObject* parent) : QAbstractTableModel(parent) {}

  /**
     @brief Read the track again

     The model is reset if the number of points or the values of the track changed.
   */
  void setTrack(const CGisItemTrk* track) {
    const qint32 cntPoints = track == nullptr ? 0 : track->getCntTotalPoints();
    const QStringList& newSources = extraSources(track);
    if (track == trk && cntPoints == rows && newSources == sources) {
      if (rows > 0) {
        emit dataChanged(index(0, 0), index(rows - 1, columnCount() - 1));
      }
      return;
    }

    beginResetModel();
    trk = track;
    // the views must not see a new number of points or columns before they are told
    rows = cntPoints;
    sources = newSources;
    endResetModel();
  }

  qint32 rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : rows; }
  qint32 columnCount(const QModelIndex& parent = QModelIndex()) const override {
    return parent.isValid() ? 0 : CTableTrk::eColMax + sources.size();
  }
  QVariant headerData(qint32 section, Qt::Orientation orientation, qint32 role) const override;
  QVariant data(const QModelIndex& index, qint32 role) const override;

  bool isInvalid(const CTrackData::trkpt_t& trkpt) const {
    // Use all valid flags as invalid mask. By that only invalid flags for properties with valid points count.
    const quint32 invalidMask = (trk->getAllValidFlags() & CTrackData::trkpt_t::eValidMask) << 16;
    return trkpt.isInvalid(CTrackData::trkpt_t::invalid_e(invalidMask)) && !trkpt.isHidden();
  }

 private:
  /** @brief The values of the track that are not shown by a fixed column. */
  static QStringList extraSources(const CGisItemTrk* track);
  QString text(const CTrackData::trkpt_t& trkpt, qint32 column) const;

  const CGisItemTrk* trk = nullptr;
  qint32 rows = 0;
  QStringList sources;
};

QStringList CTrkPtModel::extraSources(const CGisItemTrk* track) {
  if (track == nullptr) {
    return {};
  }

  static const QSet<QString> fixed = {CKnownExtension::internalEle, CKnownExtension::internalSlope,
                                      CKnownExtension::internalSpeedDist, CKnownExtension::internalSpeedTime,
                                      CKnownExtension::internalProgress};
  QStringList keys = track->getExistingDataSources();
  keys.removeIf([](const QString& key) { return fixed.contains(key); });
  return keys;
}

QVariant CTrkPtModel::headerData(qint32 section, Qt::Orientation orientation, qint32 role) const {
  if (orientation == Qt::Horizontal && section >= CTableTrk::eColMax && section < columnCount()) {
    const QString& key = sources[section - CTableTrk::eColMax];
    const CKnownExtension& ext = CKnownExtension::get(key);
    switch (role) {
      case Qt::DisplayRole:
        return ext.known ? ext.nameShortText : key;
      case Qt::ToolTipRole:
        return ext.known ? ext.nameLongText : key;
    }
  }

  if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
    return QAbstractTableModel::headerData(section, orientation, role);
  }

  switch (section) {
    case CTableTrk::eColNum:
      return "#";
    case CTableTrk::eColTime:
      return CTableTrk::tr("Time");
    case CTableTrk::eColEle:
      return CTableTrk::tr("Ele.");
    case CTableTrk::eColDelta:
      return CTableTrk::tr("Delta");
    case CTableTrk::eColDist:
      return CTableTrk::tr("Dist.");
    case CTableTrk::eColSpeed:
      return CTableTrk::tr("Speed");
    case CTableTrk::eColSlope:
      return CTableTrk::tr("Slope");
    case CTableTrk::eColAscent:
      return CTableTrk::tr("Ascent");
    case CTableTrk::eColDescent:
      return CTableTrk::tr("Descent");
    case CTableTrk::eColPosition:
      return CTableTrk::tr("Position");
  }
  return {};
}

QVariant CTrkPtModel::data(const QModelIndex& index, qint32 role) const {
  const CTrackData::trkpt_t* trkpt =
      (trk == nullptr || !index.isValid()) ? nullptr : trk->getTrackData().getTrkPtByTotalIndex(index.row());
  if (trkpt == nullptr) {
    return {};
  }

  switch (role) {
    case Qt::DisplayRole:
      return text(*trkpt, index.column());

    case Qt::TextAlignmentRole:
      if (index.column() >= CTableTrk::eColMax) {
        const bool isName = CKnownExtension::get(sources[index.column() - CTableTrk::eColMax]).isCategorical();
        return isName ? Qt::AlignLeft : Qt::AlignRight;
      }
      switch (index.column()) {
        case CTableTrk::eColNum:
          return Qt::AlignLeft;
        case CTableTrk::eColEle:
        case CTableTrk::eColDelta:
        case CTableTrk::eColDist:
        case CTableTrk::eColSpeed:
        case CTableTrk::eColAscent:
        case CTableTrk::eColDescent:
          return Qt::AlignRight;
      }
      break;

    case Qt::ToolTipRole:
      if (index.column() == CTableTrk::eColEle && !trk->isReadOnly()) {
        return CTableTrk::tr("Double click to edit elevation value");
      }
      break;

    // Both colours or neither, and nothing at all for a plain row: an override the palette does
    // not follow inverts on a dark scheme.
    case Qt::BackgroundRole:
      if (isInvalid(*trkpt)) {
        return CUiTheme::background(CUiTheme::Role::eError);
      }
      break;

    case Qt::ForegroundRole:
      if (isInvalid(*trkpt)) {
        return CUiTheme::foreground(CUiTheme::Role::eError);
      }
      if (trkpt->isHidden()) {
        return QApplication::palette().color(QPalette::Disabled, QPalette::Text);
      }
      break;
  }
  return {};
}

QString CTrkPtModel::text(const CTrackData::trkpt_t& trkpt, qint32 column) const {
  if (column >= CTableTrk::eColMax) {
    const QString& key = sources[column - CTableTrk::eColMax];
    const CKnownExtension& ext = CKnownExtension::get(key);
    const qreal value = ext.valueFunc(trkpt);
    return value == NOFLOAT ? "-" : ext.toString(value, false, key);
  }

  QString val, unit;

  switch (column) {
    case CTableTrk::eColNum:
      return QString::number(trkpt.idxTotal);

    case CTableTrk::eColTime:
      if (!trkpt.time.isValid()) {
        return "-";
      }
      return IUnit::self().datetime2string(trkpt.time, IUnit::eTimeFormatShortPlusSecs,
                                           QPointF(trkpt.lon, trkpt.lat) * DEG_TO_RAD);

    case CTableTrk::eColEle:
      if (trkpt.ele == NOINT) {
        return "-";
      }
      IUnit::self().meter2elevation(trkpt.ele, val, unit);
      break;

    case CTableTrk::eColDelta:
      IUnit::self().meter2distance(trkpt.deltaDistance, val, unit);
      break;

    case CTableTrk::eColDist:
      IUnit::self().meter2distance(trkpt.distance, val, unit);
      break;

    case CTableTrk::eColSpeed:
      if (trkpt.speed == NOFLOAT) {
        return "-";
      }
      IUnit::self().meter2speed(trkpt.speed, val, unit);
      break;

    case CTableTrk::eColSlope:
      if (trkpt.slope1 == NOFLOAT || trkpt.ele == NOINT) {
        return "-";
      }
      IUnit::self().slope2string(trkpt.slope1, val, unit);
      return val + unit;

    case CTableTrk::eColAscent:
    case CTableTrk::eColDescent:
      if (trkpt.ele == NOINT) {
        return "-";
      }
      IUnit::self().meter2elevation(column == CTableTrk::eColAscent ? trkpt.ascent : trkpt.descent, val, unit);
      break;

    case CTableTrk::eColPosition:
      IUnit::degToStr(trkpt.lon, trkpt.lat, val);
      return val;
  }

  return CTableTrk::tr("%1%2").arg(val, unit);
}

CTableTrk::CTableTrk(QWidget* parent)
    : QTreeView(parent), INotifyTrk(CGisItemTrk::eVisualTrkTable), model(new CTrkPtModel(this)) {
  setModel(model);
  setUniformRowHeights(true);

  SETTINGS;
  cfg.beginGroup("TrackDetails");
  hasSavedColumns = header()->restoreState(cfg.value("trackPointListState").toByteArray());
  cfg.endGroup();
  // a stretched last column is cut to the width of the view
  header()->setStretchLastSection(false);

  connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, &CTableTrk::slotSelectionChanged);
  connect(this, &CTableTrk::doubleClicked, this, &CTableTrk::slotDoubleClicked);
}

CTableTrk::~CTableTrk() {
  SETTINGS;
  cfg.beginGroup("TrackDetails");
  cfg.setValue("trackPointListState", header()->saveState());
  cfg.endGroup();

  if (trk != nullptr) {
    trk->unregisterVisual(this);
  }
}

void CTableTrk::showTopItem() { scrollToTop(); }

void CTableTrk::showNextInvalid() {
  const qint32 N = model->rowCount();
  for (qint32 row = currentIndex().row() + 1; row < N; row++) {
    const CTrackData::trkpt_t* trkpt = trk->getTrackData().getTrkPtByTotalIndex(row);
    if (trkpt != nullptr && model->isInvalid(*trkpt)) {
      scrollTo(model->index(row, eColNum), QAbstractItemView::PositionAtCenter);
      break;
    }
  }
}

void CTableTrk::selectPoint(qint32 idxTotal) {
  moveFocus = false;
  setCurrentIndex(model->index(idxTotal, eColNum));
  moveFocus = true;
}

void CTableTrk::setTrack(CGisItemTrk* track) {
  if (trk != nullptr) {
    trk->unregisterVisual(this);
  }

  trk = track;

  if (trk != nullptr) {
    trk->registerVisual(this);
  }
  updateData();

  // the saved widths can be too small for the values of this track
  for (qint32 column = 0; column < model->columnCount(); column++) {
    const qint32 savedWidth = hasSavedColumns ? columnWidth(column) : 0;
    // it looks at the first rows only, the last one has the largest number and distance
    resizeColumnToContents(column);
    const qint32 lastWidth = sizeHintForIndex(model->index(model->rowCount() - 1, column)).width();
    setColumnWidth(column, qMax(savedWidth, qMax(lastWidth, columnWidth(column))));
  }

  adjustSize();
}

void CTableTrk::updateData() {
  const qint32 row = currentIndex().row();
  const qint32 cntPoints = model->rowCount();
  model->setTrack(trk);

  // With the same number of points the rows are still the same points, even if the columns changed.
  if (row >= 0 && !currentIndex().isValid() && model->rowCount() == cntPoints) {
    selectPoint(row);
  }
}

void CTableTrk::slotSelectionChanged() {
  const QModelIndex& index = currentIndex();
  if (moveFocus && index.isValid()) {
    trk->setMouseFocusByTotalIndex(index.row(), CGisItemTrk::eFocusMouseMove, "CTableTrk");
  }
}

void CTableTrk::slotDoubleClicked(const QModelIndex& index) {
  const CTrackData::trkpt_t* trkpt = trk->getTrackData().getTrkPtByTotalIndex(index.row());
  if (trk->isReadOnly() || index.column() != eColEle || trkpt == nullptr) {
    return;
  }

  const qint32 idx = index.row();
  const qint32 ele = trk->getElevation(idx);
  QVariant var(ele);
  CElevationDialog dlg(this, var, ele, {trkpt->lon, trkpt->lat});

  if (dlg.exec() == QDialog::Accepted) {
    trk->setElevation(idx, var.toInt());
  }
}

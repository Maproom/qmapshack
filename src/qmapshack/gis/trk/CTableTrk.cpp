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

   The fixed columns (CTableTrk::columns_t) come first. With showValues() they are followed by one column for each
   other value of the track.
 */
class CTrkPtModel : public QAbstractTableModel {
 public:
  explicit CTrkPtModel(QObject* parent) : QAbstractTableModel(parent) {}

  /** @brief Add the columns for the values of the track with the next setTrack(). */
  void showValues() { withValues = true; }

  /**
     @brief Read the track again

     The model is reset if the number of points or the values of the track changed.
   */
  void setTrack(const CGisItemTrk* track) {
    const qint32 cntPoints = track == nullptr ? 0 : track->getCntTotalPoints();
    const QStringList& newValueKeys = withValues ? otherValues(track) : QStringList();
    if (track == trk && cntPoints == rows && newValueKeys == valueKeys) {
      if (rows > 0) {
        emit dataChanged(index(0, 0), index(rows - 1, columnCount() - 1));
      }
      return;
    }

    beginResetModel();
    trk = track;
    // the views must not see a new number of points or columns before they are told
    rows = cntPoints;
    valueKeys = newValueKeys;
    endResetModel();
  }

  qint32 rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : rows; }
  qint32 columnCount(const QModelIndex& parent = QModelIndex()) const override {
    return parent.isValid() ? 0 : CTableTrk::eColMax + valueKeys.size();
  }
  QVariant headerData(qint32 section, Qt::Orientation orientation, qint32 role) const override;
  QVariant data(const QModelIndex& index, qint32 role) const override;

  /** @brief A name for the column that is the same for all tracks. */
  QString columnKey(qint32 column) const;
  /** @return The column with this key, -1 if the track has no such value. */
  qint32 columnByKey(const QString& key) const;

  bool isInvalid(const CTrackData::trkpt_t& trkpt) const {
    // Use all valid flags as invalid mask. By that only invalid flags for properties with valid points count.
    const quint32 invalidMask = (trk->getAllValidFlags() & CTrackData::trkpt_t::eValidMask) << 16;
    return trkpt.isInvalid(CTrackData::trkpt_t::invalid_e(invalidMask)) && !trkpt.isHidden();
  }

 private:
  /** @brief The values of the track that are not shown by a fixed column. */
  static QStringList otherValues(const CGisItemTrk* track);
  QString text(const CTrackData::trkpt_t& trkpt, qint32 column) const;

  const CGisItemTrk* trk = nullptr;
  qint32 rows = 0;
  bool withValues = false;
  QStringList valueKeys;
};

QString CTrkPtModel::columnKey(qint32 column) const {
  if (column >= CTableTrk::eColMax) {
    return valueKeys[column - CTableTrk::eColMax];
  }

  // In the order of columns_t. The keys are saved in the settings. '#' is no valid character in the name of an
  // extension.
  static const char* const fixed[] = {"#num",   "#time",  "#ele",    "#delta",   "#dist",
                                      "#speed", "#slope", "#ascent", "#descent", "#position"};
  static_assert(std::size(fixed) == CTableTrk::eColMax);
  return fixed[column];
}

qint32 CTrkPtModel::columnByKey(const QString& key) const {
  for (qint32 column = 0; column < columnCount(); column++) {
    if (columnKey(column) == key) {
      return column;
    }
  }
  return -1;
}

QStringList CTrkPtModel::otherValues(const CGisItemTrk* track) {
  if (track == nullptr) {
    return {};
  }

  static const QSet<QString> inFixedColumns = {CKnownExtension::internalEle, CKnownExtension::internalSlope,
                                               CKnownExtension::internalSpeedDist, CKnownExtension::internalSpeedTime,
                                               CKnownExtension::internalProgress};
  QStringList keys = track->getExistingDataSources();
  keys.removeIf([](const QString& key) { return inFixedColumns.contains(key); });
  return keys;
}

QVariant CTrkPtModel::headerData(qint32 section, Qt::Orientation orientation, qint32 role) const {
  if (orientation == Qt::Horizontal && section >= CTableTrk::eColMax && section < columnCount()) {
    const QString& key = valueKeys[section - CTableTrk::eColMax];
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
        const bool isName = CKnownExtension::get(valueKeys[index.column() - CTableTrk::eColMax]).isCategorical();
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
    const QString& key = valueKeys[column - CTableTrk::eColMax];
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

QList<CTableTrk::column_t> CTableTrk::columns;

CTableTrk::CTableTrk(QWidget* parent)
    : QTreeView(parent), INotifyTrk(CGisItemTrk::eVisualTrkPoints), model(new CTrkPtModel(this)) {
  setModel(model);
  setUniformRowHeights(true);
  // a stretched last column is cut to the width of the view
  header()->setStretchLastSection(false);

  connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, &CTableTrk::slotSelectionChanged);
  connect(this, &CTableTrk::doubleClicked, this, &CTableTrk::slotDoubleClicked);
}

CTableTrk::~CTableTrk() {
  if (canSelectColumns) {
    columnsFromHeader();
    saveColumns();
  }

  if (trk != nullptr) {
    trk->unregisterVisual(this);
  }
}

void CTableTrk::enableColumnSelection() {
  canSelectColumns = true;
  model->showValues();
  if (columns.isEmpty()) {
    loadColumns();
  }
  columnsToHeader();

  header()->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(header(), &QHeaderView::customContextMenuRequested, this, &CTableTrk::slotHeaderMenu);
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
    if (!isColumnHidden(column)) {
      widenColumn(column, canSelectColumns ? columnWidth(column) : 0);
    }
  }

  adjustSize();
}

void CTableTrk::updateData() {
  const qint32 row = currentIndex().row();
  const qint32 cntPoints = model->rowCount();
  columnsFromHeader();
  model->setTrack(trk);
  columnsToHeader();

  // new columns reset the model, keep the row selected if the number of points is the same
  if (row >= 0 && !currentIndex().isValid() && model->rowCount() == cntPoints) {
    selectPoint(row);
  }
}

void CTableTrk::loadColumns() {
  SETTINGS;
  cfg.beginGroup("TrackDetails");
  const qint32 size = cfg.beginReadArray("trackPointColumns");
  for (qint32 i = 0; i < size; i++) {
    cfg.setArrayIndex(i);
    const QString& key = cfg.value("key").toString();
    if (!key.isEmpty() && findColumn(key) == nullptr) {
      columns << column_t{key, cfg.value("visible", true).toBool(), cfg.value("width", 0).toInt()};
    }
  }
  cfg.endArray();

  // QMapShack up to V1.23 saved the fixed columns only, by their position
  if (columns.isEmpty() && header()->restoreState(cfg.value("trackPointListState").toByteArray())) {
    header()->setStretchLastSection(false);
    if (header()->count() == model->columnCount()) {
      addMissingColumns();
      columnsFromHeader();
    } else {
      // not saved by a table with the fixed columns, remove the sections it added to the header
      header()->reset();
    }
  }
  cfg.endGroup();
}

void CTableTrk::saveColumns() const {
  SETTINGS;
  cfg.beginGroup("TrackDetails");
  cfg.beginWriteArray("trackPointColumns", columns.size());
  for (qsizetype i = 0; i < columns.size(); i++) {
    cfg.setArrayIndex(i);
    cfg.setValue("key", columns[i].key);
    cfg.setValue("visible", columns[i].isVisible);
    cfg.setValue("width", columns[i].width);
  }
  cfg.endArray();
  cfg.endGroup();
}

CTableTrk::column_t* CTableTrk::findColumn(const QString& key) {
  for (column_t& column : columns) {
    if (column.key == key) {
      return &column;
    }
  }
  return nullptr;
}

void CTableTrk::addMissingColumns() {
  for (qint32 i = 0; i < model->columnCount(); i++) {
    const QString& key = model->columnKey(i);
    if (findColumn(key) == nullptr) {
      columns << column_t{key, i < eColMax, 0};
    }
  }
}

void CTableTrk::columnsFromHeader() {
  if (!canSelectColumns) {
    return;
  }

  QList<column_t> inHeader;
  for (qint32 visual = 0; visual < header()->count(); visual++) {
    const qint32 index = header()->logicalIndex(visual);
    // columnsToHeader() has added all columns of the model to the list
    column_t column = *findColumn(model->columnKey(index));
    if (!isColumnHidden(index)) {
      column.width = columnWidth(index);
    }
    inHeader << column;
  }

  // Put them back in their order. Columns of values the track does not have stay where they are.
  for (column_t& column : columns) {
    if (model->columnByKey(column.key) != -1) {
      column = inHeader.takeFirst();
    }
  }
}

void CTableTrk::columnsToHeader() {
  if (!canSelectColumns) {
    return;
  }
  addMissingColumns();

  qint32 visual = 0;
  for (const column_t& column : std::as_const(columns)) {
    const qint32 index = model->columnByKey(column.key);
    if (index == -1) {
      continue;
    }
    header()->moveSection(header()->visualIndex(index), visual++);

    const bool needsWidening = column.isVisible && (isColumnHidden(index) || column.width == 0);
    setColumnHidden(index, !column.isVisible);
    if (needsWidening) {
      widenColumn(index, column.width);
    } else if (column.isVisible) {
      setColumnWidth(index, column.width);
    }
  }
}

void CTableTrk::widenColumn(qint32 column, qint32 minWidth) {
  // it looks at the first rows only, the last one has the largest number and distance
  resizeColumnToContents(column);
  const qint32 lastWidth = sizeHintForIndex(model->index(model->rowCount() - 1, column)).width();
  qint32 width = qMax(minWidth, qMax(lastWidth, columnWidth(column)));

  // the names of surfaces and way types can arrive later
  const qint32 margin = 2 * (style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, this) + 1);
  const QList<CKnownExtension::category_t>& categories = CKnownExtension::get(model->columnKey(column)).categories;
  for (const CKnownExtension::category_t& category : categories) {
    width = qMax(width, fontMetrics().horizontalAdvance(category.name) + margin);
  }
  setColumnWidth(column, width);
}

void CTableTrk::slotHeaderMenu(const QPoint& pos) {
  QMenu menu(this);

  // the number of the point always stays, a header without a column has no menu
  for (qint32 column = eColNum + 1; column < model->columnCount(); column++) {
    if (column == eColMax) {
      menu.addSeparator();
    }
    const qint32 role = column < eColMax ? Qt::DisplayRole : Qt::ToolTipRole;
    QAction* action = menu.addAction(model->headerData(column, Qt::Horizontal, role).toString());
    action->setCheckable(true);
    action->setChecked(!isColumnHidden(column));

    // the columns of the track can change while the menu is open
    const QString& key = model->columnKey(column);
    connect(action, &QAction::toggled, this, [this, key](bool checked) {
      columnsFromHeader();
      findColumn(key)->isVisible = checked;
      columnsToHeader();
      saveColumns();
    });
  }

  menu.exec(header()->viewport()->mapToGlobal(pos));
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

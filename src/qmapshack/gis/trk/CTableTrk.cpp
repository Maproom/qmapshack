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
#include <array>

#include "canvas/CCanvas.h"
#include "gis/CGisWorkspace.h"
#include "gis/proj_x.h"
#include "gis/trk/CActivityTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "gis/trk/CTrkScenario.h"
#include "helpers/CElevationDialog.h"
#include "theme/CUiTheme.h"
#include "units/IUnit.h"

static constexpr const char* kRangeOwner = "CTableTrk";

/**
   The points of a track that match the filter. Use pointIndex() to get from a row to the index within the complete
   track.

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

     The model is reset if the number of points, the points matching the filter or the values of the track changed.
   */
  void setTrack(const CGisItemTrk* track) {
    const qint32 newCntPoints = track == nullptr ? 0 : track->getCntTotalPoints();
    const QList<qint32>& newPoints = matchingPoints(track, filter);
    const QStringList& newValueKeys = withValues ? otherValues(track) : QStringList();
    if (track == trk && newCntPoints == cntPoints && newPoints == points && newValueKeys == valueKeys) {
      if (!points.isEmpty()) {
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1));
      }
      return;
    }

    beginResetModel();
    trk = track;
    // the views must not see a new number of points or columns before they are told
    cntPoints = newCntPoints;
    points = newPoints;
    valueKeys = newValueKeys;
    endResetModel();
  }

  /** @brief Show the points matching the filter with the next setTrack(). */
  void setFilter(CTableTrk::filter_e newFilter) { filter = newFilter; }

  /** @return The number of points of the track, also those that don't match the filter. */
  qint32 getCntPoints() const { return cntPoints; }
  /** @return The index within the complete track, NOIDX if there is no such row. */
  qint32 pointIndex(qint32 row) const { return points.value(row, NOIDX); }
  /** @return The row of the point. If it does not match the filter the row of the next one, rowCount() at the end. */
  qint32 rowByPoint(qint32 idxTotal) const {
    return std::lower_bound(points.cbegin(), points.cend(), idxTotal) - points.cbegin();
  }

  qint32 rowCount(const QModelIndex& parent = QModelIndex()) const override {
    return parent.isValid() ? 0 : points.size();
  }
  qint32 columnCount(const QModelIndex& parent = QModelIndex()) const override {
    return parent.isValid() ? 0 : CTableTrk::eColMax + valueKeys.size();
  }
  QVariant headerData(qint32 section, Qt::Orientation orientation, qint32 role) const override;
  QVariant data(const QModelIndex& index, qint32 role) const override;

  /** @brief A name for the column that is the same for all tracks. */
  QString columnKey(qint32 column) const;
  /** @return The column with this key, -1 if the track has no such value. */
  qint32 columnByKey(const QString& key) const;

  /** @return The indices of the points matching the filter within the complete track, ascending. */
  static QList<qint32> matchingPoints(const CGisItemTrk* track, CTableTrk::filter_e filter);

  static bool isInvalid(const CGisItemTrk& track, const CTrackData::trkpt_t& trkpt) {
    // Use all valid flags as invalid mask. By that only invalid flags for properties with valid points count.
    const quint32 invalidMask = (track.getAllValidFlags() & CTrackData::trkpt_t::eValidMask) << 16;
    return trkpt.isInvalid(CTrackData::trkpt_t::invalid_e(invalidMask)) && !trkpt.isHidden();
  }

 private:
  /** @brief The values of the track that are not shown by a fixed column. */
  static QStringList otherValues(const CGisItemTrk* track);
  QString text(const CTrackData::trkpt_t& trkpt, qint32 column) const;

  const CGisItemTrk* trk = nullptr;
  CTableTrk::filter_e filter = CTableTrk::eFilterVisible;
  qint32 cntPoints = 0;
  QList<qint32> points; /**< for each row the index within the complete track, ascending */
  bool withValues = false;
  QStringList valueKeys;
};

QString CTrkPtModel::columnKey(qint32 column) const {
  if (column >= CTableTrk::eColMax) {
    return valueKeys[column - CTableTrk::eColMax];
  }

  // in the order of columns_t; '#' is no valid character in the name of an extension
  static constexpr std::array keys = {"#num",   "#time",  "#ele",    "#delta",   "#dist",
                                      "#speed", "#slope", "#ascent", "#descent", "#position"};
  static_assert(keys.size() == CTableTrk::eColMax);
  return keys[column];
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

QList<qint32> CTrkPtModel::matchingPoints(const CGisItemTrk* track, CTableTrk::filter_e filter) {
  if (track == nullptr) {
    return {};
  }

  auto matches = [track, filter](const CTrackData::trkpt_t& trkpt) {
    switch (filter) {
      case CTableTrk::eFilterAll:
        return true;
      case CTableTrk::eFilterVisible:
        return !trkpt.isHidden();
      case CTableTrk::eFilterHidden:
        return trkpt.isHidden();
      case CTableTrk::eFilterInvalid:
        return isInvalid(*track, trkpt);
      case CTableTrk::eFilterDesc:
        return !trkpt.desc.isEmpty();
    }
    return true;
  };

  QList<qint32> indices;
  for (const CTrackData::trkpt_t& trkpt : track->getTrackData()) {
    if (matches(trkpt)) {
      indices << trkpt.idxTotal;
    }
  }
  return indices;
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
  const CTrackData::trkpt_t* trkpt = (trk == nullptr || !index.isValid())
                                         ? nullptr
                                         : trk->getTrackData().getTrkPtByTotalIndex(pointIndex(index.row()));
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
      if (isInvalid(*trk, *trkpt)) {
        return CUiTheme::background(CUiTheme::Role::eError);
      }
      break;

    case Qt::ForegroundRole:
      if (isInvalid(*trk, *trkpt)) {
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

CTableTrk::CTableTrk(QWidget* parent)
    : QTreeView(parent), INotifyTrk(CGisItemTrk::eVisualTrkPoints), model(new CTrkPtModel(this)) {
  setModel(model);
  setUniformRowHeights(true);
  // a stretched last column is cut to the width of the view
  header()->setStretchLastSection(false);

  connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, &CTableTrk::slotSelectionChanged);
  // a click on the only selected row ends a range with points that do not match the filter
  connect(this, &CTableTrk::clicked, this, &CTableTrk::slotSelectionChanged);
  connect(this, &CTableTrk::doubleClicked, this, &CTableTrk::slotDoubleClicked);
}

CTableTrk::~CTableTrk() {
  if (trk != nullptr) {
    trk->unregisterVisual(this);
    if (ownsRange) {
      trk->setMode(CGisItemTrk::eModeNormal, kRangeOwner);
    }
  }
}

void CTableTrk::enableColumnSelection() {
  canSelectColumns = true;
  model->showValues();
  setColumns(CTrkScenario::defaultPointColumns());

  header()->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(header(), &QHeaderView::customContextMenuRequested, this, &CTableTrk::slotHeaderMenu);
  connect(header(), &QHeaderView::sectionMoved, this, [this]() {
    if (!isSettingHeader) {
      columnsFromHeader();
      emit sigColumnsChanged(visibleColumns());
    }
  });
}

void CTableTrk::enableContextMenu() {
  setContextMenuPolicy(Qt::CustomContextMenu);
  connect(this, &CTableTrk::customContextMenuRequested, this, &CTableTrk::slotContextMenu);
}

void CTableTrk::setColumns(const QStringList& keys) {
  // hidden columns keep their place then
  if (keys == visibleColumns()) {
    return;
  }
  if (!columns.isEmpty()) {
    columnsFromHeader();
  }
  const QList<column_t> before = columns;
  columns.clear();
  for (const QString& key : keys) {
    const auto it = std::find_if(before.cbegin(), before.cend(), [&key](const column_t& c) { return c.key == key; });
    columns << column_t{key, true, it == before.cend() ? 0 : it->width};
  }
  columnsToHeader();
}

void CTableTrk::showTopItem() { scrollToTop(); }

void CTableTrk::showNextInvalid() {
  const qint32 N = model->rowCount();
  for (qint32 row = currentIndex().row() + 1; row < N; row++) {
    const CTrackData::trkpt_t* trkpt = trk->getTrackData().getTrkPtByTotalIndex(model->pointIndex(row));
    if (trkpt != nullptr && CTrkPtModel::isInvalid(*trk, *trkpt)) {
      scrollTo(model->index(row, eColNum), QAbstractItemView::PositionAtCenter);
      break;
    }
  }
}

void CTableTrk::setFilter(filter_e filter) {
  const qint32 idxTotal = selectedPoint();
  model->setFilter(filter);
  updateData();
  // updateData() selects the next point if this one does not match, after a change of the filter select nothing
  if (!selectRange()) {
    selectPoint(idxTotal);
  }
}

qint32 CTableTrk::getCntPoints(filter_e filter) const { return CTrkPtModel::matchingPoints(trk, filter).size(); }

qint32 CTableTrk::selectedPoint() const {
  // if the table gets the focus Qt makes the first row the current one without selecting it
  return selectionModel()->isSelected(currentIndex()) ? model->pointIndex(currentIndex().row()) : NOIDX;
}

void CTableTrk::selectPoint(qint32 idxTotal) {
  // a point that does not match the filter has no row, select nothing
  selectRow(indexByPoint(idxTotal).row());
}

QModelIndex CTableTrk::indexByPoint(qint32 idxTotal) const {
  const qint32 row = model->rowByPoint(idxTotal);
  return model->pointIndex(row) == idxTotal ? model->index(row, eColNum) : QModelIndex();
}

void CTableTrk::setMouseFocus(const CTrackData::trkpt_t* pt) {
  idxMouseFocus = pt == nullptr ? NOIDX : pt->idxTotal;

  // rows selected in the table must not move away from the mouse
  if (!isSyncing) {
    // scrollTo() also scrolls sideways to the first column
    const qint32 posX = horizontalScrollBar()->value();
    scrollTo(indexByPoint(idxMouseFocus), PositionAtCenter);
    horizontalScrollBar()->setValue(posX);
  }

  viewport()->update();
}

void CTableTrk::setMouseRangeFocus(const CTrackData::trkpt_t* /*pt1*/, const CTrackData::trkpt_t* /*pt2*/) {
  if (isSyncing || selectRange()) {
    return;
  }

  // a step in the history drops the range, but the track stays in range mode
  if (ownsRange) {
    // setMode() calls this function again
    ownsRange = false;
    trk->setMode(CGisItemTrk::eModeNormal, kRangeOwner);
  }

  // the range is gone, a single row is the selected point and stays
  if (selectionModel()->selectedRows().size() > 1) {
    selectRow(-1);
  }
}

bool CTableTrk::selectRange() {
  qint32 idx1 = NOIDX;
  qint32 idx2 = NOIDX;
  if (trk != nullptr) {
    trk->getMouseRange(idx1, idx2, true);
  }
  if (idx1 == idx2) {
    return false;
  }

  // the ends of the range can be points that do not match the filter
  const QModelIndex& first = model->index(model->rowByPoint(idx1), eColNum);
  const QModelIndex& last = model->index(model->rowByPoint(idx2 + 1) - 1, eColNum);
  const bool hasRows = first.isValid() && last.isValid() && first.row() <= last.row();

  const QScopedValueRollback<bool> guard(isSyncing, true);
  selectionModel()->select(hasRows ? QItemSelection(first, last) : QItemSelection(),
                           QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
  return true;
}

void CTableTrk::drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
  QTreeView::drawRow(painter, option, index);

  // a frame keeps the colors of invalid, hidden and selected points
  if (idxMouseFocus != NOIDX && model->pointIndex(index.row()) == idxMouseFocus) {
    painter->setPen(palette().color(QPalette::Highlight));
    painter->drawRect(option.rect.adjusted(0, 0, -1, -1));
  }
}

void CTableTrk::selectRow(qint32 row) {
  const QScopedValueRollback<bool> guard(isSyncing, true);
  setCurrentIndex(model->index(row, eColNum));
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

  // the widths can be too small for the values of this track
  for (qint32 column = 0; column < model->columnCount(); column++) {
    if (!isColumnHidden(column)) {
      widenColumn(column, canSelectColumns ? columnWidth(column) : 0);
    }
  }

  adjustSize();
}

void CTableTrk::updateData() {
  const qint32 idxTotal = selectedPoint();
  const qint32 cntPoints = model->getCntPoints();
  columnsFromHeader();
  model->setTrack(trk);
  columnsToHeader();

  if (model->getCntPoints() != cntPoints) {
    idxMouseFocus = NOIDX;
  }

  // New columns or rows reset the model. Keep the point selected if the number of points is the same. If it does not
  // match the filter anymore take the next one, at the end of the table the last one.
  if (idxTotal != NOIDX && !currentIndex().isValid() && model->getCntPoints() == cntPoints) {
    selectRow(qMin(model->rowByPoint(idxTotal), model->rowCount() - 1));
  }
  selectRange();
  emit sigUpdated();
}

QStringList CTableTrk::visibleColumns() const {
  QStringList keys;
  for (const column_t& column : columns) {
    if (column.isVisible) {
      keys << column.key;
    }
  }
  return keys;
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
    if (findColumn(key) != nullptr) {
      continue;
    }
    const QString& keyBefore = (i == 0) ? QString() : model->columnKey(i - 1);
    const auto it = std::find_if(columns.cbegin(), columns.cend(),
                                 [&keyBefore](const column_t& column) { return column.key == keyBefore; });
    // only the number of the point is shown without being selected
    columns.insert(it == columns.cend() ? columns.cbegin() : it + 1, column_t{key, i == eColNum, 0});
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

  isSettingHeader = true;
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
  isSettingHeader = false;
}

void CTableTrk::widenColumn(qint32 column, qint32 minWidth) {
  // It looks at the first rows only. Without a filter the last one has the largest number and distance. Points that
  // don't match the filter are not measured.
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
      emit sigColumnsChanged(visibleColumns());
    });
  }

  menu.exec(header()->viewport()->mapToGlobal(pos));
}

void CTableTrk::slotContextMenu(const QPoint& pos) {
  if (trk == nullptr || !indexAt(pos).isValid()) {
    return;
  }
  if (trk->isRangeSelected()) {
    showRangeMenu(pos);
    return;
  }
  const qint32 idx = selectedPoint();
  const CTrackData::trkpt_t* trkpt = trk->getTrackData().getTrkPtByTotalIndex(idx);
  if (trkpt == nullptr) {
    return;
  }
  const QPointF& coord = {trkpt->lon, trkpt->lat};
  // in range mode the track refuses a point clicked elsewhere
  const bool canChangePoint = !trk->isReadOnly() && trk->getMode() == CGisItemTrk::eModeNormal;

  QMenu menu(this);
  menu.addAction(QIcon("://icons/AddWpt.svgt"), tr("Add Waypoint"), this, [coord]() {
    CGisWorkspace::self().addWptByPos(coord);
    CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
  });
  QAction* actionInfo =
      menu.addAction(QIcon("://icons/AddPointInfo.svgt"), tr("Add Trackpoint Info"), this, [this, idx]() {
        trk->setMouseFocusByTotalIndex(idx, CGisItemTrk::eFocusMouseClick, kRangeOwner);
        CGisWorkspace::self().addTrkInfoByKey(trk->getKey());
        CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
      });
  // the track refuses an info for a hidden point
  actionInfo->setEnabled(canChangePoint && !trkpt->isHidden());
  QAction* actionCut = menu.addAction(QIcon("://icons/TrkCut.svgt"), tr("Cut Track..."), this, [this, idx]() {
    trk->setMouseFocusByTotalIndex(idx, CGisItemTrk::eFocusMouseClick, kRangeOwner);
    // by event: the cut may delete the track, and this table with it
    CGisWorkspace::self().postEventForWks(new CEvtA2WCutTrk(trk->getKey()));
  });
  actionCut->setEnabled(canChangePoint);

  // the track hides and shows ranges only: use a range of one point
  const auto changePoint = [this, idx](void (CGisItemTrk::*change)()) {
    QMutexLocker lock(&IGisItem::mutexItems);
    if (trk->setMode(CGisItemTrk::eModeRange, kRangeOwner)) {
      trk->setMouseRangeByTotalIndex(idx, idx, kRangeOwner);
      (trk->*change)();
      trk->setMode(CGisItemTrk::eModeNormal, kRangeOwner);
    }
  };
  menu.addSeparator();
  QAction* actionHide = menu.addAction(QIcon("://icons/PointHide.svgt"), tr("Hide Points"), this,
                                       [changePoint]() { changePoint(&CGisItemTrk::hideSelectedPoints); });
  // the track never hides a point with an info, a waypoint or a change of the activity, nor its ends
  const bool canHide = !trkpt->isHidden() && !trkpt->hasFlag(CTrackData::trkpt_t::eFlagActivity) &&
                       trkpt->desc.isEmpty() && trkpt->keyWpt.item.isEmpty();
  actionHide->setEnabled(canChangePoint && canHide);
  QAction* actionShow = menu.addAction(QIcon("://icons/PointShow.svgt"), tr("Show Points"), this,
                                       [changePoint]() { changePoint(&CGisItemTrk::showSelectedPoints); });
  actionShow->setEnabled(canChangePoint && trkpt->isHidden());

  menu.exec(viewport()->mapToGlobal(pos));
}

void CTableTrk::showRangeMenu(const QPoint& pos) {
  const bool canChange = !trk->isReadOnly();

  QMenu menu(this);
  QAction* actionHide = menu.addAction(QIcon("://icons/PointHide.svgt"), tr("Hide Points"), this, [this]() {
    QMutexLocker lock(&IGisItem::mutexItems);
    trk->hideSelectedPoints();
  });
  actionHide->setEnabled(canChange);
  QAction* actionShow = menu.addAction(QIcon("://icons/PointShow.svgt"), tr("Show Points"), this, [this]() {
    QMutexLocker lock(&IGisItem::mutexItems);
    trk->showSelectedPoints();
  });
  actionShow->setEnabled(canChange);
  QMenu* menuActivity = CActivityTrk::getMenu(trk->getKey(), &menu);
  menuActivity->setTitle(tr("Set Activity"));
  menuActivity->setEnabled(canChange);
  menu.addMenu(menuActivity);
  menu.addAction(QIcon("://icons/Copy.svgt"), tr("Copy as New Track..."), this,
                 [this]() { trk->copySelectedPoints(); });
  menu.addSeparator();
  // the range ends after each action, this one does nothing else
  menu.addAction(QIcon("://icons/SelectReset.svgt"), tr("Reset Range"))->setEnabled(ownsRange);

  if (menu.exec(viewport()->mapToGlobal(pos)) != nullptr) {
    // the track refuses it for a range selected in a graph or on the map
    trk->setMode(CGisItemTrk::eModeNormal, kRangeOwner);
    CCanvas::triggerCompleteUpdate(CCanvas::eRedrawGis);
  }
}

void CTableTrk::slotSelectionChanged() {
  if (isSyncing) {
    return;
  }

  // a range selected in a graph or on the map can't be changed here, show it again
  if (!ownsRange && selectRange()) {
    return;
  }

  const QScopedValueRollback<bool> guard(isSyncing, true);

  // the selection mode allows connected rows only
  const QItemSelection& selection = selectionModel()->selection();
  const qint32 first = selection.isEmpty() ? -1 : selection.first().top();
  const qint32 last = selection.isEmpty() ? -1 : selection.first().bottom();

  if (first != last) {
    ownsRange = ownsRange || trk->setMode(CGisItemTrk::eModeRange, kRangeOwner);
    if (ownsRange) {
      trk->setMouseRangeByTotalIndex(model->pointIndex(first), model->pointIndex(last), kRangeOwner);
    } else {
      clearSelection();
    }
    return;
  }

  if (ownsRange) {
    trk->setMode(CGisItemTrk::eModeNormal, kRangeOwner);
    ownsRange = false;
  }
  if (first != -1) {
    trk->setMouseFocusByTotalIndex(model->pointIndex(first), CGisItemTrk::eFocusMouseMove, kRangeOwner);
  }
}

void CTableTrk::slotDoubleClicked(const QModelIndex& index) {
  const qint32 idx = model->pointIndex(index.row());
  const CTrackData::trkpt_t* trkpt = trk->getTrackData().getTrkPtByTotalIndex(idx);
  if (trk->isReadOnly() || index.column() != eColEle || trkpt == nullptr) {
    return;
  }

  const qint32 ele = trk->getElevation(idx);
  QVariant var(ele);
  CElevationDialog dlg(this, var, ele, {trkpt->lon, trkpt->lat});

  if (dlg.exec() == QDialog::Accepted) {
    trk->setElevation(idx, var.toInt());
  }
}

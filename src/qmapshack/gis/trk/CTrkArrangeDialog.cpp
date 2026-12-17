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

#include "gis/trk/CTrkArrangeDialog.h"

#include <QApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QSignalBlocker>
#include <algorithm>
#include <numeric>

#include "gis/trk/CGisItemTrk.h"
#include "plot/CPlotController.h"
#include "plot/CPlotSetupDialog.h"
#include "theme/CUiTheme.h"

using Part = CTrkScenario::Part;

namespace {
/** Share of the highlight colour in the background of a part */
constexpr qreal kPartTint = 0.2;
/** Distance from the edge of a part within which it can be dragged, logical pixels */
constexpr qint32 kGrip = 6;

Qt::CursorShape cursorOf(Qt::Edges edges) {
  if ((edges == (Qt::LeftEdge | Qt::TopEdge)) || (edges == (Qt::RightEdge | Qt::BottomEdge))) {
    return Qt::SizeFDiagCursor;
  }
  if ((edges == (Qt::RightEdge | Qt::TopEdge)) || (edges == (Qt::LeftEdge | Qt::BottomEdge))) {
    return Qt::SizeBDiagCursor;
  }
  return (edges & (Qt::LeftEdge | Qt::RightEdge)) ? Qt::SizeHorCursor : Qt::SizeVerCursor;
}

/** @return the section at @p pos, the closest one if it is outside */
qint32 sectionAt(const QHeaderView& header, qint32 pos) {
  return header.logicalIndexAt(qBound(0, pos, header.length() - 1));
}

/** @return the number of the line between the sections closest to @p pos, 0 is the one before the first section */
qint32 lineAt(const QHeaderView& header, qint32 pos) {
  qint32 line = 0;
  while ((line < header.count()) && (pos > header.sectionViewportPosition(line) + header.sectionSize(line) / 2)) {
    line++;
  }
  return line;
}

QColor mixed(const QColor& c1, const QColor& c2, qreal share2) {
  const auto mix = [share2](qreal v1, qreal v2) { return v1 * (1 - share2) + v2 * share2; };
  return QColor::fromRgbF(mix(c1.redF(), c2.redF()), mix(c1.greenF(), c2.greenF()), mix(c1.blueF(), c2.blueF()));
}

void shareSize(QHeaderView& header, const QList<qint32>& stretches, qint32 size) {
  const qint32 sum = std::accumulate(stretches.cbegin(), stretches.cend(), 0);
  qint32 sumBefore = 0;
  for (qint32 i = 0; i < stretches.size(); i++) {
    const qint32 sumAfter = sumBefore + stretches[i];
    // from the edges, so that the rounding does not add up
    header.resizeSection(i, size * sumAfter / sum - size * sumBefore / sum);
    sumBefore = sumAfter;
  }
}
}  // namespace

CTrkArrangeDialog::CTrkArrangeDialog(const CGisItemTrk& trk, const CTrkScenario& newScenario, QWidget* parent)
    : QDialog(parent), trk(trk), scenario(newScenario), menuPlace(new QMenu(this)) {
  setupUi(this);

  for (QSpinBox* spin : {spinRows, spinColumns}) {
    spin->setRange(1, CTrkScenario::kMaxCount);
  }
  for (QHeaderView* header : {tableGrid->horizontalHeader(), tableGrid->verticalHeader()}) {
    header->setMinimumSectionSize(1);
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setDefaultAlignment(Qt::AlignCenter);
    // the table would fit the section to its text
    disconnect(header, &QHeaderView::sectionHandleDoubleClicked, tableGrid, nullptr);
    connect(header, &QHeaderView::sectionResized, this,
            [this, header](int idx, int /*sizeOld*/, int sizeNew) { changeStretch(*header, idx, sizeNew); });
  }
  tableGrid->installEventFilter(this);
  tableGrid->viewport()->installEventFilter(this);
  tableGrid->viewport()->setMouseTracking(true);
  pushPlace->setMenu(menuPlace);

  connect(spinRows, &QSpinBox::valueChanged, this, &CTrkArrangeDialog::changeRows);
  connect(spinColumns, &QSpinBox::valueChanged, this, &CTrkArrangeDialog::changeColumns);
  connect(checkReadout, &QCheckBox::toggled, this, [this](bool on) {
    CTrkScenario changed = scenario;
    changed.setReadoutShown(on);
    applyChange(changed, selectedCells());
  });
  connect(menuPlace, &QMenu::aboutToShow, this, &CTrkArrangeDialog::fillMenuPlace);
  connect(pushEditGraph, &QPushButton::clicked, this, &CTrkArrangeDialog::editGraph);
  connect(pushTakeOut, &QPushButton::clicked, this, &CTrkArrangeDialog::takeOutPart);
  connect(tableGrid, &QTableWidget::itemSelectionChanged, this, &CTrkArrangeDialog::updateButtons);
  connect(tableGrid, &QTableWidget::customContextMenuRequested, this, &CTrkArrangeDialog::showMenu);
  connect(tableGrid, &QTableWidget::cellDoubleClicked, this, &CTrkArrangeDialog::popupMenuPlace);
  connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

  updateUi();
}

bool CTrkArrangeDialog::eventFilter(QObject* obj, QEvent* e) {
  if (obj == tableGrid->viewport()) {
    switch (e->type()) {
      case QEvent::Resize:
        updateSections();
        break;
      case QEvent::MouseButtonPress:
      case QEvent::MouseMove:
      case QEvent::MouseButtonRelease:
        if (handleMouse(*static_cast<QMouseEvent*>(e))) {
          return true;
        }
        break;
      case QEvent::MouseButtonDblClick: {
        // the table did not get the click before, and would take this one for it
        const QMouseEvent* event = static_cast<QMouseEvent*>(e);
        if ((event->button() == Qt::LeftButton) && (partAt(event->position().toPoint()) >= 0)) {
          QMetaObject::invokeMethod(this, &CTrkArrangeDialog::editGraph, Qt::QueuedConnection);
          return true;
        }
        break;
      }
      default:
        break;
    }
  } else if ((obj == tableGrid) && (e->type() == QEvent::KeyPress) && handleKey(*static_cast<QKeyEvent*>(e))) {
    return true;
  }
  return QDialog::eventFilter(obj, e);
}

void CTrkArrangeDialog::changeEvent(QEvent* e) {
  QDialog::changeEvent(e);
  if (CUiTheme::isPaletteChange(e)) {
    const QRect& cells = selectedCells();
    updateUi();
    selectCells(cells);
  }
}

void CTrkArrangeDialog::keyPressEvent(QKeyEvent* e) {
  if ((e->key() == Qt::Key_Return) || (e->key() == Qt::Key_Enter)) {
    // ends the input of a number, not the dialog
    return;
  }
  if ((e->key() == Qt::Key_Escape) && drag.has_value()) {
    const drag_t aborted = *drag;
    drag.reset();
    applyChange(aborted.scenarioBefore, aborted.scenarioBefore.parts()[aborted.idx].cells);
    return;
  }
  QDialog::keyPressEvent(e);
}

QString CTrkArrangeDialog::partName(Part part) {
  switch (part) {
    case Part::eMap:
      return tr("Map");
    case Part::eSummary:
      return tr("Summary");
    case Part::eActivities:
      return tr("Activities");
    case Part::eComment:
      return tr("Comment");
    case Part::eSurface:
      return tr("Surface");
    case Part::ePointInfo:
      return tr("Track point information");
    case Part::ePoints:
      return tr("Track points");
    case Part::eGraph:
      break;
  }
  return tr("Graph");
}

QString CTrkArrangeDialog::partName(const CTrkScenario::part_t& part) {
  if (part.type != Part::eGraph) {
    return partName(part.type);
  }
  QStringList names;
  for (const CPlotSetup::value_t& value : part.setup.values) {
    names << CPlotController::valueName(value.key);
  }
  return names.isEmpty() ? tr("Graph %1").arg(part.graphId)
                         : tr("Graph %1: %2").arg(part.graphId).arg(names.join(", "));
}

QString CTrkArrangeDialog::partNames(const QRect& cells) const {
  QStringList names;
  for (const CTrkScenario::part_t& part : scenario.parts()) {
    if (part.cells.intersects(cells)) {
      names << QString("\"%1\"").arg(partName(part));
    }
  }
  return names.join(", ");
}

QRect CTrkArrangeDialog::selectedCells() const {
  QRect cells;
  const QList<QTableWidgetSelectionRange>& ranges = tableGrid->selectedRanges();
  for (const QTableWidgetSelectionRange& range : ranges) {
    cells |= QRect(range.leftColumn(), range.topRow(), range.columnCount(), range.rowCount());
  }
  for (bool isLarger = true; isLarger;) {
    isLarger = false;
    for (const CTrkScenario::part_t& part : scenario.parts()) {
      if (cells.intersects(part.cells) && !cells.contains(part.cells)) {
        cells |= part.cells;
        isLarger = true;
      }
    }
  }
  return cells;
}

qsizetype CTrkArrangeDialog::selectedPart() const {
  const QRect& cells = selectedCells();
  const qsizetype idx = scenario.indexAt(cells.top(), cells.left());
  return (idx >= 0) && (scenario.parts()[idx].cells == cells) ? idx : -1;
}

void CTrkArrangeDialog::selectCells(const QRect& cells) {
  tableGrid->clearSelection();
  if (cells.isValid()) {
    tableGrid->setCurrentCell(cells.top(), cells.left(), QItemSelectionModel::NoUpdate);
    tableGrid->setRangeSelected({cells.top(), cells.left(), cells.bottom(), cells.right()}, true);
  }
}

void CTrkArrangeDialog::applyChange(const CTrkScenario& changed, const QRect& cells) {
  const bool isChanged = changed != scenario;
  scenario = changed;
  updateUi();
  selectCells(cells);
  if (isChanged) {
    emit sigChanged(scenario);
  }
}

void CTrkArrangeDialog::changeRows(qint32 count) {
  const qint32 min = scenario.minRows();
  CTrkScenario changed = scenario;
  changed.setRows(qMax(count, min));
  applyChange(changed, {});
  if (count < min) {
    labelBlocked->setText(tr("Row %1 is in use. Make smaller or take out: %2")
                              .arg(min)
                              .arg(partNames({0, min - 1, scenario.columns(), 1})));
  }
}

void CTrkArrangeDialog::changeColumns(qint32 count) {
  const qint32 min = scenario.minColumns();
  CTrkScenario changed = scenario;
  changed.setColumns(qMax(count, min));
  applyChange(changed, {});
  if (count < min) {
    labelBlocked->setText(tr("Column %1 is in use. Make smaller or take out: %2")
                              .arg(min)
                              .arg(partNames({min - 1, 0, 1, scenario.rows()})));
  }
}

void CTrkArrangeDialog::changeStretch(const QHeaderView& header, qint32 idx, qint32 size) {
  if (updatingSections) {
    return;
  }
  const bool isRow = &header == tableGrid->verticalHeader();
  const QList<qint32>& stretches = isRow ? scenario.rowStretch() : scenario.columnStretch();
  const qint32 sizeAll = isRow ? tableGrid->viewport()->height() : tableGrid->viewport()->width();
  const qint32 neighbour = (idx + 1 < stretches.size()) ? idx + 1 : idx - 1;
  if ((neighbour < 0) || (sizeAll <= 0)) {
    updateSections();
    return;
  }

  const qint32 both = stretches[idx] + stretches[neighbour];
  const qint32 sum = std::accumulate(stretches.cbegin(), stretches.cend(), 0);
  const qint32 stretch = qBound(1, qRound(qreal(size) * sum / sizeAll), both - 1);
  if (isRow) {
    scenario.setRowStretch(idx, stretch);
    scenario.setRowStretch(neighbour, both - stretch);
  } else {
    scenario.setColumnStretch(idx, stretch);
    scenario.setColumnStretch(neighbour, both - stretch);
  }
  updateSections();
  emit sigChanged(scenario);
}

void CTrkArrangeDialog::editGraph() {
  const qsizetype idx = selectedPart();
  if ((idx < 0) || (scenario.parts()[idx].type != Part::eGraph)) {
    return;
  }
  const CTrkScenario scenarioBefore = scenario;
  const CTrkScenario::part_t part = scenario.parts()[idx];

  const QPointer<CPlotSetupDialog> dlg = new CPlotSetupDialog(trk, part.setup, this);
  connect(dlg, &CPlotSetupDialog::sigChanged, this, [this, part](const CPlotSetup& setup) {
    CTrkScenario changed = scenario;
    changed.setGraphSetup(part.graphId, setup);
    applyChange(changed, part.cells);
  });
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }
  delete dlg;
  if (!isAccepted) {
    applyChange(scenarioBefore, part.cells);
  }
}

qsizetype CTrkArrangeDialog::partAt(const QPoint& pos) const {
  const QModelIndex& index = tableGrid->indexAt(pos);
  return scenario.indexAt(index.row(), index.column());
}

Qt::Edges CTrkArrangeDialog::edgesAt(const QPoint& pos) const {
  if (partAt(pos) < 0) {
    return {};
  }
  // the one of the whole part, as its cells are a span
  const QRect& rect = tableGrid->visualRect(tableGrid->indexAt(pos));
  // a small part keeps a place in the middle to click at
  const qint32 gripX = qMin(kGrip, rect.width() / 4);
  const qint32 gripY = qMin(kGrip, rect.height() / 4);
  Qt::Edges edges;
  edges.setFlag(Qt::LeftEdge, pos.x() < rect.left() + gripX);
  edges.setFlag(Qt::RightEdge, pos.x() > rect.right() - gripX);
  edges.setFlag(Qt::TopEdge, pos.y() < rect.top() + gripY);
  edges.setFlag(Qt::BottomEdge, pos.y() > rect.bottom() - gripY);
  return edges;
}

void CTrkArrangeDialog::updateCursor(const QPoint& pos) {
  const Qt::Edges edges = edgesAt(pos);
  if (edges != Qt::Edges()) {
    tableGrid->viewport()->setCursor(cursorOf(edges));
  } else {
    tableGrid->viewport()->setCursor((partAt(pos) >= 0) ? Qt::OpenHandCursor : Qt::ArrowCursor);
  }
}

bool CTrkArrangeDialog::handleMouse(const QMouseEvent& e) {
  const QPoint& pos = e.position().toPoint();

  if (e.type() == QEvent::MouseButtonPress) {
    const qsizetype idx = partAt(pos);
    if (drag.has_value() || (e.button() != Qt::LeftButton) || (idx < 0)) {
      return drag.has_value();
    }
    drag = {scenario, idx, edgesAt(pos), pos};
    if (drag->edges == Qt::Edges()) {
      tableGrid->viewport()->setCursor(Qt::ClosedHandCursor);
    }
    tableGrid->setFocus();
    selectCells(scenario.parts()[idx].cells);
    return true;
  }

  if ((e.type() == QEvent::MouseMove) && !(e.buttons() & Qt::LeftButton)) {
    // the release went elsewhere
    drag.reset();
  }

  if (!drag.has_value()) {
    if (e.buttons() == Qt::NoButton) {
      updateCursor(pos);
    }
    return false;
  }

  if (e.type() == QEvent::MouseButtonRelease) {
    if (e.button() == Qt::LeftButton) {
      drag.reset();
      updateCursor(pos);
    }
    return true;
  }

  const QHeaderView& columns = *tableGrid->horizontalHeader();
  const QHeaderView& rows = *tableGrid->verticalHeader();
  const qsizetype idx = drag->idx;
  CTrkScenario changed = drag->scenarioBefore;
  QRect cells = changed.parts()[idx].cells;

  if (drag->edges == Qt::Edges()) {
    const qint32 column = sectionAt(columns, pos.x());
    const qint32 row = sectionAt(rows, pos.y());
    if ((pos - drag->pos).manhattanLength() >= QApplication::startDragDistance()) {
      cells.translate(column - sectionAt(columns, drag->pos.x()), row - sectionAt(rows, drag->pos.y()));
      cells.moveLeft(qBound(0, cells.left(), changed.columns() - cells.width()));
      cells.moveTop(qBound(0, cells.top(), changed.rows() - cells.height()));
    }
    if (!changed.move(idx, cells)) {
      const qsizetype idxOther = changed.indexAt(row, column);
      if (idxOther < 0) {
        // too few empty cells, it stays where it was last
        return true;
      }
      changed.swap(idx, idxOther);
    }
  } else {
    if (drag->edges & Qt::LeftEdge) {
      cells.setLeft(lineAt(columns, pos.x()));
    }
    if (drag->edges & Qt::RightEdge) {
      cells.setRight(lineAt(columns, pos.x()) - 1);
    }
    if (drag->edges & Qt::TopEdge) {
      cells.setTop(lineAt(rows, pos.y()));
    }
    if (drag->edges & Qt::BottomEdge) {
      cells.setBottom(lineAt(rows, pos.y()) - 1);
    }
    changed.resize(idx, cells);
  }
  if (changed != scenario) {
    applyChange(changed, changed.parts()[idx].cells);
  }
  return true;
}

bool CTrkArrangeDialog::handleKey(const QKeyEvent& e) {
  const Qt::KeyboardModifiers modifiers = e.modifiers() & ~Qt::KeypadModifier;
  const bool isMove = modifiers == Qt::ControlModifier;
  const qsizetype idx = selectedPart();
  if ((!isMove && (modifiers != Qt::ShiftModifier)) || (idx < 0)) {
    return false;
  }
  QPoint step;
  switch (e.key()) {
    case Qt::Key_Left:
      step = {-1, 0};
      break;
    case Qt::Key_Right:
      step = {1, 0};
      break;
    case Qt::Key_Up:
      step = {0, -1};
      break;
    case Qt::Key_Down:
      step = {0, 1};
      break;
    default:
      return false;
  }
  CTrkScenario changed = scenario;
  const QRect cells = changed.parts()[idx].cells;
  if (isMove) {
    changed.move(idx, cells.translated(step));
  } else {
    changed.resize(idx, cells.adjusted(0, 0, step.x(), step.y()));
  }
  applyChange(changed, changed.parts()[idx].cells);
  return true;
}

void CTrkArrangeDialog::takeOutPart() {
  const QRect& cells = selectedCells();
  CTrkScenario changed = scenario;
  changed.remove(selectedPart());
  applyChange(changed, cells);
}

void CTrkArrangeDialog::fillMenuPlace() {
  menuPlace->clear();
  const QRect& cells = selectedCells();

  const auto addPart = [this, cells](Part part, const QString& name) {
    menuPlace->addAction(name, this, [this, cells, part]() {
      CTrkScenario changed = scenario;
      changed.place(part, cells);
      applyChange(changed, cells);
    });
  };
  const QList<Part>& unused = scenario.unusedParts();
  for (const Part part : unused) {
    addPart(part, partName(part));
  }
  addPart(Part::eGraph, tr("New graph"));
}

void CTrkArrangeDialog::showMenu(const QPoint& pos) {
  if (drag.has_value()) {
    return;
  }
  const QPoint& posGlobal = tableGrid->viewport()->mapToGlobal(pos);
  if (pushPlace->isEnabled()) {
    menuPlace->popup(posGlobal);
    return;
  }
  QMenu* menu = new QMenu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  for (QPushButton* button : {pushEditGraph, pushTakeOut}) {
    if (button->isEnabled()) {
      menu->addAction(button->text(), button, &QPushButton::click);
    }
  }
  menu->popup(posGlobal);
}

void CTrkArrangeDialog::popupMenuPlace() {
  if (pushPlace->isEnabled()) {
    menuPlace->popup(QCursor::pos());
  }
}

void CTrkArrangeDialog::updateUi() {
  labelBlocked->clear();
  {
    const QSignalBlocker blockRows(spinRows);
    const QSignalBlocker blockColumns(spinColumns);
    const QSignalBlocker blockReadout(checkReadout);
    spinRows->setValue(scenario.rows());
    spinColumns->setValue(scenario.columns());
    checkReadout->setChecked(scenario.isReadoutShown());
  }

  {
    const QSignalBlocker blockTable(tableGrid);
    updatingSections = true;
    tableGrid->clearSpans();
    tableGrid->clearContents();
    tableGrid->setRowCount(scenario.rows());
    tableGrid->setColumnCount(scenario.columns());
    updatingSections = false;

    const QPalette& pal = palette();
    const QColor& background = mixed(pal.color(QPalette::Base), pal.color(QPalette::Highlight), kPartTint);
    for (const CTrkScenario::part_t& part : scenario.parts()) {
      const QString& name = partName(part);
      QTableWidgetItem* item = new QTableWidgetItem(name);
      item->setToolTip(name);
      item->setTextAlignment(Qt::AlignCenter);
      item->setBackground(background);
      item->setForeground(pal.color(QPalette::Text));
      tableGrid->setItem(part.cells.y(), part.cells.x(), item);
      if (part.cells.size() != QSize(1, 1)) {
        tableGrid->setSpan(part.cells.y(), part.cells.x(), part.cells.height(), part.cells.width());
      }
    }
  }
  updateSections();

  listUnused->clear();
  const QList<Part>& unused = scenario.unusedParts();
  for (const Part part : unused) {
    listUnused->addItem(partName(part));
  }
  updateButtons();
}

void CTrkArrangeDialog::updateButtons() {
  const qsizetype idx = selectedPart();
  pushPlace->setEnabled(scenario.isFree(selectedCells()));
  pushEditGraph->setEnabled((idx >= 0) && (scenario.parts()[idx].type == Part::eGraph));
  pushTakeOut->setEnabled(idx >= 0);
}

void CTrkArrangeDialog::updateSections() {
  updatingSections = true;
  shareSize(*tableGrid->verticalHeader(), scenario.rowStretch(), tableGrid->viewport()->height());
  shareSize(*tableGrid->horizontalHeader(), scenario.columnStretch(), tableGrid->viewport()->width());
  updatingSections = false;
}

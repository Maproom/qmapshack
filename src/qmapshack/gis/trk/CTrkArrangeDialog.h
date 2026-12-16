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

#ifndef CTRKARRANGEDIALOG_H
#define CTRKARRANGEDIALOG_H

#include <QDialog>
#include <optional>

#include "gis/trk/CTrkScenario.h"
#include "ui_ITrkArrangeDialog.h"

class CGisItemTrk;
class QHeaderView;
class QKeyEvent;
class QMenu;
class QMouseEvent;

/**
   @brief Arranges the parts of the track details in a grid

   Reports each change with sigChanged(), so the details can follow. Restoring them after a cancel is up to the caller.
 */
class CTrkArrangeDialog : public QDialog, private Ui::ITrkArrangeDialog {
  Q_OBJECT
 public:
  /** @param trk  its values are offered for the graphs */
  CTrkArrangeDialog(const CGisItemTrk& trk, const CTrkScenario& newScenario, QWidget* parent);
  virtual ~CTrkArrangeDialog() = default;

 signals:
  void sigChanged(const CTrkScenario& scenario);

 protected:
  bool eventFilter(QObject* obj, QEvent* e) override;
  void changeEvent(QEvent* e) override;
  void keyPressEvent(QKeyEvent* e) override;

 private:
  static QString partName(CTrkScenario::Part part);
  static QString partName(const CTrkScenario::part_t& part);
  /** @return the names of the parts in @p cells */
  QString partNames(const QRect& cells) const;

  /** @return the selected cells, enlarged to whole parts; invalid if there are none */
  QRect selectedCells() const;
  /** @return the index of the part whose cells are the selected ones, -1 if there is none */
  qsizetype selectedPart() const;
  void selectCells(const QRect& cells);

  /** @brief Show the changed scenario with @p cells selected, and report it */
  void applyChange(const CTrkScenario& changed, const QRect& cells);
  void changeRows(qint32 count);
  void changeColumns(qint32 count);
  /** @brief Give a row or column the share of @p size in the header; its neighbour takes the difference */
  void changeStretch(const QHeaderView& header, qint32 idx, qint32 size);
  void editGraph();
  void takeOutPart();

  /** @return the index of the part at @p pos of the table, -1 if there is none */
  qsizetype partAt(const QPoint& pos) const;
  /** @return the edges of the part at @p pos of the table that are close enough to be dragged */
  Qt::Edges edgesAt(const QPoint& pos) const;
  void updateCursor(const QPoint& pos);
  /** @return true if the event was used for dragging a part or its edges; sets the cursor otherwise */
  bool handleMouse(const QMouseEvent& e);
  /** @return true if the key moved or resized the selected part */
  bool handleKey(const QKeyEvent& e);

  /** @brief Fill the menu with what can go into the selected cells */
  void fillMenuPlace();
  void showMenu(const QPoint& pos);
  void popupMenuPlace();

  void updateUi();
  void updateButtons();
  /** @brief Share the size of the table among the rows and columns */
  void updateSections();

  const CGisItemTrk& trk;
  CTrkScenario scenario;
  QMenu* menuPlace;

  struct drag_t {
    CTrkScenario scenarioBefore;
    qsizetype idx;   /**< of the part */
    Qt::Edges edges; /**< none to move the part */
    QPoint pos;      /**< where it was grabbed */
  };
  std::optional<drag_t> drag;

  /** true while updateSections() sets the sizes, which are no change by the user then */
  bool updatingSections = false;
};

#endif  // CTRKARRANGEDIALOG_H

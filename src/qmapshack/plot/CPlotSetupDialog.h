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

#ifndef CPLOTSETUPDIALOG_H
#define CPLOTSETUPDIALOG_H

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QList>
#include <QMenu>
#include <QToolButton>

#include "plot/CPlotSetup.h"
#include "ui_IPlotSetupDialog.h"

class CGisItemTrk;

/**
   @brief Chooses the values of a graph, their y axes, the x axis and whether activities are shown

   Reports each change with sigChanged(), so the graph can follow. Restoring it after a cancel is up to the caller.
 */
class CPlotSetupDialog : public QDialog, private Ui::IPlotSetupDialog {
  Q_OBJECT
 public:
  /** @param trk  the values of this track are offered */
  CPlotSetupDialog(const CGisItemTrk& trk, const CPlotSetup& newSetup, QWidget* parent);
  virtual ~CPlotSetupDialog() = default;

  const CPlotSetup& getSetup() const { return setup; }

 signals:
  void sigChanged(const CPlotSetup& setup);

 protected:
  bool eventFilter(QObject* obj, QEvent* e) override;
  void changeEvent(QEvent* e) override;

 private:
  /** The widgets of one value */
  struct row_t {
    CPlotSetup::choice_t choice;
    QCheckBox* check;
    QComboBox* comboSide;
    QRadioButton* radioFilled;
    QToolButton* buttonColor;
    QLabel* labelUnit;
  };

  void addRow(const CPlotSetup::choice_t& choice);
  /** @return a swatch of series colour @p colorIdx, see CPlotRenderer::seriesColor() */
  QIcon colorSwatch(qint32 colorIdx) const;
  /** @return the menu to choose the colour of the value @p key */
  QMenu* colorMenu(const QString& key);
  /** @brief Show the changed setup and report it */
  void applyChange();
  void updateUi();

  CPlotSetup setup;
  const QList<CPlotSetup::choice_t> choices;
  QList<row_t> rows;
  QRadioButton* radioNoFill;
  QLabel* labelNoFill;
};

#endif  // CPLOTSETUPDIALOG_H

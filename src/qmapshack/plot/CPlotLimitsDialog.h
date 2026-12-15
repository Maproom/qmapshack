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

#ifndef CPLOTLIMITSDIALOG_H
#define CPLOTLIMITSDIALOG_H

#include <QDialog>

#include "ui_IPlotLimitsDialog.h"

class CGisItemTrk;
class QComboBox;

/**
   @brief Edits a track's graph limits of some values

   Each change works at once, and for every graph that shows the value.
 */
class CPlotLimitsDialog : public QDialog, private Ui::IPlotLimitsDialog {
  Q_OBJECT
 public:
  /** @param keys  a row for each of these values, see CPlotData::series_t::limitKey */
  CPlotLimitsDialog(CGisItemTrk& trk, const QStringList& keys, QWidget* parent);
  virtual ~CPlotLimitsDialog() = default;

  /** @brief Add the modes of a limit to @p combo, with CLimit::mode_e as data */
  static void fillModes(QComboBox* combo, const QString& labelAuto);

 private:
  void addRow(CGisItemTrk& trk, const QString& key);
};

#endif  // CPLOTLIMITSDIALOG_H

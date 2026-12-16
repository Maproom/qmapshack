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

#ifndef CTRKFILTERWINDOW_H
#define CTRKFILTERWINDOW_H

#include <QWidget>

#include "ui_ITrkFilterWindow.h"

class CFilterChangeStartPoint;
class CFilterDeleteExtension;
class CFilterReplaceElevation;
class CFilterSpeed;
class CGisItemTrk;

/** @brief Tool window with the filters of a track, one at a time; stays open until closed */
class CTrkFilterWindow : public QWidget, private Ui::ITrkFilterWindow {
  Q_OBJECT
 public:
  /** @param parent  the track details, deleted by the track */
  CTrkFilterWindow(CGisItemTrk& trk, QWidget* parent);
  virtual ~CTrkFilterWindow() = default;

  void updateData();

 protected:
  bool event(QEvent* e) override;

 private slots:
  void slotFilterSelected(int index);

 private:
  /** @brief Make the window as high as the selected filter needs */
  void fitHeight();

  CGisItemTrk& trk;

  // the filters that show data of the track
  CFilterChangeStartPoint* filterChangeStartPoint = nullptr;
  CFilterDeleteExtension* filterDeleteExtension = nullptr;
  CFilterReplaceElevation* filterReplaceElevation = nullptr;
  CFilterSpeed* filterSpeed = nullptr;
};

#endif  // CTRKFILTERWINDOW_H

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

#ifndef CTRKSTYLEWINDOW_H
#define CTRKSTYLEWINDOW_H

#include <QWidget>

#include "ui_ITrkStyleWindow.h"

class CGisItemTrk;

/** @brief Tool window for the color, width and arrows of a track; stays open until closed */
class CTrkStyleWindow : public QWidget, private Ui::ITrkStyleWindow {
  Q_OBJECT
 public:
  /** @param parent  the track details, deleted by the track */
  CTrkStyleWindow(CGisItemTrk& trk, QWidget* parent);
  virtual ~CTrkStyleWindow() = default;

  void updateData();

 protected:
  bool event(QEvent* e) override;

 private slots:
  void slotColorChanged(int idx);
  void slotColorSourceChanged(int idx);
  void slotColorLimitHighChanged();
  void slotColorLimitLowChanged();
  void slotSetLimitMode();
  void slotLineWidthMode();
  void slotLineWidth(int width);
  void slotWithArrowsMode();
  void slotWithArrows(bool yes);

 private:
  void updateWidthAndArrows();

  CGisItemTrk& trk;
  /** to the limits of the current colorize source */
  QMetaObject::Connection connectionColorLimit;
};

#endif  // CTRKSTYLEWINDOW_H

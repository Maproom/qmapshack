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

#ifndef CPANELLABEL_H
#define CPANELLABEL_H

#include <QLabel>

/** @brief A text panel on the canvas with its own sheet and shadow, readable on top of another panel, too */
class CPanelLabel : public QLabel {
 public:
  explicit CPanelLabel(QWidget* parent);
  ~CPanelLabel() override = default;

  static constexpr qint32 kShadow = 5; /**< space [px] around the sheet for its shadow */

 protected:
  void paintEvent(QPaintEvent* e) override;
};

#endif  // CPANELLABEL_H

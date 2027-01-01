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

#include "canvas/CPanelLabel.h"

#include <QPainter>

#include "helpers/CDraw.h"

/// Space [px] between the text and the edge of the sheet.
constexpr qint32 kPadding = 5;
/// Space [px] around the sheet for its shadow.
constexpr qint32 kShadow = 5;

CPanelLabel::CPanelLabel(QWidget* parent) : QLabel(parent) {
  constexpr qint32 kMargin = kPadding + kShadow;
  setContentsMargins(kMargin, kMargin, kMargin, kMargin);
}

void CPanelLabel::paintEvent(QPaintEvent* e) {
  QPainter p(this);
  USE_ANTI_ALIASING(p, true);
  CDraw::sheet(p, rect().adjusted(kShadow, kShadow, -kShadow, -kShadow));
  p.end();
  QLabel::paintEvent(e);
}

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

#include "canvas/CMapInfoBox.h"

#include <QAbstractTextDocumentLayout>
#include <QPainter>

#include "helpers/CDraw.h"

/// Widest text [px] before lines wrap.
constexpr qreal kMaxTextWidth = 400;
/// Space [px] between frame and text.
constexpr qint32 kPadding = 5;
/// Distance [px] between cursor and box.
constexpr qint32 kCursorOffset = 32;

CMapInfoBox::CMapInfoBox(QWidget* parent) : QWidget(parent) {
  setAttribute(Qt::WA_TransparentForMouseEvents);
  doc.setDocumentMargin(0);
  hide();
}

void CMapInfoBox::showAt(const QPoint& pos, const QString& html) {
  doc.setDefaultFont(font());
  doc.setHtml(html);
  // a fixed width lets a rule span the box; unbounded, it shrinks to a dot
  doc.setTextWidth(-1);
  doc.setTextWidth(qMin(doc.idealWidth(), kMaxTextWidth));
  const QSize size = (doc.size() + QSizeF(2 * kPadding + 1, 2 * kPadding + 1)).toSize();
  resize(size);

  const QRect area = parentWidget()->rect();
  qint32 x = pos.x() + kCursorOffset;
  if (x + size.width() > area.right()) {
    x = pos.x() - kCursorOffset - size.width();
  }
  const qint32 y = qMin(pos.y(), area.bottom() - size.height());
  move(qMax(area.left(), x), qMax(area.top(), y));

  show();
  raise();
  update();
}

void CMapInfoBox::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(CDraw::penBorderGray);
  p.setBrush(palette().color(QPalette::Window));
  p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), RECT_RADIUS, RECT_RADIUS);

  p.translate(kPadding, kPadding);
  QAbstractTextDocumentLayout::PaintContext ctx;
  ctx.palette = palette();
  doc.documentLayout()->draw(&p, ctx);
}

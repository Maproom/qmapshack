/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "mouse/CScrOptUnclutter.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "gis/IGisItem.h"
#include "helpers/CDraw.h"
#include "mouse/IMouse.h"

namespace {
constexpr qint32 kIconSize = 22;
constexpr qint32 kPadding = 4;
constexpr qint32 kSpacing = 8;
/// longer texts are cut, average characters
constexpr qint32 kMaxChars = 40;

QFont fontOf(const CScrOptUnclutter::item_t& item) {
  QFont font = CMainWindow::self().getMapFont();
  font.setBold(item.hasUserFocus);
  return font;
}
}  // namespace

CScrOptUnclutter::CScrOptUnclutter(IMouse* mouse) : IScrOpt(mouse) {
  setMouseTracking(true);
  // the keys stay with the map
  setFocusPolicy(Qt::NoFocus);
  hide();
}

CScrOptUnclutter::~CScrOptUnclutter() {}

void CScrOptUnclutter::clear() {
  hide();
  items.clear();
}

void CScrOptUnclutter::addItem(IGisItem* gisItem) {
  items << item_t();
  item_t& item = items.last();
  item.hasUserFocus = gisItem->hasUserFocus();
  item.name = gisItem->getName();
  // getNameEx() is "name @ project @ device"
  item.project = gisItem->getNameEx().mid(item.name.size() + QString(" @ ").size());
  item.key = gisItem->getKey();
  item.icon = gisItem->getDisplayIcon().scaled(kIconSize, kIconSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

IGisItem::key_t CScrOptUnclutter::getItemKey(int index) {
  if (index < items.size()) {
    return items[index].key;
  }
  return IGisItem::key_t();
}

const CScrOptUnclutter::item_t* CScrOptUnclutter::selectItem(const QPoint& point) const {
  for (const item_t& item : items) {
    if (item.row.contains(point - pos())) {
      return &item;
    }
  }
  return nullptr;
}

void CScrOptUnclutter::open(const QPoint& point) {
  const QFontMetrics fmProject(CMainWindow::self().getMapFont());
  const qint32 widthFixed = kPadding + kIconSize + kSpacing + kSpacing + kPadding;
  const qint32 widthMax =
      qMin(kMaxChars * fmProject.averageCharWidth(), (mouse->getCanvas()->width() - widthFixed) / 2);
  const qint32 heightRow = qMax(kIconSize, fmProject.height()) + kPadding;

  const qint32 rowsMax = qMax(2, (mouse->getCanvas()->height() - 2 * SCR_OPT_OFFSET) / heightRow);
  cntMore = 0;
  if (items.size() > rowsMax) {
    // the last row tells how many are left out
    cntMore = items.size() - rowsMax + 1;
    items.resize(rowsMax - 1);
  }

  qint32 width = 0;
  for (item_t& item : items) {
    const QFontMetrics fmName(fontOf(item));
    item.name = fmName.elidedText(item.name, Qt::ElideRight, widthMax);
    item.project = fmProject.elidedText(item.project, Qt::ElideRight, widthMax);
    width = qMax(width, widthFixed + fmName.horizontalAdvance(item.name) + fmProject.horizontalAdvance(item.project));
  }
  for (qint32 i = 0; i < items.size(); i++) {
    items[i].row = QRect(0, i * heightRow, width, heightRow);
  }

  rowMouse = NOIDX;
  setOrigin(point);
  resize(width, (items.size() + (cntMore > 0 ? 1 : 0)) * heightRow);
  moveTo(point);
  // the track's info panel can be below
  raise();
  show();
}

void CScrOptUnclutter::draw(QPainter& p) { CDraw::bubble(p, geometry(), origin); }

void CScrOptUnclutter::mouseMoveEvent(QMouseEvent* e) {
  const item_t* item = selectItem(mapToParent(e->pos()));
  rowMouse = item == nullptr ? NOIDX : item - items.constData();
  setCursor(item == nullptr ? Qt::ArrowCursor : Qt::PointingHandCursor);
  update();
  e->ignore();
}

void CScrOptUnclutter::leaveEvent(QEvent* e) {
  rowMouse = NOIDX;
  update();
  IScrOpt::leaveEvent(e);
}

void CScrOptUnclutter::paintEvent(QPaintEvent* e) {
  IScrOpt::paintEvent(e);

  QPainter p(this);
  USE_ANTI_ALIASING(p, true);
  const QPalette& palette = QGuiApplication::palette();
  for (qint32 i = 0; i < items.size(); i++) {
    const item_t& item = items[i];
    if (i == rowMouse) {
      // a tint, the icon and the texts keep their colors
      QColor color = palette.color(QPalette::Highlight);
      color.setAlpha(80);
      p.setPen(Qt::NoPen);
      p.setBrush(color);
      p.drawRoundedRect(item.row, RECT_RADIUS, RECT_RADIUS);
    }

    QRect rect = item.row.adjusted(kPadding, 0, -kPadding, 0);
    QRect rectIcon = item.icon.rect();
    rectIcon.moveCenter(QPoint(rect.left() + kIconSize / 2, rect.center().y()));
    p.drawPixmap(rectIcon, item.icon);

    rect.setLeft(rect.left() + kIconSize + kSpacing);
    p.setFont(fontOf(item));
    p.setPen(palette.color(QPalette::WindowText));
    p.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, item.name);

    rect.setLeft(rect.left() + p.fontMetrics().horizontalAdvance(item.name) + kSpacing);
    p.setFont(CMainWindow::self().getMapFont());
    p.setPen(palette.color(QPalette::PlaceholderText));
    p.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, item.project);
  }

  if (cntMore > 0) {
    const QRect& row = items.last().row;
    p.drawText(row.translated(kPadding + kIconSize + kSpacing, row.height()), Qt::AlignLeft | Qt::AlignVCenter,
               QString("+%1 %2").arg(cntMore).arg(QChar(0x2026)));
  }
}

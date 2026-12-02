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

#include "theme/CQmsStyle.h"

#include <QApplication>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QPainter>
#include <QStyleFactory>
#include <QStyleOptionMenuItem>
#include <QtMath>

namespace {
constexpr qint32 kButtonBorderWidth = 2;
constexpr qint32 kMenuBarWidth = 4;
/** @brief Tint of a checked menu row. Painted under the content, so it does not dim the text. */
constexpr qint32 kMenuTintAlpha = 90;

/**
 * @brief Palette group a checked-state cue resolves Highlight in.
 *
 * The palette's current group turns Inactive while the window is not the active one, where
 * Highlight is muted to near the widget's own face and the cue disappears. A cue marks state, not
 * focus, so Active is pinned and only the disabled dimming is kept.
 *
 * @param option style option being drawn
 * @return QPalette::Active, or QPalette::Disabled for a disabled widget
 */
QPalette::ColorGroup cueColorGroup(const QStyleOption* option) {
  return (option->state & QStyle::State_Enabled) ? QPalette::Active : QPalette::Disabled;
}

/**
 * @brief Width @p text gains when drawn in the bold variant of @p font.
 *
 * @param font font the text is measured in
 * @param text text to measure
 * @return additional width in pixels, rounded up
 */
qint32 boldExtraWidth(const QFont& font, const QString& text) {
  if (text.isEmpty()) {
    return 0;
  }
  QFont bold(font);
  bold.setBold(true);
  return qCeil(QFontMetricsF(bold).horizontalAdvance(text) - QFontMetricsF(font).horizontalAdvance(text));
}

/** @brief Label part of a menu item's text, in front of the tab. */
QString menuLabel(const QStyleOptionMenuItem* item) { return item->text.section(u'\t', 0, 0); }

/** @brief Shortcut part of a menu item's text, behind the tab. */
QString menuShortcut(const QStyleOptionMenuItem* item) { return item->text.section(u'\t', 1); }
}  // namespace

CQmsStyle::CQmsStyle(QStyle* base) : QProxyStyle(base) {}

bool CQmsStyle::pinnedHints = false;

void CQmsStyle::install() {
  // Re-create the active style by name: setStyle() deletes the style it replaces, so the running
  // one cannot be handed over as the base. Doing it this way keeps the user's -style choice.
  QApplication::setStyle(new CQmsStyle(QStyleFactory::create(QApplication::style()->objectName())));
}

void CQmsStyle::pinThemeIndependentHints() { pinnedHints = true; }

int CQmsStyle::styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                         QStyleHintReturn* returnData) const {
  // A desktop theme says yes, the offscreen platform has no theme.
  if (pinnedHints && SH_DialogButtonBox_ButtonsHaveIcons == hint) {
    return 0;
  }
  return QProxyStyle::styleHint(hint, option, widget, returnData);
}

void CQmsStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                              const QWidget* widget) const {
  QProxyStyle::drawPrimitive(element, option, painter, widget);

  if (element != PE_PanelButtonTool || !(option->state & State_On)) {
    return;
  }

  QPen pen(option->palette.color(cueColorGroup(option), QPalette::Highlight));
  pen.setWidth(kButtonBorderWidth);

  painter->save();
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);
  painter->drawRect(option->rect.adjusted(1, 1, -1, -1));
  painter->restore();
}

void CQmsStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                            const QWidget* widget) const {
  const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
  const bool checked = element == CE_MenuItem && item != nullptr &&
                       item->checkType != QStyleOptionMenuItem::NotCheckable && item->checked;
  if (!checked) {
    QProxyStyle::drawControl(element, option, painter, widget);
    return;
  }

  const QColor highlight = item->palette.color(cueColorGroup(item), QPalette::Highlight);

  painter->save();

  // The tint goes under the content - painted over it, it dims the very text it marks. A row that
  // is already selected is filled by the base style, so it needs none.
  if (!(item->state & State_Selected)) {
    QColor tint = highlight;
    tint.setAlpha(kMenuTintAlpha);
    painter->fillRect(item->rect, tint);
  }

  // Weight, not only colour, carries the state - the same rule the icons follow.
  QStyleOptionMenuItem bolder(*item);
  bolder.font.setBold(true);
  bolder.fontMetrics = QFontMetrics(bolder.font);
  // The shortcut column is sized for the normal font; sizeFromContents() reserved the difference.
  bolder.reservedShortcutWidth += boldExtraWidth(item->font, menuShortcut(item));
  QProxyStyle::drawControl(element, &bolder, painter, widget);

  QRect bar = item->rect;
  bar.setWidth(kMenuBarWidth);
  painter->fillRect(bar, highlight);

  painter->restore();
}

QSize CQmsStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
                                  const QWidget* widget) const {
  QSize result = QProxyStyle::sizeFromContents(type, option, size, widget);

  const QStyleOptionMenuItem* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
  if (type != CT_MenuItem || item == nullptr || item->checkType == QStyleOptionMenuItem::NotCheckable) {
    return result;
  }

  // QMenu measures in the normal font, drawControl() paints a checked item bold. Every checkable item gets the room,
  // so toggling one leaves an open menu's width alone.
  result.rwidth() += boldExtraWidth(item->font, menuLabel(item)) + boldExtraWidth(item->font, menuShortcut(item));
  return result;
}

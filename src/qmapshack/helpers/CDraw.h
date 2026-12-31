/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2015 Christian Eichler <code@christian-eichler.de>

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

#ifndef CPAINTER_H
#define CPAINTER_H

#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QPolygonF>
#include <QRectF>
#include <QStyleOptionViewItem>
#include <QTextDocument>

#include "CMainWindow.h"
inline void USE_ANTI_ALIASING(QPainter& p, bool useAntiAliasing) {
  p.setRenderHints(QPainter::TextAntialiasing | QPainter::Antialiasing | QPainter::SmoothPixmapTransform,
                   useAntiAliasing);
}

#define RECT_RADIUS 3
#define PAINT_ROUNDED_RECT(p, r) p.drawRoundedRect(r, RECT_RADIUS, RECT_RADIUS)

class QLabel;

class CDraw {
 public:
  static QPen penBorderBlue;
  static QPen penBorderGray;
  static QPen penBorderBlack;
  static QPen penBorderRed;
  static QBrush brushBackSemiBlue;

  /**
     @brief Draw arrows along a line

     An arrow is drawn if all the following requirements are met:
   * the position the new arrow would have been drawn is within viewport
        OR
        `viewport.height() == 0`
   * the two points have a distance of at least `minPointDist`
   * the (potential) position of the new arrow has at least a distance of `minArrowDist` from the previous arrow

     @param line          The line to draw the arrows along
     @param viewport      Restrict drawing of arrows to this viewport (no limitation is applied if `viewport.height() ==
   0`)
     @param minPointDist  The minimum distance of two points (in px)
     @param minArrowDist  The minimum distance of two consecutive arrows (in px)
   */
  static void arrows(const QPolygonF& line, const QRectF& viewport, QPainter& p, int minPointDist, int minArrowDist,
                     qreal scale);
  static void nogos(const QPolygonF& line, const QRectF& viewport, QPainter& p, int minNogoDist);

  static void text(const QString& str, QPainter& p, const QPointF& center, const QColor& color,
                   const QFont& font = CMainWindow::self().getMapFont());
  static void text(const QString& str, QPainter& p, const QPoint& center, const QColor& color,
                   const QFont& font = CMainWindow::self().getMapFont());
  static void text(const QString& str, QPainter& p, const QRect& r, const QColor& color);

  /**
     @brief Derive the color to use for an item's name and status text in a tree view

     @param opt        Style option of the item, used for its selection/focus state and palette
     @param isVisible  Whether the represented item is currently visible/active

     @return The color to draw the item's name and status text with
   */
  static QColor itemNameColor(const QStyleOptionViewItem& opt, bool isVisible);

  /**
     @brief Draw a right-aligned tool button as used by the tree-item delegates

     @param p        An active QPainter
     @param opt      Style option of the item, used for its widget/palette
     @param rect     The button's rectangle
     @param icon     The icon to draw on the button
     @param enabled  Whether the button is enabled
     @param pressed  Whether the button is drawn in its pressed/sunken state
   */
  static void drawToolButton(QPainter* p, const QStyleOptionViewItem& opt, const QRect& rect, const QIcon& icon,
                             bool enabled, bool pressed);

  /**
     @brief Draw the sheet below an on-screen option: soft shadow, bubbleBackground(), no frame

     @param p     An active QPainter
     @param rect  The area of the sheet
   */
  static void sheet(QPainter& p, const QRectF& rect);

  /**
     @brief Show an item's card in a label. Long texts wrap, a table can make the label wider.

     @param label  The label, gets a fixed size
     @param html   The card's text
   */
  static void card(QLabel& label, const QString& html);

  /**
     @brief Draw a cartoon bubble

     `pointerBasePos` denotes the position of the pointer's base, where 0 is `at the very left of the content`, and 1 is
     `at the very right`. Be careful with small values (near 0) or large values (near 1) for pointerBasePos, this might
     lead to incorrect drawing, especially if pointerBaseWidth is large. If is larger than 1, a value in pixels is
     assumed.

     The bubble is filled with bubbleBackground() and has the shadow of sheet().

     @param p                 An active QPainter
     @param contentRect       The area the actual content will be in
     @param pointerPos        The position of the pointer's head
     @param pointerBaseWidth  The width of the pointer
     @param pointerBasePos    The (relative) location of the pointer (in percent / pixels)
     @param pen               The border, none by default

     @return Top left corner of content rectangle.
   */
  static QPoint bubble(QPainter& p, const QRect& contentRect, const QPoint& pointerPos, int pointerBaseWidth,
                       float pointerBasePos, const QPen& pen = Qt::NoPen);

  /**
     @brief Draw a cartoon bubble

     Shift the pointerBasePos below pointerPos.

     @param p                 An active QPainter
     @param contentRect       The area the actual content will be in
     @param pointerPos        The position of the pointer's head

     @return Top left corner of content rectangle.
   */
  static QPoint bubble(QPainter& p, const QRect& contentRect, const QPoint& pointerPos);

  /** @brief Background of an info bubble on the canvas. Pair it with drawBubbleText(). */
  static QColor bubbleBackground();

  /**
     @brief Draw @p doc as the content of an info bubble

     @param p    An active QPainter, translated to the text's top left corner
     @param doc  The document to draw
   */
  static void drawBubbleText(QPainter& p, QTextDocument& doc);

  /**
     @brief Draw @p html as a pointer-less info panel placed to the right of @p anchor

     Leaves @p p translated to the panel's text origin, so call it between save() and restore().

     @param p       An active QPainter
     @param html    The panel's content
     @param anchor  The point the panel is placed next to
   */
  static void infoPanel(QPainter& p, const QString& html, const QPointF& anchor);

  static bool doesOverlap(const QList<QRectF>& blockedAreas, const QRectF& rect);

  /**
     @brief   Creates a new arrow using the brush specified
     @return  A QImage containing the arrow
   */
  static QImage createBasicArrow(const QBrush& brush, qreal scale);

  static void number(int num, int size, QPainter& p, const QPointF& center, const QColor& color);

  static QPixmap number(int num, const QColor& color);
};

#endif  // CPAINTER_H

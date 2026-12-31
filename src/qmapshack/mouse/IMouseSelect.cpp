/**********************************************************************************************
    Copyright (C) 2016 Oliver Eichler <oliver.eichler@gmx.de>
    Copyright (C) 2018 Norbert Truchsess <norbert.truchsess@t-online.de>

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

#include "mouse/IMouseSelect.h"

#include <QPainterPath>
#include <QtWidgets>

#include "canvas/IDrawContext.h"
#include "gis/CGisDraw.h"
#include "mouse/CMouseAdapter.h"
#include "mouse/IScrOpt.h"

IMouseSelect::IMouseSelect(CGisDraw* gis, CCanvas* canvas, CMouseAdapter* mouse) : IMouse(gis, canvas, mouse) {}

IMouseSelect::~IMouseSelect() {
  canvas->reportStatus("IMouseSelect", "");
  delete scrOpt;
}

void IMouseSelect::rectRad2Px(const QRectF& rectSrc, QRectF& rectTar) const {
  // as one shape: the corners keep their distance across 180°, wherever the focus lies
  QPolygonF corners({rectSrc.topLeft(), rectSrc.bottomRight()});
  gis->convertRad2PxShape(corners);
  rectTar = QRectF(corners[0], corners[1]);
}

void IMouseSelect::rectRad2Deg(const QRectF& rectSrc, QRectF& rectTar) const {
  QPointF pt1 = rectSrc.topLeft();
  QPointF pt2 = rectSrc.bottomRight();

  pt1 *= RAD_TO_DEG;
  pt2 *= RAD_TO_DEG;

  rectTar = QRectF(pt1, pt2);
}

void IMouseSelect::keepWestWithin180() {
  const qreal west = qMin(rectSelection.left(), rectSelection.right());
  rectSelection.translate(std::remainder(west, 2 * M_PI) - west, 0);
}

void IMouseSelect::placeScrOpt() {
  if (scrOpt.isNull()) {
    return;
  }

  if ((state == eStateMap) || (state == eStateMapMoving)) {
    QRectF rectSel;
    rectRad2Px(rectSelection, rectSel);
    scrOpt->move(rectSel.topRight().toPoint() + QPoint(IScrOpt::kMargin, 0));
    scrOpt->show();
  } else {
    scrOpt->hide();
  }
}

void IMouseSelect::draw(QPainter& p, CCanvas::redraw_e needsRedraw, const QRect& rect) {
  if (rectSelection.isNull()) {
    return;
  }

  QRectF rectSel;
  rectRad2Px(rectSelection, rectSel);

  QRectF rectScr = canvas->rect();

  rectTopLeft.moveTopLeft(rectSel.topLeft());
  rectTopRight.moveTopRight(rectSel.topRight());
  rectBottomLeft.moveBottomLeft(rectSel.bottomLeft());
  rectBottomRight.moveBottomRight(rectSel.bottomRight());

  QPainterPath path;
  path.addRect(rectScr);
  path.addRect(rectSel);

  p.setPen(Qt::black);
  p.setBrush(QColor(0, 0, 0, 128));
  p.drawPath(path);

  p.setBrush(Qt::lightGray);
  p.drawRect(rectTopLeft);
  p.drawRect(rectTopRight);
  p.drawRect(rectBottomLeft);
  p.drawRect(rectBottomRight);

  p.setBrush(Qt::red);
  switch (corner) {
    case eCornerTopLeft:
      p.drawRect(rectTopLeft);
      break;

    case eCornerTopRight:
      p.drawRect(rectTopRight);
      break;

    case eCornerBottomLeft:
      p.drawRect(rectBottomLeft);
      break;

    case eCornerBottomRight:
      p.drawRect(rectBottomRight);
      break;
  }

  placeScrOpt();
  if (!scrOpt.isNull()) {
    scrOpt->draw(p);
  }
}

void IMouseSelect::leftButtonDown(const QPoint& point) {
  canvas->reportStatus("IMouseSelect", "");
  canvas->update();
}

void IMouseSelect::mouseDragged(const QPoint& start, const QPoint& last, const QPoint& end) {
  switch (state) {
    case eStateIdle: {
      QPointF pos(start);
      gis->convertPx2Rad(pos);
      rectSelection.setTopLeft(pos);
      rectSelection.setBottomRight(pos);
      posInitial = pos;
      state = eStateInitial;
      break;
    }

    case eStateMap: {
      if (corner != eCornerNone) {
        state = eStateResize;
      } else {
        state = eStateMapMoving;
      }
      break;
    }

    case eStateInitial: {
      QPointF pos(end);
      gis->convertPx2Rad(pos);
      pos.rx() = IDrawContext::nearLongitude(pos.x(), posInitial.x());

      // from the start point each time: the start stays where it was, the rectangle may move by a whole turn
      rectSelection = QRectF(QPointF(qMin(pos.x(), posInitial.x()), qMax(pos.y(), posInitial.y())),
                             QPointF(qMax(pos.x(), posInitial.x()), qMin(pos.y(), posInitial.y())));
      keepWestWithin180();

      canvas->update();
      break;
    }

    case eStateResize: {
      QPointF pos = end - offset;
      gis->convertPx2Rad(pos);
      const bool west = corner == eCornerTopLeft || corner == eCornerBottomLeft;
      pos.rx() = IDrawContext::nearLongitude(pos.x(), west ? rectSelection.left() : rectSelection.right());
      switch (corner) {
        case eCornerTopLeft:
          rectSelection.setTopLeft(pos);
          break;

        case eCornerTopRight:
          rectSelection.setTopRight(pos);
          break;

        case eCornerBottomLeft:
          rectSelection.setBottomLeft(pos);
          break;

        case eCornerBottomRight:
          rectSelection.setBottomRight(pos);
          break;
      }
      keepWestWithin180();

      canvas->update();
      break;
    }

    case eStateMapMoving: {
      IMouse::mouseDragged(start, last, end);
      break;
    }

    default: {
      Q_ASSERT(false);
    }
  }
}

void IMouseSelect::mouseMoved(const QPoint& pos) {
  switch (state) {
    case eStateMap: {
      corner_e _corner = corner;
      if (rectTopLeft.contains(pos)) {
        offset = pos - rectTopLeft.topLeft();
        corner = eCornerTopLeft;
      } else if (rectTopRight.contains(pos)) {
        offset = pos - rectTopRight.topRight();
        corner = eCornerTopRight;
      } else if (rectBottomLeft.contains(pos)) {
        offset = pos - rectBottomLeft.bottomLeft();
        corner = eCornerBottomLeft;
      } else if (rectBottomRight.contains(pos)) {
        offset = pos - rectBottomRight.bottomRight();
        corner = eCornerBottomRight;
      } else {
        corner = eCornerNone;
      }

      if (corner != _corner) {
        canvas->update();
      }
      break;
    }
  }
}

void IMouseSelect::dragFinished(const QPoint& pos) {
  if (!rectSelection.isNull()) {
    QRectF rectSel;
    rectRad2Px(rectSelection, rectSel);

    if (rectSel.width() < 40 || rectSel.height() < 40) {
      rectSelection = QRectF();
    }
  }

  state = rectSelection.isNull() ? eStateIdle : eStateMap;

  canvas->update();
}

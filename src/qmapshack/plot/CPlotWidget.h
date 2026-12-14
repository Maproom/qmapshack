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

#ifndef CPLOTWIDGET_H
#define CPLOTWIDGET_H

#include <QImage>
#include <QWidget>

#include "plot/CPlotRenderer.h"

class QMenu;
class QAction;

/**
   @brief Shows one graph and turns mouse and wheel into x values, pan and zoom

   Knows no track: hover and click are reported as x values in the data's stored unit.
 */
class CPlotWidget : public QWidget {
  Q_OBJECT
 public:
  explicit CPlotWidget(QWidget* parent);
  virtual ~CPlotWidget() = default;

  /** @brief Show @p newData in its whole extent */
  void setData(const CPlotData& newData);
  const CPlotData& getData() const { return data; }
  void setStyle(const CPlotStyle& newStyle);

  /** @brief Mark x @p x, NOFLOAT for none; keeps the zoom */
  void setFocusX(qreal x);
  /** @brief Highlight x from @p x1 to @p x2, NOFLOAT for none; keeps the zoom */
  void setSelection(qreal x1, qreal x2);

  /** @brief Zoom in with the wheel turned towards the user */
  void setFlipWheel(bool yes) { flipWheel = yes; }

  CPlotData::extent_t xView() const { return renderer.xView(); }
  CPlotData::extent_t yView(CPlotData::YSide side) const { return renderer.yView(side); }

  /** @return true if the view is not the data's extent */
  bool isZoomed() const;
  void resetZoom();

  /** @return x of the pixel column @p px, NOFLOAT outside the graph area */
  qreal xAt(qreal px) const { return renderer.xAt(px); }

 signals:
  /** @brief The mouse is over x @p x, NOFLOAT once it leaves the graph area */
  void sigHover(qreal x);
  /** @brief A left click without drag at x @p x, at @p pos in widget coordinates */
  void sigClicked(qreal x, const QPoint& pos);
  /** @brief The mouse entered the widget (true) or left it (false) */
  void sigMouseInside(bool inside);

 protected:
  void paintEvent(QPaintEvent* e) override;
  void resizeEvent(QResizeEvent* e) override;
  void changeEvent(QEvent* e) override;
  void enterEvent(QEnterEvent* e) override;
  void leaveEvent(QEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void wheelEvent(QWheelEvent* e) override;

 private slots:
  void slotContextMenu(const QPoint& pos);

 private:
  /** @brief A new renderer for data and style, with the view of the old one */
  void rebuild();
  /** @return true if the buffer was made anew for the widget's size and device pixel ratio */
  bool ensureBuffer();
  /** @brief Lay out the renderer on the buffer, so the pixel mapping matches what is painted */
  void updateLayout();
  /** @return x under @p pos, clamped to the graph area within its height, NOFLOAT elsewhere */
  qreal xUnder(const QPointF& pos) const;
  void pan(const QPointF& delta);
  void zoom(const QPointF& pos, qreal factor, bool horizontal, bool vertical);

  CPlotData data;
  CPlotStyle style;
  CPlotRenderer renderer;
  QRectF graphArea;

  QImage buffer;
  bool needsRedraw = true;

  bool flipWheel = false;
  bool mouseDidMove = false;
  QPointF posPress;
  QPointF posLast;

  QMenu* menu;
  QAction* actionResetZoom;
};

#endif  // CPLOTWIDGET_H

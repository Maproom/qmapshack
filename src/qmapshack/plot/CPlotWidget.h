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
#include <functional>

#include "plot/CPlotRenderer.h"

class QMenu;
class QAction;
class QTimer;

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
  const CPlotStyle& getStyle() const { return style; }

  /**
     @brief Show y on @p side within @p range after a reset, and keep pan and zoom inside it

     @param range  e.g. a limit set by the user; invalid: the data's extent
   */
  void setYRange(CPlotData::YSide side, const CPlotData::extent_t& range);

  /** @brief Mark x @p x, NOFLOAT for none, with the values of the point @p id of the series; keeps the zoom */
  void setFocus(qreal x, qint32 id = NOIDX);
  /** @brief Highlight x from @p x1 to @p x2, NOFLOAT for none; keeps the zoom */
  void setSelection(qreal x1, qreal x2);

  /** @brief Draw the rounded frame as highlighted, as it is while the mouse is over the widget */
  void setHighlight(bool yes);
  /** @brief Show the box with the values at the focus, or only their dots */
  void setValueBoxShown(bool yes);

  /** @brief Paint @p paint over the graph in widget coordinates, e.g. the pointer of a bubble; empty for none */
  void setOverlay(const std::function<void(QPainter&)>& paint);

  /** @brief Rich text shown as a tooltip when the mouse rests over the graph area, empty for none */
  void setHoverText(const QString& text) { hoverText = text; }

  /** @brief Zoom in with the wheel turned towards the user */
  void setFlipWheel(bool yes) { flipWheel = yes; }

  /**
     @brief Show x within @p view, kept inside the data's extent; emits sigViewChanged() if the view changes

     For graphs that share their x view: what one shows after a pan or zoom is set on the others.
   */
  void setXView(const CPlotData::extent_t& view);
  CPlotData::extent_t xView() const { return renderer.xView(); }
  CPlotData::extent_t yView(CPlotData::YSide side) const { return renderer.yView(side); }

  /** @return true if the view is not the data's extent */
  bool isZoomed() const;
  void resetZoom();

  /** @return the context menu, for a user of the widget to add actions to */
  QMenu* getMenu() const { return menu; }

  /** @return x of the pixel column @p px, NOFLOAT outside the graph area */
  qreal xAt(qreal px) const { return renderer.xAt(px); }
  /** @return pixel column of @p x, NOFLOAT outside the x view */
  qreal pxOf(qreal x) const { return renderer.pxOf(x); }
  /** @return x a press at @p pos reads: clamped to the graph area within its height, NOFLOAT elsewhere */
  qreal xUnder(const QPointF& pos) const;
  /** @return the graph area in widget coordinates */
  const QRectF& getGraphArea() const { return graphArea; }

 signals:
  /** @brief The mouse is over x @p x, NOFLOAT once it leaves the graph area */
  void sigHover(qreal x);
  /** @brief A left click without drag at x @p x, NOFLOAT outside the graph area, at @p pos in widget coordinates */
  void sigClicked(qreal x, const QPoint& pos);
  /** @brief The mouse entered the widget (true) or left it (false) */
  void sigMouseInside(bool inside);
  /** @brief The user panned or zoomed, or setXView() changed the x view */
  void sigViewChanged();
  /** @brief The context menu opens at x @p x, NOFLOAT outside the graph area */
  void sigMenuAboutToShow(qreal x);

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
  void slotShowHoverText();

 private:
  /** @brief A new renderer for data and style, with the view of the old one */
  void rebuild();
  /** @return true if the buffer was made anew for the widget's size and device pixel ratio */
  bool ensureBuffer();
  void setMouseInside(bool inside);
  /** @return the y range of @p side: the one set, else the data's extent */
  CPlotData::extent_t yLimit(CPlotData::YSide side) const;
  /** @brief The y views of the sides with a range set to that range */
  void applyYRanges();
  /** @brief Lay out the renderer on the buffer, so the pixel mapping matches what is painted */
  void updateLayout();
  void pan(const QPointF& delta);
  void zoom(const QPointF& pos, qreal factor, bool horizontal, bool vertical);

  CPlotData data;
  CPlotStyle style;
  CPlotRenderer renderer;
  QRectF graphArea;

  QImage buffer;
  bool needsRedraw = true;

  bool highlight = false;
  bool mouseInside = false;
  std::function<void(QPainter&)> overlay;
  CPlotData::extent_t yRangeLeft;
  CPlotData::extent_t yRangeRight;

  QString hoverText;
  /** runs while the mouse rests; not the tooltip event, which comes at once after another tooltip */
  QTimer* timerHover;
  QPoint posHover;

  bool flipWheel = false;
  bool mouseDidMove = false;
  QPointF posPress;
  QPointF posLast;

  QMenu* menu;
  QAction* actionResetZoom;
};

#endif  // CPLOTWIDGET_H

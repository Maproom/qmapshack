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

#include "plot/CPlotWidget.h"

#include <QApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QTimer>
#include <QToolTip>
#include <QWheelEvent>

namespace {
/** Mouse travel in pixels before a press becomes a drag */
constexpr qint32 kDragDistance = 4;
/** View scale per wheel event, whatever the wheel's delta */
constexpr qreal kZoomStep = 1.1;
/** Mouse travel in pixels that closes the hover text */
constexpr qint32 kHoverDistance = 3;

/** @return @p view scaled by @p factor around @p center */
CPlotData::extent_t scaled(const CPlotData::extent_t& view, qreal center, qreal factor) {
  const qreal min = center - (center - view.min) * factor;
  return {min, min + (view.max - view.min) * factor};
}

/**
   @return @p view moved by @p delta, but kept inside @p limit if it is narrower, else kept covering it
 */
CPlotData::extent_t moved(const CPlotData::extent_t& view, const CPlotData::extent_t& limit, qreal delta) {
  const bool wide = !((view.max - view.min) < (limit.max - limit.min));
  if (wide ^ (view.min + delta < limit.min)) {
    delta = limit.min - view.min;
  }
  if (wide ^ (view.max + delta > limit.max)) {
    delta = limit.max - view.max;
  }
  return {view.min + delta, view.max + delta};
}

/**
   @return @p view zoomed by @p factor around @p center and kept inside @p limit; @p view unchanged if the zoomed view
           would be wider than @p limit

   @param scale  shown per stored unit; the widths are compared rounded in the shown unit
 */
CPlotData::extent_t zoomed(const CPlotData::extent_t& view, const CPlotData::extent_t& limit, qreal center,
                           qreal factor, qreal scale) {
  const CPlotData::extent_t view2 = scaled(view, center, factor);
  if (qRound((view2.max - view2.min) * scale) > qRound((limit.max - limit.min) * scale)) {
    return view;
  }
  return moved(view2, limit, 0);
}

qreal rangeOf(const CPlotData::extent_t& extent) { return extent.isValid() ? extent.max - extent.min : 0; }
}  // namespace

CPlotWidget::CPlotWidget(QWidget* parent) : QWidget(parent), renderer(data, style) {
  setMouseTracking(true);
  setContextMenuPolicy(Qt::CustomContextMenu);

  timerHover = new QTimer(this);
  timerHover->setSingleShot(true);
  connect(timerHover, &QTimer::timeout, this, &CPlotWidget::slotShowHoverText);

  menu = new QMenu(this);
  actionResetZoom = menu->addAction(QIcon("://icons/Zoom.svgt"), tr("Reset Zoom"), this, [this]() {
    resetZoom();
    emit sigViewChanged();
  });
  actionResetZoom->setObjectName("actionResetZoom");
  connect(this, &CPlotWidget::customContextMenuRequested, this, &CPlotWidget::slotContextMenu);
}

void CPlotWidget::setData(const CPlotData& newData) {
  data = newData;
  renderer = CPlotRenderer(data, style);
  applyYRanges();
  updateLayout();
  needsRedraw = true;
  update();
}

void CPlotWidget::setStyle(const CPlotStyle& newStyle) {
  style = newStyle;
  rebuild();
}

void CPlotWidget::setFocus(qreal x, qint32 id) {
  if ((data.focusX == x) && (data.focusId == id)) {
    return;
  }
  data.focusX = x;
  data.focusId = id;
  // drawn over the cached graph
  renderer.setFocus(x, id);
  update();
}

void CPlotWidget::setSelection(qreal x1, qreal x2) {
  if ((data.selectionX1 == x1) && (data.selectionX2 == x2)) {
    return;
  }
  data.selectionX1 = x1;
  data.selectionX2 = x2;
  // drawn over the cached graph
  renderer.setSelection(x1, x2);
  update();
}

void CPlotWidget::setYRange(CPlotData::YSide side, const CPlotData::extent_t& range) {
  (side == CPlotData::YSide::eLeft ? yRangeLeft : yRangeRight) = range;
  resetZoom();
}

void CPlotWidget::setHighlight(bool yes) {
  if (highlight == yes) {
    return;
  }
  highlight = yes;
  needsRedraw = true;
  update();
}

void CPlotWidget::setValueBoxShown(bool yes) {
  renderer.setValueBoxShown(yes);
  update();
}

void CPlotWidget::setOverlay(const std::function<void(QPainter&)>& paint) {
  overlay = paint;
  update();
}

void CPlotWidget::setXView(const CPlotData::extent_t& view) {
  const CPlotData::extent_t extent = data.xExtent();
  if (!view.isValid() || !extent.isValid()) {
    return;
  }

  const CPlotData::extent_t newView = (rangeOf(view) < rangeOf(extent)) ? moved(view, extent, 0) : extent;
  const CPlotData::extent_t oldView = renderer.xView();
  if ((newView.min == oldView.min) && (newView.max == oldView.max)) {
    return;
  }

  renderer.setXView(newView.min, newView.max);
  updateLayout();
  needsRedraw = true;
  update();
  emit sigViewChanged();
}

bool CPlotWidget::isZoomed() const {
  // zoomed while a view is narrower than the data
  return (rangeOf(renderer.xView()) < rangeOf(data.xExtent())) ||
         (rangeOf(renderer.yView(CPlotData::YSide::eLeft)) < rangeOf(yLimit(CPlotData::YSide::eLeft))) ||
         (rangeOf(renderer.yView(CPlotData::YSide::eRight)) < rangeOf(yLimit(CPlotData::YSide::eRight)));
}

void CPlotWidget::resetZoom() {
  renderer.resetView();
  applyYRanges();
  updateLayout();
  needsRedraw = true;
  update();
}

void CPlotWidget::paintEvent(QPaintEvent* /*e*/) {
  if (ensureBuffer()) {
    updateLayout();
  }

  if (needsRedraw) {
    buffer.fill(Qt::transparent);
    QPainter p(&buffer);
    renderer.render(p, rect(), palette(), highlight || mouseInside, false);
    needsRedraw = false;
  }

  QPainter p(this);
  p.drawImage(0, 0, buffer);
  renderer.renderSelectionAndFocus(p, rect(), palette(), highlight || mouseInside);
  if (overlay) {
    p.setRenderHint(QPainter::Antialiasing);
    overlay(p);
  }
}

void CPlotWidget::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  updateLayout();
  needsRedraw = true;
  update();
}

void CPlotWidget::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if ((e->type() == QEvent::PaletteChange) || (e->type() == QEvent::FontChange)) {
    needsRedraw = true;
    update();
  }
}

void CPlotWidget::enterEvent(QEnterEvent* /*e*/) {
  setMouseInside(true);
  emit sigMouseInside(true);
}

void CPlotWidget::leaveEvent(QEvent* /*e*/) {
  timerHover->stop();
  setMouseInside(false);
  emit sigHover(NOFLOAT);
  emit sigMouseInside(false);
}

void CPlotWidget::mousePressEvent(QMouseEvent* e) {
  // until the next move: a click can open a bubble
  timerHover->stop();
  QToolTip::hideText();
  posPress = e->position();
  posLast = posPress;
  mouseDidMove = false;
  e->accept();
}

void CPlotWidget::mouseMoveEvent(QMouseEvent* e) {
  const QPointF pos = e->position();
  if ((e->buttons() == Qt::LeftButton) && !mouseDidMove && ((pos - posPress).manhattanLength() >= kDragDistance)) {
    mouseDidMove = true;
  }

  if (mouseDidMove) {
    pan(pos - posLast);
    posLast = pos;
  } else {
    emit sigHover(xUnder(pos));
    if (e->buttons() == Qt::NoButton) {
      posHover = pos.toPoint();
      timerHover->start(QWidget::style()->styleHint(QStyle::SH_ToolTip_WakeUpDelay, nullptr, this));
    }
  }
  e->accept();
}

void CPlotWidget::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() == Qt::LeftButton) {
    if (!mouseDidMove) {
      emit sigClicked(xUnder(e->position()), e->position().toPoint());
    }
    mouseDidMove = false;
  }
  e->accept();
}

void CPlotWidget::wheelEvent(QWheelEvent* e) {
  timerHover->stop();
  // the application's modifiers, the wheel's x with Alt, one step per event by the delta's sign
  const Qt::KeyboardModifiers modifiers = QApplication::keyboardModifiers();
  const qint32 delta = modifiers == Qt::AltModifier ? e->angleDelta().x() : e->angleDelta().y();
  const bool zoomIn = flipWheel ? (delta < 0) : (delta > 0);
  const qreal factor = zoomIn ? (1 / kZoomStep) : kZoomStep;

  const bool horizontal = modifiers != Qt::ControlModifier;
  const bool vertical = modifiers != Qt::AltModifier;
  if ((modifiers == Qt::NoModifier) || (modifiers == Qt::ControlModifier) || (modifiers == Qt::AltModifier)) {
    zoom(e->position(), factor, horizontal, vertical);
  }

  QToolTip::showText(mapToGlobal(e->position().toPoint() + QPoint(32, 0)),
                     tr("Hold CTRL key for vertical zoom, only.\nHold ALT key for horizontal zoom, only."), this,
                     QRect(), 500);
  e->accept();
}

void CPlotWidget::slotContextMenu(const QPoint& pos) {
  emit sigMenuAboutToShow(xUnder(pos));
  actionResetZoom->setEnabled(isZoomed());
  menu->exec(mapToGlobal(pos));
}

void CPlotWidget::slotShowHoverText() {
  if (hoverText.isEmpty() || (xUnder(posHover) == NOFLOAT)) {
    return;
  }
  const QPoint margin(kHoverDistance, kHoverDistance);
  QToolTip::showText(mapToGlobal(posHover), hoverText, this, QRect(posHover - margin, posHover + margin));
}

void CPlotWidget::rebuild() {
  const CPlotData::extent_t viewX = renderer.xView();
  const CPlotData::extent_t viewLeft = renderer.yView(CPlotData::YSide::eLeft);
  const CPlotData::extent_t viewRight = renderer.yView(CPlotData::YSide::eRight);

  renderer = CPlotRenderer(data, style);
  renderer.setXView(viewX.min, viewX.max);
  renderer.setYView(CPlotData::YSide::eLeft, viewLeft.min, viewLeft.max);
  renderer.setYView(CPlotData::YSide::eRight, viewRight.min, viewRight.max);

  updateLayout();
  needsRedraw = true;
  update();
}

void CPlotWidget::setMouseInside(bool inside) {
  mouseInside = inside;
  // only the rounded frame shows it
  if (style.frame == CPlotStyle::Frame::eRounded) {
    needsRedraw = true;
    update();
  }
}

CPlotData::extent_t CPlotWidget::yLimit(CPlotData::YSide side) const {
  const CPlotData::extent_t& range = side == CPlotData::YSide::eLeft ? yRangeLeft : yRangeRight;
  return range.isValid() ? range : data.yExtent(side);
}

void CPlotWidget::applyYRanges() {
  for (CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
    const CPlotData::extent_t& range = side == CPlotData::YSide::eLeft ? yRangeLeft : yRangeRight;
    if (range.isValid()) {
      renderer.setYView(side, range.min, range.max);
    }
  }
}

bool CPlotWidget::ensureBuffer() {
  const qreal dpr = devicePixelRatioF();
  const QSize sizeBuffer = (QSizeF(size()) * dpr).toSize();
  if ((buffer.size() == sizeBuffer) && (buffer.devicePixelRatio() == dpr)) {
    return false;
  }
  buffer = QImage(sizeBuffer, QImage::Format_ARGB32_Premultiplied);
  buffer.setDevicePixelRatio(dpr);
  needsRedraw = true;
  return true;
}

void CPlotWidget::updateLayout() {
  ensureBuffer();
  graphArea = renderer.layout(rect(), &buffer);
}

qreal CPlotWidget::xUnder(const QPointF& pos) const {
  if (!graphArea.isValid() || (pos.y() < graphArea.top()) || (pos.y() > graphArea.bottom())) {
    return NOFLOAT;
  }
  return renderer.xAt(qBound(graphArea.left(), pos.x(), graphArea.right()));
}

void CPlotWidget::pan(const QPointF& delta) {
  if (!graphArea.isValid()) {
    return;
  }

  const CPlotData::extent_t viewX = renderer.xView();
  if (viewX.isValid()) {
    const qreal dx = -delta.x() * rangeOf(viewX) / graphArea.width();
    const CPlotData::extent_t view = moved(viewX, data.xExtent(), dx);
    renderer.setXView(view.min, view.max);
  }

  for (CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
    const CPlotData::extent_t viewY = renderer.yView(side);
    if (viewY.isValid()) {
      const qreal dy = delta.y() * rangeOf(viewY) / graphArea.height();
      const CPlotData::extent_t view = moved(viewY, yLimit(side), dy);
      renderer.setYView(side, view.min, view.max);
    }
  }

  updateLayout();
  needsRedraw = true;
  update();
  emit sigViewChanged();
}

void CPlotWidget::zoom(const QPointF& pos, qreal factor, bool horizontal, bool vertical) {
  if (!graphArea.isValid()) {
    return;
  }

  const CPlotData::extent_t viewX = renderer.xView();
  if (horizontal && viewX.isValid()) {
    const qreal center = viewX.min + (pos.x() - graphArea.left()) * rangeOf(viewX) / graphArea.width();
    const CPlotData::extent_t view = zoomed(viewX, data.xExtent(), center, factor, 1.0);
    renderer.setXView(view.min, view.max);
  }

  if (vertical) {
    for (CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
      const CPlotData::extent_t viewY = renderer.yView(side);
      if (!viewY.isValid()) {
        continue;
      }
      const qreal center = viewY.max - (pos.y() - graphArea.top()) * rangeOf(viewY) / graphArea.height();
      const qreal scale = side == CPlotData::YSide::eLeft ? data.yAxisLeft.scale : data.yAxisRight.scale;
      const CPlotData::extent_t view = zoomed(viewY, yLimit(side), center, factor, scale);
      renderer.setYView(side, view.min, view.max);
    }
  }

  updateLayout();
  needsRedraw = true;
  update();
  emit sigViewChanged();
}

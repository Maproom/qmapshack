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

#include "plot/CPlotRenderer.h"

#include <QFontMetrics>
#include <QLocale>
#include <QPaintDevice>
#include <QPainter>
#include <QPalette>
#include <algorithm>
#include <iterator>
#include <limits>
#include <numeric>

#include "theme/CUiTheme.h"

namespace {
constexpr qreal kRectRadius = 3;
constexpr qreal kTicLength = 5;
constexpr qreal kIconOpacity = 0.6;
constexpr qint32 kMarkerBarSmall = 9;
constexpr qint32 kMarkerBarLarge = 21;
constexpr qint32 kMarkerBarMinHeight = 350; /**< rect height above which markers get the large icon */
constexpr qint32 kFrameInset = 4;           /**< the rounded frame: 2 px inset, 2 px wide */
constexpr qreal kSwatchWidth = 20;          /**< legend: line or colour box before a label */
constexpr qreal kFocusDotRadius = 3.5;
constexpr qreal kFocusBoxFrame = 0.5;  /**< opacity of the frame around the values at the focus */
constexpr qreal kFocusLabelReach = 10; /**< a marker closer to the focus than this shows its label */

struct color_pair_t {
  QRgb light;
  QRgb dark;
};

constexpr color_pair_t kSeriesColors[] = {
    {0xff00008b, 0xff6fa8ff},  // blue
    {0xffc00000, 0xffff6b6b},  // red
    {0xffb09000, 0xffffd84d},  // yellow
    {0xff008000, 0xff5bd75b},  // green
    {0xff8000a0, 0xffd08cff},  // purple
    {0xff00808a, 0xff4dd0d8},  // cyan
    {0xffa05000, 0xffffa64d},  // orange
    {0xff505050, 0xffc0c0c0},  // grey
};
static_assert(std::size(kSeriesColors) == CPlotData::kColorCount);
constexpr qreal kFillShare = 0.45;       /**< share of a colour in its fill, the rest background */
constexpr qreal kFillShareDark = 0.6;    /**< the same on a dark background */
constexpr qreal kLiftDark = 0.35;        /**< share of white in the activity colour first, on a dark background */
constexpr qreal kActivityLineHeight = 6; /**< [px] height of the activity line on the x axis */
constexpr qreal kActivityIconSize = 16;  /**< [px] */
constexpr qreal kActivityChipPad = 2;    /**< [px] around the icon */
constexpr qreal kActivityChipOpacity = 0.85;
constexpr qreal kNoActivityFill = 0.14; /**< opacity of the fill in a part without activity */
constexpr qreal kGridShare = 0.28;      /**< share of the text colour in the grid, the rest background */
constexpr color_pair_t kSelectionFill = {0x80006400, 0x802e8b57};
constexpr color_pair_t kSelectionLine = {0xff00ff00, 0xff7cfc00};
constexpr color_pair_t kFocus = {0xffff0000, 0xffff5050};

bool isDark(const QPalette& palette) { return palette.color(QPalette::Base).lightness() < 128; }

QColor pick(const color_pair_t& pair, const QPalette& palette) {
  return QColor::fromRgba(isDark(palette) ? pair.dark : pair.light);
}

/** @return the y of @p points at @p x, linear between two points; NOFLOAT in a gap or outside */
qreal yAt(const QPolygonF& points, qreal x) {
  const auto it = std::lower_bound(points.cbegin(), points.cend(), x,
                                   [](const QPointF& pt, qreal value) { return pt.x() < value; });
  if (it == points.cend() || it->y() == NOFLOAT) {
    return NOFLOAT;
  }
  if (it->x() == x || it == points.cbegin()) {
    return it->x() == x ? it->y() : NOFLOAT;
  }
  const QPointF& before = *(it - 1);
  if (before.y() == NOFLOAT) {
    return NOFLOAT;
  }
  return before.y() + (it->y() - before.y()) * (x - before.x()) / (it->x() - before.x());
}

qreal mapX(const CPlotAxis& axis, const QRectF& area, qreal x) {
  return area.left() + (x - axis.min()) * area.width() / (axis.max() - axis.min());
}

qreal mapY(const CPlotAxis& axis, const QRectF& area, qreal y) {
  return area.bottom() - (y - axis.min()) * area.height() / (axis.max() - axis.min());
}

qint32 scaleWidth(const CPlotAxis& axis, const QFontMetrics& fm) {
  if (!axis.isValid()) {
    return 0;
  }
  qint32 width = 0;
  const QList<CPlotAxis::tic_t>& ticList = axis.tics();
  for (const CPlotAxis::tic_t& tic : ticList) {
    width = qMax(width, fm.horizontalAdvance(tic.label));
  }
  return width;
}

/** @return metrics of @p font on @p device, or on the screen if it is nullptr */
QFontMetrics fontMetrics(const QFont& font, const QPaintDevice* device) {
  return device != nullptr ? QFontMetrics(font, device) : QFontMetrics(font);
}

/** @return the space the rounded frame takes on each side, device pixels */
qint32 frameInset(const CPlotStyle& style) { return style.frame == CPlotStyle::Frame::eRounded ? kFrameInset : 0; }

/** The one gap between the graph, its labels and the border. */
qint32 gap(const CPlotStyle& style, const QFontMetrics& fm) { return style.showMargins ? qMax(2, fm.height() / 4) : 0; }

QString axisText(const CPlotData::axis_t& axis) {
  return axis.unit.isEmpty() ? axis.label : QString("%1 [%2]").arg(axis.label, axis.unit);
}

/** Text with a halo in the background colour, readable on the series' fill. */
void drawHaloText(QPainter& p, const QPointF& pos, const QString& text, const QPalette& palette) {
  p.setPen(palette.color(QPalette::Base));
  for (const QPointF& d : {QPointF(-1, -1), QPointF(0, -1), QPointF(1, -1), QPointF(-1, 0), QPointF(1, 0),
                           QPointF(-1, 1), QPointF(0, 1), QPointF(1, 1)}) {
    p.drawText(pos + d, text);
  }
  p.setPen(palette.color(QPalette::Text));
  p.drawText(pos, text);
}
}  // namespace

CPlotRenderer::CPlotRenderer(const CPlotData& plotData, const CPlotStyle& plotStyle)
    : data(plotData), style(plotStyle) {
  resetView();
}

void CPlotRenderer::setXView(qreal min, qreal max) { viewX = {min, max}; }

void CPlotRenderer::setYView(CPlotData::YSide side, qreal min, qreal max) {
  (side == CPlotData::YSide::eLeft ? viewYLeft : viewYRight) = {min, max};
}

void CPlotRenderer::resetView() {
  viewX = data.xExtent();
  viewYLeft = data.yExtent(CPlotData::YSide::eLeft);
  viewYRight = data.yExtent(CPlotData::YSide::eRight);
}

CPlotData::extent_t CPlotRenderer::yView(CPlotData::YSide side) const {
  return side == CPlotData::YSide::eLeft ? viewYLeft : viewYRight;
}

bool CPlotRenderer::hasData() const {
  const axes_t a = makeAxes();
  return a.x.isValid() && (a.yLeft.isValid() || a.yRight.isValid());
}

QMargins CPlotRenderer::requiredMargins(const QRect& rect, const QPaintDevice* device) const {
  const QFontMetrics fm = fontMetrics(style.font, device);
  const axes_t a = makeAxes();

  const qint32 dx = gap(style, fm);
  const qint32 dy = dx;
  const qint32 textHeight = fm.height();

  qint32 widthX = 0;
  qint32 widthLeft = 0;
  qint32 widthRight = 0;
  if (style.showScales) {
    widthX = scaleWidth(a.x, fm);
    widthLeft = scaleWidth(a.yLeft, fm);
    widthRight = scaleWidth(a.yRight, fm);
    // the first and the last x label reach half their width beyond the graph area
    widthLeft = qMax(widthLeft, widthX / 2);
    widthRight = widthRight > 0 ? qMax(widthRight, widthX / 2) : widthX / 2;
  }

  const bool labelX = style.showAxisLabels && !data.xAxis.label.isEmpty();
  const bool title = style.showTitle && !data.title.isEmpty();
  const bool labelLeft = style.showAxisLabels && a.yLeft.isValid() && !data.yAxisLeft.label.isEmpty();
  const bool labelRight = style.showAxisLabels && a.yRight.isValid() && !data.yAxisRight.label.isEmpty();

  const qint32 frame = frameInset(style);
  // a y label at the top tic reaches half its height above the graph area
  const qint32 halfText = (widthLeft > 0 || widthRight > 0) ? textHeight / 2 : 0;
  const qint32 left = frame + (labelLeft ? textHeight : 0) + widthLeft + dx;
  const qint32 right = frame + dx + widthRight + (labelRight ? textHeight : 0);
  const qint32 bar = markerBarHeight(rect);
  const qint32 legend = hasLegend() ? dy + textHeight : 0;
  const qint32 top = frame + legend + (bar > 0 ? dy + bar : 0) + qMax(dy, halfText);
  const qint32 lines = (labelX ? 1 : 0) + (title ? 1 : 0);
  const qint32 bottom = frame + dy + (widthX > 0 ? textHeight : 0) + lines * textHeight;

  return {qMax(left, minMargins.left()), qMax(top, minMargins.top()), qMax(right, minMargins.right()),
          qMax(bottom, minMargins.bottom())};
}

QRectF CPlotRenderer::layout(const QRect& rect, const QPaintDevice* device) {
  paintDevice = device;
  axes = makeAxes();
  graphArea = QRectF(rect).marginsRemoved(requiredMargins(rect, device).toMarginsF());
  return graphArea;
}

void CPlotRenderer::render(QPainter& p, const QRect& rect, const QPalette& palette, bool highlight,
                           bool withSelectionAndFocus) {
  p.save();
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setRenderHint(QPainter::TextAntialiasing, true);
  p.setFont(style.font);

  if (style.frame == CPlotStyle::Frame::eRounded) {
    p.setOpacity(highlight ? 1.0 : kIconOpacity);
    p.setPen(QPen(palette.color(highlight ? QPalette::Highlight : QPalette::Text), 2));
    p.setBrush(palette.color(QPalette::Base));
    p.drawRoundedRect(QRectF(rect).adjusted(2, 2, -2, -2), kRectRadius, kRectRadius);
  } else {
    p.fillRect(rect, palette.color(QPalette::Base));
  }

  layout(rect, p.device());
  if (!hasData()) {
    p.setPen(palette.color(QPalette::Text));
    p.drawText(rect, Qt::AlignCenter | Qt::TextWordWrap,
               data.hint.isEmpty() ? tr("No data for this track") : data.hint);
    p.restore();
    return;
  }
  // too small for the margins
  if (!graphArea.isValid()) {
    p.restore();
    return;
  }

  const QFontMetrics fm = fontMetrics(style.font, paintDevice);
  drawMarkers(p, palette, rect);
  drawSeries(p, palette);
  drawAxisLabels(p, palette, rect, fm);
  drawScales(p, palette, fm);
  drawGrid(p, palette);
  drawActivityLine(p, palette);
  drawExtents(p, palette, fm);

  p.setPen(QPen(palette.color(QPalette::Text), 2));
  p.setBrush(Qt::NoBrush);
  p.drawRect(graphArea);

  drawLegend(p, palette, rect, fm);
  drawMarkerLabels(p, palette);
  p.restore();
  if (withSelectionAndFocus) {
    renderSelectionAndFocus(p, rect, palette, highlight);
  }
}

void CPlotRenderer::renderSelectionAndFocus(QPainter& p, const QRect& rect, const QPalette& palette,
                                            bool highlight) const {
  if (!hasData() || !graphArea.isValid()) {
    return;
  }
  p.save();
  if (style.frame == CPlotStyle::Frame::eRounded) {
    p.setOpacity(highlight ? 1.0 : kIconOpacity);
  }
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setRenderHint(QPainter::TextAntialiasing, true);
  p.setFont(style.font);
  drawSelection(p, palette);
  drawFocus(p, palette);
  drawFocusLabel(p, palette, rect);
  drawFocusValues(p, palette, rect);
  p.restore();
}

qreal CPlotRenderer::xAt(qreal px) const {
  if (!axes.x.isValid() || graphArea.width() <= 0 || px < graphArea.left() || px > graphArea.right()) {
    return NOFLOAT;
  }
  return axes.x.min() + (px - graphArea.left()) * (axes.x.max() - axes.x.min()) / graphArea.width();
}

qreal CPlotRenderer::pxOf(qreal x) const {
  if (!axes.x.isValid() || x == NOFLOAT || x < axes.x.min() || x > axes.x.max()) {
    return NOFLOAT;
  }
  return mapX(axes.x, graphArea, x);
}

QColor CPlotRenderer::colorOf(qsizetype idx, const QPalette& palette) const {
  const qint32 colorIdx = data.series()[idx].colorIdx;
  return seriesColor(colorIdx >= 0 ? colorIdx : idx, palette);
}

QColor CPlotRenderer::activityLineColor(const QColor& color, const QPalette& palette) {
  return isDark(palette) ? mixed(color, Qt::white, kLiftDark) : color;
}

QColor CPlotRenderer::fillColor(const QColor& color, const QPalette& palette) {
  const QColor& base = palette.color(QPalette::Base);
  if (isDark(palette)) {
    // dark colours would vanish in a dark background
    return mixed(base, mixed(color, Qt::white, kLiftDark), kFillShareDark);
  }
  return mixed(base, color, kFillShare);
}

QColor CPlotRenderer::seriesColor(qsizetype idx, const QPalette& palette) {
  constexpr qsizetype n = std::size(kSeriesColors);
  return pick(kSeriesColors[idx % n], palette);
}

QList<QPolygonF> CPlotRenderer::visibleRuns(const QPolygonF& points, qreal x1, qreal x2) {
  QList<QPolygonF> runs;
  QPolygonF run;
  auto flush = [&]() {
    if (!run.isEmpty()) {
      runs << run;
      run.clear();
    }
  };

  for (qsizetype i = 0; i < points.size(); i++) {
    const QPointF& b = points[i];
    if (b.y() == NOFLOAT) {
      flush();
      continue;
    }
    if (i == 0 || points[i - 1].y() == NOFLOAT) {
      if (x1 <= b.x() && b.x() <= x2) {
        run << b;
      }
      continue;
    }

    const QPointF& a = points[i - 1];
    if ((a.x() < x1 && b.x() < x1) || (a.x() > x2 && b.x() > x2)) {
      flush();
      continue;
    }

    // one end outside means a.x() != b.x()
    auto at = [&](qreal x) { return QPointF(x, a.y() + (b.y() - a.y()) * (x - a.x()) / (b.x() - a.x())); };
    const QPointF ca = a.x() < x1 ? at(x1) : (a.x() > x2 ? at(x2) : a);
    const QPointF cb = b.x() < x1 ? at(x1) : (b.x() > x2 ? at(x2) : b);
    if (run.isEmpty() || run.last() != ca) {
      flush();
      run << ca;
    }
    run << cb;
  }
  flush();
  return runs;
}

CPlotRenderer::axes_t CPlotRenderer::makeAxes() const {
  axes_t a;
  if (viewX.isValid()) {
    a.x = CPlotAxis(data.xKind, viewX.min, viewX.max, data.xAxis.scale, data.timeZone);
  }
  if (viewYLeft.isValid()) {
    a.yLeft = CPlotAxis(CPlotAxis::Kind::eLinear, viewYLeft.min, viewYLeft.max, data.yAxisLeft.scale);
  }
  if (viewYRight.isValid()) {
    a.yRight = CPlotAxis(CPlotAxis::Kind::eLinear, viewYRight.min, viewYRight.max, data.yAxisRight.scale);
  }
  return a;
}

const CPlotAxis& CPlotRenderer::axisY(CPlotData::YSide side) const {
  return side == CPlotData::YSide::eLeft ? axes.yLeft : axes.yRight;
}

qreal CPlotRenderer::pyOf(CPlotData::YSide side, qreal y) const {
  const CPlotAxis& axis = axisY(side);
  if (!axis.isValid() || y == NOFLOAT) {
    return NOFLOAT;
  }
  return mapY(axis, graphArea, y);
}

qint32 CPlotRenderer::markerBarHeight(const QRect& rect) const {
  if (!style.showMarkers || data.markers.isEmpty()) {
    return 0;
  }
  return rect.height() > kMarkerBarMinHeight ? kMarkerBarLarge : kMarkerBarSmall;
}

void CPlotRenderer::drawSeries(QPainter& p, const QPalette& palette) const {
  p.save();
  p.setClipRect(graphArea);

  const QList<CPlotData::series_t>& series = data.series();
  for (qsizetype idx = 0; idx < series.size(); idx++) {
    const CPlotData::series_t& item = series[idx];
    const CPlotAxis& axisYItem = axisY(item.side);
    if (!axisYItem.isValid()) {
      continue;
    }

    const qreal base = mapY(axisYItem, graphArea, qBound(axisYItem.min(), 0.0, axisYItem.max()));
    const QColor color = colorOf(idx, palette);
    // the first series is filled down to the base if it has a fill, in the activity colours if they are not a line
    const bool isFilled = idx == 0 && data.isFirstFilled;
    const bool fillActivities = isFilled && style.showActivities && !data.isXRangeLine && !data.xranges.isEmpty();
    if (fillActivities) {
      drawActivityFill(p, palette, item, axisYItem, base);
    }

    const QList<QPolygonF>& runs = visibleRuns(item.points, axes.x.min(), axes.x.max());
    for (const QPolygonF& run : runs) {
      QPolygonF line;
      for (const QPointF& pt : run) {
        line << QPointF(mapX(axes.x, graphArea, pt.x()), mapY(axisYItem, graphArea, pt.y()));
      }

      if (isFilled && !fillActivities) {
        QPolygonF area = line;
        area.prepend(QPointF(line.first().x(), base));
        area.append(QPointF(line.last().x(), base));
        p.setPen(Qt::NoPen);
        p.setBrush(fillColor(color, palette));
        p.drawPolygon(area, Qt::WindingFill);
      }

      p.setPen(QPen(color, style.lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      if (line.size() == 1) {
        p.drawPoint(line.first());
      } else {
        p.drawPolyline(line);
      }
    }
  }
  p.restore();
}

void CPlotRenderer::drawActivityFill(QPainter& p, const QPalette& palette, const CPlotData::series_t& item,
                                     const CPlotAxis& axisYItem, qreal base) const {
  p.setPen(Qt::NoPen);
  for (const CPlotData::xrange_t& range : data.xranges) {
    if (range.x1 == NOFLOAT || range.x2 == NOFLOAT) {
      continue;
    }
    const qreal x1 = qMax(qMin(range.x1, range.x2), axes.x.min());
    const qreal x2 = qMin(qMax(range.x1, range.x2), axes.x.max());
    if (x1 >= x2) {
      continue;
    }

    // a range without a colour is a part without activity
    QColor fill = palette.color(QPalette::Text);
    fill.setAlphaF(kNoActivityFill);
    if (range.color.isValid()) {
      fill = fillColor(range.color, palette);
    }
    p.setBrush(fill);
    const QList<QPolygonF>& runs = visibleRuns(item.points, x1, x2);
    for (const QPolygonF& run : runs) {
      QPolygonF area;
      area << QPointF(mapX(axes.x, graphArea, run.first().x()), base);
      for (const QPointF& pt : run) {
        area << QPointF(mapX(axes.x, graphArea, pt.x()), mapY(axisYItem, graphArea, pt.y()));
      }
      area << QPointF(mapX(axes.x, graphArea, run.last().x()), base);
      p.drawPolygon(area, Qt::WindingFill);
    }
  }
}

void CPlotRenderer::drawActivityLine(QPainter& p, const QPalette& palette) const {
  if (!style.showActivities || !data.isXRangeLine || data.series().isEmpty()) {
    return;
  }

  p.save();
  p.setClipRect(graphArea);
  p.setPen(Qt::NoPen);
  const qreal sizeChip = kActivityIconSize + 2 * kActivityChipPad;
  QColor colorChip = palette.color(QPalette::Base);
  colorChip.setAlphaF(kActivityChipOpacity);
  const CPlotAxis& axisFirst = axisY(data.series().first().side);
  for (const CPlotData::xrange_t& range : data.xranges) {
    if (range.x1 == NOFLOAT || range.x2 == NOFLOAT || !range.color.isValid()) {
      continue;
    }
    const qreal xFrom = qMax(qMin(range.x1, range.x2), axes.x.min());
    const qreal xTo = qMin(qMax(range.x1, range.x2), axes.x.max());
    if (xFrom >= xTo) {
      continue;
    }
    const qreal x1 = mapX(axes.x, graphArea, xFrom);
    const qreal x2 = mapX(axes.x, graphArea, xTo);
    p.fillRect(QRectF(x1, graphArea.bottom() - kActivityLineHeight, x2 - x1, kActivityLineHeight),
               activityLineColor(range.color, palette));

    // where an activity starts, a line up to the first series
    const qreal y = qMin(range.x1, range.x2) > axes.x.min() && axisFirst.isValid()
                        ? yAt(data.series().first().points, xFrom)
                        : NOFLOAT;
    if (y != NOFLOAT) {
      p.setPen(QPen(activityLineColor(range.color, palette), 1));
      p.drawLine(QPointF(x1, graphArea.bottom()), QPointF(x1, mapY(axisFirst, graphArea, y)));
      p.setPen(Qt::NoPen);
    }

    // an icon that does not fit into its range is left out
    if (range.icon.isNull() || (x2 - x1) < sizeChip) {
      continue;
    }
    const QRectF rectChip((x1 + x2 - sizeChip) / 2, graphArea.bottom() - kActivityLineHeight - sizeChip - 1, sizeChip,
                          sizeChip);
    p.setBrush(colorChip);
    p.drawRoundedRect(rectChip, kRectRadius, kRectRadius);
    range.icon.paint(
        &p,
        rectChip.adjusted(kActivityChipPad, kActivityChipPad, -kActivityChipPad, -kActivityChipPad).toAlignedRect());
  }
  p.restore();
}

void CPlotRenderer::drawSelection(QPainter& p, const QPalette& palette) const {
  if (data.selectionX1 == NOFLOAT || data.selectionX2 == NOFLOAT || data.series().isEmpty()) {
    return;
  }

  const CPlotData::series_t& item = data.series().first();
  const CPlotAxis& axisYItem = axisY(item.side);
  if (!axisYItem.isValid()) {
    return;
  }

  const qreal x1 = qMax(qMin(data.selectionX1, data.selectionX2), axes.x.min());
  const qreal x2 = qMin(qMax(data.selectionX1, data.selectionX2), axes.x.max());
  if (x1 > x2) {
    return;
  }

  p.save();
  p.setClipRect(graphArea);
  const qreal base = mapY(axisYItem, graphArea, qBound(axisYItem.min(), 0.0, axisYItem.max()));
  const QList<QPolygonF>& runs = visibleRuns(item.points, x1, x2);
  for (const QPolygonF& run : runs) {
    QPolygonF line;
    for (const QPointF& pt : run) {
      line << QPointF(mapX(axes.x, graphArea, pt.x()), mapY(axisYItem, graphArea, pt.y()));
    }
    QPolygonF area = line;
    area.prepend(QPointF(line.first().x(), base));
    area.append(QPointF(line.last().x(), base));
    p.setPen(Qt::NoPen);
    p.setBrush(pick(kSelectionFill, palette));
    p.drawPolygon(area, Qt::WindingFill);

    p.setPen(QPen(pick(kSelectionLine, palette), style.lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(line);
  }

  p.setPen(QPen(colorOf(0, palette), 2));
  for (const qreal x : {data.selectionX1, data.selectionX2}) {
    const qreal px = pxOf(x);
    if (px != NOFLOAT) {
      p.drawLine(QPointF(px, graphArea.top()), QPointF(px, graphArea.bottom()));
    }
  }
  p.restore();
}

void CPlotRenderer::drawMarkers(QPainter& p, const QPalette& palette, const QRect& rect) const {
  if (!style.showMarkers) {
    return;
  }

  // icons one gap below the top or the legend, as in requiredMargins()
  const QFontMetrics fm = fontMetrics(style.font, paintDevice);
  const qint32 barHeight = markerBarHeight(rect);
  const qint32 legend = hasLegend() ? gap(style, fm) + fm.height() : 0;
  const qreal iconTop = rect.top() + frameInset(style) + legend + gap(style, fm);

  for (const CPlotData::marker_t& marker : data.markers) {
    const qreal px = pxOf(marker.x);
    if (px == NOFLOAT) {
      continue;
    }

    if (!marker.icon.isNull()) {
      const QRectF rectIcon(px - barHeight / 2.0, iconTop, barHeight, barHeight);
      marker.icon.paint(&p, rectIcon.toRect());
    }

    const qreal py = pyOf(marker.side, marker.y);
    if (py == NOFLOAT) {
      continue;
    }
    const QPointF top(px, graphArea.top());
    const QPointF bottom(px, qBound(graphArea.top(), py, graphArea.bottom()));
    p.setPen(QPen(palette.color(QPalette::Base), 3));
    p.drawLine(top, bottom);
    p.setPen(QPen(palette.color(QPalette::Text), 1));
    p.drawLine(top, bottom);
  }
}

void CPlotRenderer::drawMarkerLabels(QPainter& p, const QPalette& palette) const {
  if (!style.showMarkers || !style.showMarkerLabels) {
    return;
  }

  p.save();
  QFont font = style.font;
  font.setBold(true);
  p.setFont(font);
  const QFontMetrics fm = fontMetrics(font, paintDevice);

  for (const CPlotData::marker_t& marker : data.markers) {
    const qreal px = pxOf(marker.x);
    if (px == NOFLOAT || marker.label.isEmpty()) {
      continue;
    }
    p.save();
    p.translate(px, graphArea.top());
    p.rotate(90);
    drawHaloText(p, QPointF(5, fm.ascent() / 2.0 - 3), marker.label, palette);
    p.restore();
  }
  p.restore();
}

void CPlotRenderer::drawGrid(QPainter& p, const QPalette& palette) const {
  p.save();
  // QPalette::Mid is a bevel shade, as dark as the background in a dark palette
  p.setPen(QPen(mixed(palette.color(QPalette::Base), palette.color(QPalette::Text), kGridShare), 1, Qt::DotLine));

  const QList<CPlotAxis::tic_t>& ticsX = axes.x.tics();
  for (const CPlotAxis::tic_t& tic : ticsX) {
    const qreal px = mapX(axes.x, graphArea, tic.val);
    p.drawLine(QPointF(px, graphArea.top()), QPointF(px, graphArea.bottom()));
  }

  const CPlotData::YSide side = axes.yLeft.isValid() ? CPlotData::YSide::eLeft : CPlotData::YSide::eRight;
  const CPlotAxis& axisYGrid = axisY(side);
  const QList<CPlotAxis::tic_t>& ticsY = axisYGrid.tics();
  for (const CPlotAxis::tic_t& tic : ticsY) {
    const qreal py = mapY(axisYGrid, graphArea, tic.val);
    p.drawLine(QPointF(graphArea.left(), py), QPointF(graphArea.right(), py));
  }

  // minimum and maximum of the data, when the view shows more
  const CPlotData::extent_t extent = data.yExtent(side);
  for (const qreal y : {extent.min, extent.max}) {
    if (extent.isValid() && axisYGrid.min() < y && y < axisYGrid.max()) {
      const qreal py = mapY(axisYGrid, graphArea, y);
      p.drawLine(QPointF(graphArea.left(), py), QPointF(graphArea.right(), py));
    }
  }

  // tic marks inside the frame, at each edge those of its own axis
  const CPlotAxis& axisYRight = axes.yRight.isValid() ? axes.yRight : axisYGrid;
  p.setPen(QPen(palette.color(QPalette::Text), 2));
  for (const CPlotAxis::tic_t& tic : ticsX) {
    const qreal px = mapX(axes.x, graphArea, tic.val);
    p.drawLine(QPointF(px, graphArea.bottom()), QPointF(px, graphArea.bottom() - kTicLength));
    p.drawLine(QPointF(px, graphArea.top()), QPointF(px, graphArea.top() + kTicLength));
  }
  for (const CPlotAxis::tic_t& tic : ticsY) {
    const qreal py = mapY(axisYGrid, graphArea, tic.val);
    p.drawLine(QPointF(graphArea.left(), py), QPointF(graphArea.left() + kTicLength, py));
  }
  const QList<CPlotAxis::tic_t>& ticList = axisYRight.tics();
  for (const CPlotAxis::tic_t& tic : ticList) {
    const qreal py = mapY(axisYRight, graphArea, tic.val);
    p.drawLine(QPointF(graphArea.right(), py), QPointF(graphArea.right() - kTicLength, py));
  }
  p.restore();
}

void CPlotRenderer::drawScales(QPainter& p, const QPalette& palette, const QFontMetrics& fm) const {
  if (!style.showScales) {
    return;
  }

  p.save();
  p.setPen(palette.color(QPalette::Text));
  const qreal dx = gap(style, fm);
  const qreal dy = dx;

  // x: skip a label that would overlap the one before
  qreal lastRight = -std::numeric_limits<qreal>::max();
  const QList<CPlotAxis::tic_t>& ticList = axes.x.tics();
  for (const CPlotAxis::tic_t& tic : ticList) {
    const qreal width = fm.horizontalAdvance(tic.label);
    const QRectF rectText(mapX(axes.x, graphArea, tic.val) - width / 2, graphArea.bottom() + dy, width, fm.height());
    if (rectText.left() < lastRight + 5) {
      continue;
    }
    p.drawText(rectText, Qt::AlignCenter, tic.label);
    lastRight = rectText.right();
  }

  for (const CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
    const CPlotAxis& axis = axisY(side);
    if (!axis.isValid()) {
      continue;
    }
    const bool isLeft = side == CPlotData::YSide::eLeft;
    const Qt::Alignment align = (isLeft ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter;
    // wider than any label; the alignment puts the text next to the graph area
    constexpr qreal kWidth = 10000;
    auto rectAt = [&](qreal y) {
      const qreal top = mapY(axis, graphArea, y) - fm.height() / 2.0;
      return isLeft ? QRectF(graphArea.left() - dx - kWidth, top, kWidth, fm.height())
                    : QRectF(graphArea.right() + dx, top, kWidth, fm.height());
    };

    // every tic, or every 2nd, 5th or 10th, so that the labels don't overlap
    const qreal distance = axis.interval() * graphArea.height() / (axis.max() - axis.min());
    qint64 every = 1;
    for (const qint64 n : {1, 2, 5, 10}) {
      every = n;
      if (n * distance >= fm.height()) {
        break;
      }
    }
    const QList<CPlotAxis::tic_t>& tics = axis.tics();
    QList<CPlotAxis::tic_t> labelled;
    for (const CPlotAxis::tic_t& tic : tics) {
      if (qRound64(tic.val / axis.interval()) % every == 0) {
        labelled << tic;
      }
    }
    // a low graph can have fewer than two of them: the ends of the scale, if both have room
    if (labelled.size() < 2 && !tics.isEmpty()) {
      labelled = {tics.first()};
      if (rectAt(tics.first().val).top() - rectAt(tics.last().val).top() >= fm.height()) {
        labelled << tics.last();
      }
    }
    for (const CPlotAxis::tic_t& tic : std::as_const(labelled)) {
      p.drawText(rectAt(tic.val), align, tic.label);
    }
  }
  p.restore();
}

void CPlotRenderer::drawExtents(QPainter& p, const QPalette& palette, const QFontMetrics& fm) const {
  if (!style.showScales) {
    return;
  }

  constexpr qreal kSpace = 2;
  const qreal dx = kTicLength + gap(style, fm);
  for (const CPlotData::YSide side : {CPlotData::YSide::eLeft, CPlotData::YSide::eRight}) {
    const CPlotAxis& axis = axisY(side);
    const CPlotData::extent_t extent = data.yExtent(side);
    if (!axis.isValid() || !extent.isValid()) {
      continue;
    }

    qreal lastTop = -std::numeric_limits<qreal>::max();
    // the maximum goes first where both have no room; flat data has one number
    for (const bool isMax : {true, false}) {
      const qreal y = isMax ? extent.max : extent.min;
      const qreal py = mapY(axis, graphArea, y);
      // a view set from a limit can miss the value by rounding
      const bool isInView = graphArea.top() - 0.5 <= py && py <= graphArea.bottom() + 0.5;
      if (!isInView || (!isMax && extent.min == extent.max)) {
        continue;
      }
      // on the side of its line away from the data, if there is room
      const qreal above = py - kSpace - fm.height();
      const qreal below = py + kSpace;
      const bool isAbove = isMax ? above >= graphArea.top() : below + fm.height() > graphArea.bottom();
      const qreal top = isAbove ? above : below;
      if (top < graphArea.top() || top + fm.height() > graphArea.bottom() || qAbs(top - lastTop) < fm.height()) {
        continue;
      }
      lastTop = top;

      const QString& text = axis.fineLabel(y);
      const qreal x =
          side == CPlotData::YSide::eLeft ? graphArea.left() + dx : graphArea.right() - dx - fm.horizontalAdvance(text);
      drawHaloText(p, QPointF(x, top + fm.ascent()), text, palette);
    }
  }
}

void CPlotRenderer::drawAxisLabels(QPainter& p, const QPalette& palette, const QRect& outer,
                                   const QFontMetrics& fm) const {
  // inside the rounded frame, as in requiredMargins()
  const qint32 frame = frameInset(style);
  const QRect rect = outer.adjusted(frame, frame, -frame, -frame);
  p.save();
  p.setPen(palette.color(QPalette::Text));
  const qreal dy = gap(style, fm);

  // bottom up: title, then the x label above it
  qreal y = rect.bottom() + 1 - dy;
  if (style.showTitle && !data.title.isEmpty()) {
    y -= fm.height();
    p.drawText(QRectF(graphArea.left(), y, graphArea.width(), fm.height()), Qt::AlignCenter, data.title);
  }

  if (!style.showAxisLabels) {
    p.restore();
    return;
  }

  if (!data.xAxis.label.isEmpty()) {
    y -= fm.height();
    p.drawText(QRectF(graphArea.left(), y, graphArea.width(), fm.height()), Qt::AlignCenter, axisText(data.xAxis));
  }

  if (axes.yLeft.isValid() && !data.yAxisLeft.label.isEmpty()) {
    p.save();
    p.translate(rect.left(), graphArea.bottom());
    p.rotate(-90);
    p.drawText(QRectF(0, 0, graphArea.height(), fm.height()), Qt::AlignCenter, axisText(data.yAxisLeft));
    p.restore();
  }

  if (axes.yRight.isValid() && !data.yAxisRight.label.isEmpty()) {
    p.save();
    p.translate(rect.right() + 1, graphArea.top());
    p.rotate(90);
    p.drawText(QRectF(0, 0, graphArea.height(), fm.height()), Qt::AlignCenter, axisText(data.yAxisRight));
    p.restore();
  }
  p.restore();
}

QList<const CPlotData::xrange_t*> CPlotRenderer::legendActivities() const {
  QList<const CPlotData::xrange_t*> activities;
  if (!style.showActivities) {
    return activities;
  }
  QStringList seen;
  for (const CPlotData::xrange_t& range : data.xranges) {
    if (range.color.isValid() && !seen.contains(range.label)) {
      seen << range.label;
      activities << &range;
    }
  }
  return activities;
}

QList<qsizetype> CPlotRenderer::seriesInListOrder() const {
  const QList<CPlotData::series_t>& series = data.series();
  QList<qsizetype> order(series.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(),
                   [&series](qsizetype i1, qsizetype i2) { return series[i1].listPos < series[i2].listPos; });
  return order;
}

bool CPlotRenderer::hasLegend() const {
  return style.showLegend && (data.series().size() >= 2 || !legendActivities().isEmpty());
}

void CPlotRenderer::drawLegend(QPainter& p, const QPalette& palette, const QRect& rect, const QFontMetrics& fm) const {
  if (!hasLegend()) {
    return;
  }

  // one row above the graph: the series if there are two or more, each activity once
  const QList<CPlotData::series_t>& series = data.series();
  const qsizetype seriesCount = series.size() < 2 ? 0 : series.size();
  const qreal h = fm.ascent() * 0.8;
  const qreal y = rect.top() + frameInset(style) + gap(style, fm) + fm.ascent();
  qreal x = graphArea.left();

  p.save();
  p.setClipRect(rect);
  auto label = [&](const QString& text) {
    p.setPen(palette.color(QPalette::Text));
    p.drawText(QPointF(x + (kSwatchWidth + 4), y), text);
    x += (kSwatchWidth + 4) + fm.horizontalAdvance(text) + 2 * fm.horizontalAdvance('X');
  };
  const QList<qsizetype>& order = seriesInListOrder();
  for (qsizetype n = 0; n < seriesCount; n++) {
    const qsizetype idx = order[n];
    const CPlotData::series_t& item = series[idx];
    p.setPen(QPen(colorOf(idx, palette), style.lineWidth));
    p.drawLine(QPointF(x, y - h / 2), QPointF(x + kSwatchWidth, y - h / 2));
    label(item.label);
  }
  const QList<const CPlotData::xrange_t*>& ranges = legendActivities();
  for (const CPlotData::xrange_t* range : ranges) {
    // as in the graph, framed in the text colour to show on any background
    const QColor swatch =
        data.isXRangeLine ? activityLineColor(range->color, palette) : fillColor(range->color, palette);
    p.setPen(QPen(palette.color(QPalette::Text), 1));
    p.setBrush(swatch);
    p.drawRect(QRectF(x + 0.5, y - h + 0.5, (kSwatchWidth - 1), h - 1));
    label(range->label);
  }
  p.restore();
}

void CPlotRenderer::drawFocus(QPainter& p, const QPalette& palette) const {
  const qreal px = pxOf(data.focusX);
  if (px == NOFLOAT) {
    return;
  }
  p.save();
  p.setPen(QPen(pick(kFocus, palette), 2));
  p.drawLine(QPointF(px, graphArea.top()), QPointF(px, graphArea.bottom()));
  p.restore();
}

void CPlotRenderer::drawFocusValues(QPainter& p, const QPalette& palette, const QRect& rect) const {
  const qreal px = pxOf(data.focusX);
  if (!style.showFocusValues || (px == NOFLOAT)) {
    return;
  }

  struct line_t {
    QString text;
    QColor color;
  };
  QList<line_t> lines;
  p.save();
  p.setPen(QPen(palette.color(QPalette::Base), 1));
  p.setBrush(pick(kFocus, palette));
  QLocale plain;
  plain.setNumberOptions(QLocale::OmitGroupSeparator);
  const QList<qsizetype>& order = seriesInListOrder();
  for (const qsizetype idx : order) {
    const CPlotData::series_t& item = data.series()[idx];
    const qreal y = data.focusValue(idx);
    if (y == NOFLOAT) {
      continue;
    }
    const CPlotData::axis_t& axis = item.side == CPlotData::YSide::eLeft ? data.yAxisLeft : data.yAxisRight;
    const QString& number = plain.toString(y * axis.scale, 'f', item.digits);
    lines << line_t{axis.unit.isEmpty() ? number : number + " " + axis.unit, colorOf(idx, palette)};

    // outside the graph while zoomed or beyond a limit
    const qreal py = pyOf(item.side, y);
    if ((py != NOFLOAT) && (graphArea.top() <= py) && (py <= graphArea.bottom())) {
      p.drawEllipse(QPointF(px, py), kFocusDotRadius, kFocusDotRadius);
    }
  }
  if (lines.isEmpty() || !isValueBoxShown) {
    p.restore();
    return;
  }

  const QFontMetrics fm = fontMetrics(style.font, paintDevice);
  constexpr qreal kPadX = 5;
  constexpr qreal kPadY = 2;
  constexpr qreal kDistance = 6;
  qreal width = 0;
  for (const line_t& line : std::as_const(lines)) {
    width = qMax(width, qreal(fm.horizontalAdvance(line.text)));
  }

  // right of the focus line, left of it where there is no room; a low graph lets it reach beyond the graph area
  QRectF box(px + kDistance, graphArea.top() + kDistance, width + 2 * kPadX, lines.size() * fm.height() + 2 * kPadY);
  if (box.right() > graphArea.right()) {
    box.moveRight(px - kDistance);
  }
  box.moveLeft(qMax(box.left(), qreal(rect.left())));
  box.moveTop(qMax(qMin(box.top(), rect.bottom() - box.height()), qreal(rect.top())));

  QColor frame = palette.color(QPalette::Text);
  frame.setAlphaF(kFocusBoxFrame);
  p.setPen(QPen(frame, 1));
  p.setBrush(palette.color(QPalette::Base));
  p.drawRoundedRect(box, kRectRadius, kRectRadius);
  qreal y = box.top() + kPadY + fm.ascent();
  for (const line_t& line : std::as_const(lines)) {
    p.setPen(line.color);
    p.drawText(QPointF(box.left() + kPadX, y), line.text);
    y += fm.height();
  }
  p.restore();
}

void CPlotRenderer::drawFocusLabel(QPainter& p, const QPalette& palette, const QRect& rect) const {
  const qreal pxFocus = pxOf(data.focusX);
  if (!style.showMarkers || style.showMarkerLabels || (pxFocus == NOFLOAT)) {
    return;
  }

  const CPlotData::marker_t* nearest = nullptr;
  qreal distance = kFocusLabelReach;
  for (const CPlotData::marker_t& marker : data.markers) {
    const qreal px = pxOf(marker.x);
    if ((px == NOFLOAT) || marker.label.isEmpty() || (qAbs(px - pxFocus) >= distance)) {
      continue;
    }
    distance = qAbs(px - pxFocus);
    nearest = &marker;
  }
  if (nearest == nullptr) {
    return;
  }

  p.save();
  QFont font = style.font;
  font.setBold(true);
  p.setFont(font);
  const QFontMetrics fm = fontMetrics(font, paintDevice);

  // centred on the marker just above the graph, kept inside the rect
  QRectF box = fm.boundingRect(nearest->label).toRectF().adjusted(-3, -2, 3, 0);
  box.moveCenter(QPointF(pxOf(nearest->x), graphArea.top() - fm.height() / 2.0 - fm.descent()));
  if (box.left() < rect.left()) {
    box.moveLeft(rect.left());
  } else if (box.right() > rect.right()) {
    box.moveRight(rect.right());
  }

  p.setPen(Qt::NoPen);
  p.setBrush(palette.color(QPalette::Base));
  p.drawRoundedRect(box, kRectRadius, kRectRadius);
  p.setPen(palette.color(QPalette::Text));
  p.drawText(box, Qt::AlignCenter, nearest->label);
  p.restore();
}

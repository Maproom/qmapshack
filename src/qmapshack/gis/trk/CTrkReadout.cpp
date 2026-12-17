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

#include "gis/trk/CTrkReadout.h"

#include <QEvent>
#include <QPainter>

/** space around the table */
constexpr qint32 kPadX = 5;
constexpr qint32 kPadY = 2;
/** space between two columns */
constexpr qint32 kGapColumn = 14;
/** space between value, percentage and rate */
constexpr qint32 kGapPart = 5;
/** opacity of names and percentages */
constexpr qreal kAlphaDim = 0.65;

/** text colour of the range on a light and on a dark background */
constexpr QRgb kRangeLight = 0xff1b6ca8;
constexpr QRgb kRangeDark = 0xff62b4ec;

static QString toolTipCell(const CTrkReadout::row_t& row, qsizetype idx) {
  if (idx >= row.cells.size()) {
    return "";
  }
  const CTrkReadout::cell_t& cell = row.cells[idx];
  QString str = cell.text.toHtmlEscaped();
  for (const QString& part : {cell.percent, cell.rate}) {
    if (!part.isEmpty()) {
      str += ", " + part.toHtmlEscaped();
    }
  }
  return str;
}

CTrkReadout::CTrkReadout(QWidget* parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void CTrkReadout::setColumns(const QList<column_t>& newColumns) {
  if (columns == newColumns) {
    return;
  }
  columns = newColumns;
  widths = QList<width_t>(columns.size());
  widthTitle = 0;
  point = {};
  range = {};
  update();
}

void CTrkReadout::reserve(const row_t& row) {
  const QFontMetrics& fm = fontMetrics();
  widthTitle = qMax(widthTitle, fm.horizontalAdvance(row.title));
  for (qsizetype i = 0; i < qMin(widths.size(), row.cells.size()); i++) {
    const cell_t& cell = row.cells[i];
    width_t& width = widths[i];
    width.text = qMax(width.text, fm.horizontalAdvance(cell.text));
    width.percent = qMax(width.percent, fm.horizontalAdvance(cell.percent));
    width.rate = qMax(width.rate, fm.horizontalAdvance(cell.rate));
  }
  update();
}

void CTrkReadout::setPoint(const row_t& row) {
  point = row;
  reserve(point);
}

void CTrkReadout::setRange(const row_t& row) {
  range = row;
  reserve(range);
}

qint32 CTrkReadout::partsWidth(qsizetype idx, const fit_t& fit) const {
  const width_t& width = widths[idx];
  qint32 sum = 0;
  if (fit.percent && width.percent > 0) {
    sum += kGapPart + width.percent;
  }
  if (fit.rate && width.rate > 0) {
    sum += kGapPart + width.rate;
  }
  return sum;
}

qint32 CTrkReadout::columnWidth(qsizetype idx, const fit_t& fit) const {
  return qMax(widths[idx].text, fontMetrics().horizontalAdvance(columns[idx].name)) + partsWidth(idx, fit);
}

qint32 CTrkReadout::tableWidth(const fit_t& fit) const {
  const QFontMetrics& fm = fontMetrics();
  qint32 sum = qMax(widthTitle, qMax(fm.horizontalAdvance(tr("Point")), fm.horizontalAdvance(tr("Range"))));
  for (const qsizetype idx : fit.columns) {
    sum += kGapColumn + columnWidth(idx, fit);
  }
  return sum;
}

CTrkReadout::fit_t CTrkReadout::fit(qint32 width) const {
  fit_t fit;
  for (qsizetype i = 0; i < columns.size(); i++) {
    fit.columns << i;
  }

  if (tableWidth(fit) > width) {
    fit.percent = false;
  }
  if (tableWidth(fit) > width) {
    fit.rate = false;
  }
  for (qint32 drop = 0; drop < eDropNever; drop++) {
    for (qsizetype i = fit.columns.size() - 1; i >= 0 && tableWidth(fit) > width; i--) {
      if (columns[fit.columns[i]].drop == drop) {
        fit.columns.removeAt(i);
      }
    }
  }
  // no value is shown in part
  while (!fit.columns.isEmpty() && tableWidth(fit) > width) {
    fit.columns.removeLast();
  }
  return fit;
}

QString CTrkReadout::toToolTip() const {
  if (point.title.isEmpty() && range.title.isEmpty()) {
    return "";
  }

  // a row's background also lands under each cell's text, which a translucent colour shows twice
  auto td = [](const QString& html, const QString& attributes = "") {
    return "<td" + attributes + "><span style='background-color:transparent'>" + html + "</span></td>";
  };
  QString rows;
  qint32 count = 0;
  // every other row striped, translucent so it fits a light and a dark tooltip alike
  auto addTr = [&rows, &count, &td](const QString& name, const QString& cells) {
    rows += (count++ % 2 == 0 ? "<tr bgcolor='#26808080'>" : "<tr>") + td(name.toHtmlEscaped() + "&nbsp;&nbsp;") +
            cells + "</tr>";
  };
  auto addRow = [&addTr, &td](const QString& name, const QString& cellPoint, const QString& cellRange) {
    if (!cellPoint.isEmpty() || !cellRange.isEmpty()) {
      addTr(name, td(cellPoint + "&nbsp;&nbsp;") + td(cellRange));
    }
  };
  for (qsizetype i = 0; i < columns.size(); i++) {
    addRow(columns[i].nameLong, toolTipCell(point, i), toolTipCell(range, i));
  }
  // spans the range column, so a long value does not push it as far from the names
  for (const extra_t& extra : point.extras) {
    if (!extra.text.isEmpty()) {
      addTr(extra.name, td(extra.text.toHtmlEscaped(), " colspan='2'"));
    }
  }
  for (const extra_t& extra : range.extras) {
    addRow(extra.name, "", extra.text.toHtmlEscaped());
  }
  return "<table style='white-space:pre' cellspacing='0' cellpadding='1'><tr><td></td><td><b>" +
         point.title.toHtmlEscaped() + "</b></td><td><b>" + range.title.toHtmlEscaped() + "</b></td></tr>" + rows +
         "</table>";
}

QSize CTrkReadout::sizeHint() const { return {400, 3 * fontMetrics().height() + 2 * kPadY}; }

QSize CTrkReadout::minimumSizeHint() const { return {0, sizeHint().height()}; }

void CTrkReadout::paintEvent(QPaintEvent* /*e*/) {
  const QColor colorText = palette().color(QPalette::WindowText);
  QColor colorDim = colorText;
  colorDim.setAlphaF(kAlphaDim);
  const bool isDark = palette().color(QPalette::Window).lightness() < 128;
  const QFontMetrics& fm = fontMetrics();
  const fit_t& shown = fit(width() - 2 * kPadX);

  QPainter p(this);
  const fit_t none{shown.percent, shown.rate, {}};
  qint32 right = kPadX + tableWidth(none);
  p.setPen(colorDim);
  for (const qsizetype idx : shown.columns) {
    right += kGapColumn + columnWidth(idx, shown);
    // above the value, not above percentage and rate
    const qint32 x = right - partsWidth(idx, shown) - fm.horizontalAdvance(columns[idx].name);
    p.drawText(x, kPadY + fm.ascent(), columns[idx].name);
  }

  row_t rowPoint = point;
  row_t rowRange = range;
  if (rowPoint.title.isEmpty()) {
    rowPoint.title = tr("Point");
  }
  if (rowRange.title.isEmpty()) {
    rowRange.title = tr("Range");
  }
  paintRow(p, rowPoint, shown, kPadY + fm.height() + fm.ascent(), colorText);
  paintRow(p, rowRange, shown, kPadY + 2 * fm.height() + fm.ascent(), QColor(isDark ? kRangeDark : kRangeLight));
}

void CTrkReadout::paintRow(QPainter& p, const row_t& row, const fit_t& fit, qint32 y, const QColor& color) const {
  const QFontMetrics& fm = fontMetrics();
  QColor colorDim = palette().color(QPalette::WindowText);
  colorDim.setAlphaF(kAlphaDim);

  auto drawRight = [&](qint32 right, const QString& text, const QColor& pen) {
    p.setPen(pen);
    p.drawText(right - fm.horizontalAdvance(text), y, text);
  };

  p.setPen(color);
  p.drawText(kPadX, y, row.title);

  const fit_t none{fit.percent, fit.rate, {}};
  qint32 right = kPadX + tableWidth(none);
  for (const qsizetype idx : fit.columns) {
    right += kGapColumn + columnWidth(idx, fit);
    if (idx >= row.cells.size()) {
      continue;
    }
    // the parts of both rows stand below each other
    const cell_t& cell = row.cells[idx];
    const width_t& width = widths[idx];
    qint32 x = right;
    if (fit.rate && width.rate > 0) {
      drawRight(x, cell.rate, color);
      x -= width.rate + kGapPart;
    }
    if (fit.percent && width.percent > 0) {
      drawRight(x, cell.percent, colorDim);
      x -= width.percent + kGapPart;
    }
    drawRight(x, cell.text, color);
  }
}

void CTrkReadout::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if (e->type() == QEvent::FontChange) {
    widths = QList<width_t>(columns.size());
    widthTitle = 0;
    reserve(point);
    reserve(range);
    updateGeometry();
  }
}

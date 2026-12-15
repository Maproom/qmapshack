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

#ifndef CTRKREADOUT_H
#define CTRKREADOUT_H

#include <QList>
#include <QString>
#include <QWidget>

/**
   @brief A table with the values of a track point and of a range, one column per value

   Always three text lines high. What does not fit into the width is left out, see fit().
 */
class CTrkReadout : public QWidget {
  Q_OBJECT
 public:
  /** The columns left out if the table is too wide, the first ones first */
  enum drop_e {
    eDropSurface,
    eDropSensor, /**< one by one, the last one first */
    eDropClock,
    eDropDuration,
    eDropSlope,
    eDropSpeed,
    eDropNever
  };

  struct column_t {
    bool operator==(const column_t&) const = default;

    drop_e drop = eDropNever;
    QString name;
    /** for the tooltip */
    QString nameLong;
  };

  struct cell_t {
    QString text;
    QString percent;
    QString rate;
  };

  /** a value only the tooltip has */
  struct extra_t {
    QString name;
    QString text;
  };

  /** the values of a point or a range */
  struct row_t {
    /** empty: there is no point or range */
    QString title;
    /** one per column */
    QList<cell_t> cells;
    QList<extra_t> extras;
  };

  /** what is shown in one width */
  struct fit_t {
    bool percent = true;
    bool rate = true;
    /** indices of the columns */
    QList<qsizetype> columns;
  };

  explicit CTrkReadout(QWidget* parent);
  virtual ~CTrkReadout() = default;

  /** @brief Set the columns; new ones remove the values and the space reserved */
  void setColumns(const QList<column_t>& newColumns);
  /** @brief Make the columns wide enough for @p row; they never get narrower */
  void reserve(const row_t& row);
  void setPoint(const row_t& row);
  void setRange(const row_t& row);

  /** @return what fits into @p width pixels: without percentages first, then without rates, then with fewer columns */
  fit_t fit(qint32 width) const;

  /** @return all values as rich text, empty if there is neither a point nor a range */
  QString toToolTip() const;

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

 protected:
  void paintEvent(QPaintEvent* e) override;
  void changeEvent(QEvent* e) override;

 private:
  struct width_t {
    qint32 text = 0;
    qint32 percent = 0;
    qint32 rate = 0;
  };

  /** @return the width of percentage and rate, right of the value */
  qint32 partsWidth(qsizetype idx, const fit_t& fit) const;
  qint32 columnWidth(qsizetype idx, const fit_t& fit) const;
  qint32 tableWidth(const fit_t& fit) const;
  void paintRow(QPainter& p, const row_t& row, const fit_t& fit, qint32 y, const QColor& color) const;

  QList<column_t> columns;
  /** one per column */
  QList<width_t> widths;
  qint32 widthTitle = 0;
  row_t point;
  row_t range;
};

#endif  // CTRKREADOUT_H

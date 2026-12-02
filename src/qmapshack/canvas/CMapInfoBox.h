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

#ifndef CMAPINFOBOX_H
#define CMAPINFOBOX_H

#include <QTextDocument>
#include <QWidget>

/**
   @brief The box on the canvas that shows what lies under the cursor: map objects and POIs, as rich text.

   It is framed like the canvas' other info boxes and stays inside the canvas.
 */
class CMapInfoBox : public QWidget {
 public:
  explicit CMapInfoBox(QWidget* parent);
  ~CMapInfoBox() override = default;

  /**
     @brief Show @p html next to @p pos, on the side with room for it.
     @param pos The cursor position in parent coordinates.
     @param html The rich text to show.
   */
  void showAt(const QPoint& pos, const QString& html);

 protected:
  void paintEvent(QPaintEvent* e) override;

 private:
  QTextDocument doc;
};

#endif  // CMAPINFOBOX_H

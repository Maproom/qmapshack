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

#ifndef CTRKINFOPANEL_H
#define CTRKINFOPANEL_H

#include <QWidget>
#include <functional>

#include "ui_ITrkInfoPanel.h"

class CGisItemTrk;

/** @brief Summary, activities, comment and surfaces of a track in blocks that fold to their title */
class CTrkInfoPanel : public QWidget, private Ui::ITrkInfoPanel {
  Q_OBJECT
 public:
  /** @param parent  the track details, deleted by the track */
  CTrkInfoPanel(CGisItemTrk& trk, QWidget* parent);
  virtual ~CTrkInfoPanel() = default;

  void updateData();

 private slots:
  void slotLinkActivated(const QUrl& url);
  /** @brief Make the comment as high as its text: the part scrolls as a whole */
  void slotFitComment(const QSizeF& size);

 private:
  /** @brief Let @p title fold and unfold @p content; @p name is the setting, for all tracks */
  void setupBlock(QToolButton* title, QWidget* content, const QString& name);
  /** @brief Let the user edit @p html; @p set gets the new text, unless cancelled */
  void editText(const QString& html, const std::function<void(const QString&)>& set);

  CGisItemTrk& trk;
};

#endif  // CTRKINFOPANEL_H

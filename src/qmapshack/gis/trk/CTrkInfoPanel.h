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

#include <QObject>
#include <functional>

#include "gis/trk/CTrkScenario.h"

class CGisItemTrk;
class CSurfaceWidget;
class QLabel;
class QTextBrowser;
class QUrl;
class QWidget;

/** @brief The parts summary, activities, comment and surface of a track, each scrolling on its own */
class CTrkInfoPanel : public QObject {
  Q_OBJECT
 public:
  /** @param parent  the track details, deleted by the track; the parts are its children */
  CTrkInfoPanel(CGisItemTrk& trk, QWidget* parent);
  virtual ~CTrkInfoPanel() = default;

  /** @return the widget of @p part, nullptr for a part that is no track info */
  QWidget* widget(CTrkScenario::Part part) const;

  void updateData();

 private slots:
  void slotLinkActivated(const QUrl& url);

 private:
  /** @return the edit links unless read-only, then description, comment and links, each only if there is one */
  QString commentText() const;
  /** @brief Let the user edit @p html; @p set gets the new text, unless cancelled */
  void editText(const QString& html, const std::function<void(const QString&)>& set);

  CGisItemTrk& trk;

  QLabel* labelSummary;
  QLabel* labelActivities;
  QTextBrowser* textComment;
  CSurfaceWidget* widgetSurface;

  QWidget* partSummary;
  QWidget* partActivities;
  QWidget* partSurface;
};

#endif  // CTRKINFOPANEL_H

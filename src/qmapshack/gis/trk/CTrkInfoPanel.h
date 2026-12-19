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

/** @brief The parts of a track that show its info, each scrolling on its own */
class CTrkInfoPanel : public QObject {
  Q_OBJECT
 public:
  /** @param parent  the track details, deleted by the track; the parts are its children */
  CTrkInfoPanel(CGisItemTrk& trk, QWidget* parent);
  virtual ~CTrkInfoPanel() = default;

  /** @return the widget of @p part, nullptr for a part that is no track info */
  QWidget* widget(CTrkScenario::Part part) const;

  void updateData();

 private:
  /** @return a browser for rich text with the edit links, a child of @p parent; its links go to openLink() */
  QTextBrowser* makeBrowser(QWidget* parent);
  /** @brief Show @p html in @p browser, keeping the place it is scrolled to */
  static void setBrowserText(QTextBrowser* browser, const QString& html);
  /** @brief Open a link of @p browser, or the editor for the text it names */
  void openLink(QTextBrowser* browser, const QUrl& url);
  /** @return the edit links unless read-only, then description, comment and links, each only if there is one */
  QString commentText() const;
  /** @brief Let the user edit @p html in a dialog over @p browser; @p set gets the new text, unless cancelled */
  void editText(QTextBrowser* browser, const QString& html, const std::function<void(const QString&)>& set);

  CGisItemTrk& trk;

  QLabel* labelSummary;
  QLabel* labelActivities;
  QTextBrowser* textComment;
  QTextBrowser* textSummaryComment;
  CSurfaceWidget* widgetSurface;

  QWidget* partSummary;
  QWidget* partActivities;
  QWidget* partSurface;
};

#endif  // CTRKINFOPANEL_H

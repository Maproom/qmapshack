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

#ifndef CDIARYVIEW_H
#define CDIARYVIEW_H

#include <QTimer>
#include <QWebEngineView>

class QPrinter;
class QWebEngineProfile;

/** @brief Shows diary/diary.html with the data of a project */
class CDiaryView : public QWebEngineView {
  Q_OBJECT
 public:
  // links of this scheme ask to edit the project or, with ?key=..., an item; open?url=... is a local file
  static constexpr const char* kEditScheme = "qms";

  explicit CDiaryView(QWidget* parent);
  ~CDiaryView() override;

  /** @brief Show the data built by CDiaryData in the current colours and font; keeps scroll position and opened items
   */
  void setData(QJsonObject data);

  /** @brief Show only these parts of the page, see CDetailsPrj */
  void setParts(const QStringList& ids);

  /** @brief Ask for the maps behind all pictures again; the old ones stay until then */
  void refreshTiles();

  /** @brief Open or close all items in the lists; sigExpanded() follows */
  void setExpanded(bool on);

  /** @brief Show the page as it gets printed, with complete lists; sigPrintTilesNeeded() follows */
  void startPrinting();
  /** @brief Show the page as before startPrinting() */
  void stopPrinting();
  bool getIsPrinting() const { return isPrinting; }
  /** @brief Print the page, or write it to a PDF file if the printer does so; sigPrinted() follows
      @param isPageless  a PDF file of one page as wide as the printer's and as high as the page */
  void printPage(const QSharedPointer<QPrinter>& printer, bool isPageless);

 public slots:
  /** @param tile  see CDiaryTiles::sigTile() */
  void slotSetTile(const QString& key, const QJsonObject& tile);
  /** @brief Show only items that contain the text */
  void slotSetFilter(const QString& text);

 signals:
  void sigLinkActivated(const QUrl& url);
  /** @param state  partially checked if some of the items in the lists are open */
  void sigExpanded(Qt::CheckState state);
  /** @param keys  the items in view that need a map behind their picture */
  void sigTilesNeeded(const QStringList& keys);
  /** @param keys  all items to print that need a map behind their picture, may be empty */
  void sigPrintTilesNeeded(const QStringList& keys);
  void sigPrinted(bool ok);

 protected:
  void contextMenuEvent(QContextMenuEvent* event) override;
  void showEvent(QShowEvent* event) override;

 private:
  void sendData();
  /** @brief Hand the margins of the settings to the page */
  void sendMargins();
  /** @brief Write the page to the printer's PDF file as one page, see printPage() */
  void printPageless(const QSharedPointer<QPrinter>& printer);
  void finishPrinting(bool ok);
  /** @brief Call a function of diary/diary.js */
  void call(const QString& function, const QJsonArray& args);

  QWebEngineProfile* profile;
  // the JavaScript call with the current data
  QString script;
  QString filter;
  QStringList parts;
  // not null while the page is printed
  QSharedPointer<QPrinter> activePrinter;
  bool isLoaded = false;
  bool isPrinting = false;
  bool isCrashed = false;
  // asks the page for the pictures in view once it is at rest
  QTimer timerTiles;
};

#endif  // CDIARYVIEW_H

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

#include "gis/prj/CDiaryView.h"

#include <QPrinter>
#include <QWebEngineContextMenuRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QtWidgets>

#include "helpers/CSettings.h"
#include "plot/CPlotRenderer.h"
#include "svgticon/CSvgtIconEngine.h"
#include "theme/CUiTheme.h"

namespace {
constexpr qint32 kTilesDelayMs = 100;
constexpr qint32 kImagesDelayMs = 50;
constexpr qreal kCssPixelsPerMm = 96 / 25.4;
// [mm] below the page without page breaks: rounding must not start a second page
constexpr qreal kPagelessSlackMm = 2;

constexpr char kPage[] = "qrc:/diary/diary.html";
// starts the console message with the state of the items, see draw() in diary.js
constexpr char kExpanded[] = "expanded:";
// starts the console message with the margins moved by the user: "<left>,<right>" in CSS pixels
constexpr char kMargins[] = "margins:";
constexpr char kKeyMargins[] = "ProjectDetails/margins";

/** @brief Loads nothing but the diary and hands over every clicked link */
class CDiaryPage : public QWebEnginePage {
 public:
  CDiaryPage(QWebEngineProfile* profile, CDiaryView* view) : QWebEnginePage(profile, view), view(view) {}

  bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override {
    if (url == QUrl(kPage) && type != NavigationTypeLinkClicked) {
      return isMainFrame;
    }
    if (type == NavigationTypeLinkClicked && url.scheme() != QUrl(kPage).scheme()) {
      emit view->sigLinkActivated(url);
    }
    return false;
  }

  void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level, const QString& message, int line,
                                const QString& source) override {
    if (message.startsWith(kExpanded)) {
      emit view->sigExpanded(Qt::CheckState(QStringView(message).mid(qstrlen(kExpanded)).toInt()));
    } else if (message.startsWith(kMargins)) {
      SETTINGS;
      cfg.setValue(kKeyMargins, message.mid(qstrlen(kMargins)));
    } else {
      QWebEnginePage::javaScriptConsoleMessage(level, message, line, source);
    }
  }

 private:
  CDiaryView* view;
};
}  // namespace

CDiaryView::CDiaryView(QWidget* parent) : QWebEngineView(parent), profile(new QWebEngineProfile(this)) {
  profile->settings()->setFontFamily(QWebEngineSettings::StandardFont, font().family());
  setPage(new CDiaryPage(profile, this));
  page()->setBackgroundColor(palette().color(QPalette::Base));
  // files dropped here are for the main window
  setAcceptDrops(false);

  connect(this, &QWebEngineView::loadFinished, this, [this](bool ok) {
    // false after each clicked link, as the page does not follow it
    if (ok) {
      isLoaded = true;
      sendMargins();
      setParts(parts);
      sendData();
      slotSetFilter(filter);
    }
  });
  connect(page(), &QWebEnginePage::renderProcessTerminated, this, [this]() {
    // loaded again with the next data, not here: the data may be the reason
    isLoaded = false;
    isCrashed = true;
    // with a printer printFinished() follows
    if (isPrinting && activePrinter.isNull()) {
      emit sigPrinted(false);
    }
  });
  connect(page(), &QWebEnginePage::pdfPrintingFinished, this, [this](const QString&, bool ok) { finishPrinting(ok); });
  connect(this, &QWebEngineView::printFinished, this, &CDiaryView::finishPrinting);
  load(QUrl(kPage));

  timerTiles.setInterval(kTilesDelayMs);
  timerTiles.setSingleShot(true);
  connect(&timerTiles, &QTimer::timeout, this, [this]() {
    // visibleTiles() is defined by the deferred diary.js; sendData() starts the timer after loadFinished
    if (!isLoaded) {
      return;
    }
    page()->runJavaScript("visibleTiles();", [this](const QVariant& keys) {
      // also called when the page is deleted
      if (!keys.toStringList().isEmpty() && isVisible() && !isPrinting) {
        emit sigTilesNeeded(keys.toStringList());
      }
    });
  });
  connect(page(), &QWebEnginePage::scrollPositionChanged, &timerTiles, qOverload<>(&QTimer::start));
  connect(page(), &QWebEnginePage::contentsSizeChanged, &timerTiles, qOverload<>(&QTimer::start));
  // sent each time the page is drawn: its size stays the same while it fits into the view
  connect(this, &CDiaryView::sigExpanded, &timerTiles, qOverload<>(&QTimer::start));
}

CDiaryView::~CDiaryView() {
  // The profile must outlive its page, but as a child of this it would be deleted first.
  isPrinting = false;
  delete page();
  if (!activePrinter.isNull()) {
    // the thread of QWebEngineView::print() still paints on it and tells nobody when it is done
    new QSharedPointer<QPrinter>(activePrinter);
  }
}

void CDiaryView::setData(QJsonObject data) {
  const QPalette& pal = palette();
  const QColor& text = pal.color(QPalette::Text);
  const QColor& base = pal.color(QPalette::Base);
  // the profile of a track as the first series of its graphs, on paper as in the light theme
  QPalette paper;
  paper.setColor(QPalette::Base, Qt::white);
  const QColor& graph = CPlotRenderer::seriesColor(0, pal);
  const QColor& paperGraph = CPlotRenderer::seriesColor(0, paper);

  data["dark"] = CUiTheme::isDark();
  data["fontSize"] = QFontInfo(font()).pixelSize();
  data["colors"] = QJsonObject{{"window", pal.color(QPalette::Window).name()},
                               {"base", base.name()},
                               {"text", text.name()},
                               {"dim", mixed(base, text, 0.65).name()},
                               {"line", mixed(base, text, 0.2).name()},
                               {"link", pal.color(QPalette::Link).name()},
                               {"highlight", pal.color(QPalette::Highlight).name()},
                               {"ink", CSvgtIconEngine::roleColor(CSvgtIconEngine::Role::Ink).name()},
                               {"error", CUiTheme::foreground(CUiTheme::Role::eError).name()},
                               {"errorBack", CUiTheme::background(CUiTheme::Role::eError).name()},
                               {"graph", graph.name()},
                               {"graphFill", CPlotRenderer::fillColor(graph, pal).name()},
                               {"paperGraph", paperGraph.name()},
                               {"paperGraphFill", CPlotRenderer::fillColor(paperGraph, paper).name()}};
  page()->setBackgroundColor(base);

  script = "setData(" + QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)) + ");";
  sendData();
}

void CDiaryView::sendData() {
  if (isCrashed) {
    isCrashed = false;
    load(QUrl(kPage));
  } else if (isLoaded && !script.isEmpty()) {
    page()->runJavaScript(script);
    timerTiles.start();
  }
}

void CDiaryView::sendMargins() {
  SETTINGS;
  const QStringList& values = cfg.value(kKeyMargins).toString().split(',');
  bool okLeft = false;
  bool okRight = false;
  const qint32 left = values.value(0).toInt(&okLeft);
  const qint32 right = values.value(1).toInt(&okRight);
  // else the page keeps its default
  if (okLeft && okRight) {
    call("setMargins", {left, right});
  }
}

void CDiaryView::call(const QString& function, const QJsonArray& args) {
  if (isLoaded) {
    page()->runJavaScript(function + "(..." + QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact)) +
                          ");");
  }
}

void CDiaryView::refreshTiles() {
  call("refreshTiles", {});
  timerTiles.start();
}

void CDiaryView::setParts(const QStringList& ids) {
  parts = ids;
  call("setParts", QJsonArray::fromStringList(ids));
}

void CDiaryView::setExpanded(bool on) { call("setExpanded", {on}); }

void CDiaryView::startPrinting() {
  isPrinting = true;
  if (!isLoaded) {
    // a crashed page does not answer
    emit sigPrinted(false);
    return;
  }
  // fills the margins of the paper
  page()->setBackgroundColor(Qt::white);
  call("setPrinting", {true});
  page()->runJavaScript("visibleTiles();", [this](const QVariant& keys) {
    // also called when the page is deleted
    if (isPrinting) {
      emit sigPrintTilesNeeded(keys.toStringList());
    }
  });
}

void CDiaryView::stopPrinting() {
  isPrinting = false;
  page()->setBackgroundColor(palette().color(QPalette::Base));
  call("setPrinting", {false});
  timerTiles.start();
}

void CDiaryView::printPage(const QSharedPointer<QPrinter>& printer, bool isPageless) {
  auto onImages = [this, printer, isPageless](const QVariant& ready) {
    if (!isPrinting) {
      return;
    }
    if (!ready.isValid()) {
      finishPrinting(false);
    } else if (!ready.toBool()) {
      QTimer::singleShot(kImagesDelayMs, this, [this, printer, isPageless]() { printPage(printer, isPageless); });
    } else if (isPageless) {
      printPageless(printer);
    } else if (printer->outputFormat() == QPrinter::PdfFormat) {
      page()->printToPdf(printer->outputFileName(), printer->pageLayout(), printer->pageRanges());
    } else {
      activePrinter = printer;
      print(printer.get());
    }
  };
  page()->runJavaScript("[...document.images].every((image) => image.complete);", onImages);
}

void CDiaryView::printPageless(const QSharedPointer<QPrinter>& printer) {
  const QPageLayout& printerLayout = printer->pageLayout();
  const QMarginsF& margins = printerLayout.margins(QPageLayout::Millimeter);
  const qreal widthMm = printerLayout.paintRect(QPageLayout::Millimeter).width();
  const QString& script = QString("layoutPageless(%1);").arg(widthMm * kCssPixelsPerMm, 0, 'f', 3);
  page()->runJavaScript(script, [this, printer, margins, widthMm](const QVariant& height) {
    if (!isPrinting) {
      return;
    }
    if (!height.isValid()) {
      finishPrinting(false);
      return;
    }
    const QSizeF size(widthMm + margins.left() + margins.right(),
                      height.toDouble() / kCssPixelsPerMm + margins.top() + margins.bottom() + kPagelessSlackMm);
    const QPageLayout layout(QPageSize(size, QPageSize::Millimeter, QString(), QPageSize::ExactMatch),
                             QPageLayout::Portrait, margins, QPageLayout::Millimeter);
    page()->printToPdf(printer->outputFileName(), layout);
  });
}

void CDiaryView::finishPrinting(bool ok) {
  activePrinter.reset();
  emit sigPrinted(ok);
}

void CDiaryView::slotSetTile(const QString& key, const QJsonObject& tile) { call("setTile", {key, tile}); }

void CDiaryView::showEvent(QShowEvent* event) {
  QWebEngineView::showEvent(event);
  // the maps and the margins may have changed meanwhile
  sendMargins();
  refreshTiles();
}

void CDiaryView::slotSetFilter(const QString& text) {
  filter = text;
  call("setFilter", {text});
}

void CDiaryView::contextMenuEvent(QContextMenuEvent* event) {
  QMenu menu(this);
  const QWebEngineContextMenuRequest* request = lastContextMenuRequest();
  if (request != nullptr && !request->selectedText().isEmpty()) {
    menu.addAction(pageAction(QWebEnginePage::Copy));
  }
  if (request != nullptr && request->linkUrl().isValid()) {
    menu.addAction(pageAction(QWebEnginePage::CopyLinkToClipboard));
  }
  menu.addAction(pageAction(QWebEnginePage::SelectAll));
  menu.exec(event->globalPos());
}

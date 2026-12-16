/**********************************************************************************************
    Copyright (C) 2014 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "gis/trk/CTrkInfoPanel.h"

#include <QtWidgets>

#include "CMainWindow.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CLinksDialog.h"
#include "helpers/CSettings.h"
#include "widgets/CTextEditWidget.h"

CTrkInfoPanel::CTrkInfoPanel(CGisItemTrk& trk, QWidget* parent) : QWidget(parent), trk(trk) {
  setupUi(this);

  setupBlock(toolSummary, labelInfo, "summaryOpen");
  setupBlock(toolActivities, labelActivityInfo, "activitiesOpen");
  setupBlock(toolComment, textCmtDesc, "commentOpen");
  setupBlock(toolSurfaces, widgetSurface, "surfacesOpen");

  textCmtDesc->viewport()->setAutoFillBackground(false);
  connect(textCmtDesc->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this,
          &CTrkInfoPanel::slotFitComment);
  // queued: a dialog of the slot can outlive the browser, which still works on its click
  connect(textCmtDesc, &QTextBrowser::anchorClicked, this, &CTrkInfoPanel::slotLinkActivated, Qt::QueuedConnection);
  connect(widgetSurface, &CSurfaceWidget::sigSetup, &CMainWindow::self(), &CMainWindow::slotCreateSurfaceDatabase);
}

void CTrkInfoPanel::setupBlock(QToolButton* title, QWidget* content, const QString& name) {
  QFont font = title->font();
  font.setBold(true);
  title->setFont(font);

  const QString key = "TrackDetails/Info/" + name;
  const auto fold = [title, content](bool open) {
    title->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    content->setVisible(open);
  };
  SETTINGS;
  fold(cfg.value(key, true).toBool());
  // not a checkable button: the style frames those while they are on
  connect(title, &QToolButton::clicked, this, [content, fold, key]() {
    const bool open = content->isHidden();
    fold(open);
    SETTINGS;
    cfg.setValue(key, open);
  });
}

void CTrkInfoPanel::updateData() {
  labelInfo->setText(trk.getInfo(IGisItem::eFeatureNone));

  QString str;
  trk.getActivities().printSummary(str);
  labelActivityInfo->setText(str);
  // a single one has the values of the summary
  blockActivities->setVisible(trk.getActivities().getActivityCount() > 1);

  textCmtDesc->setHtml(IGisItem::createText(trk.isReadOnly(), trk.getComment(), trk.getDescription(), trk.getLinks()));
  widgetSurface->setData(trk.getSurface());
}

void CTrkInfoPanel::slotFitComment(const QSizeF& size) {
  // content wider than the part, e.g. a picture, scrolls by itself
  const bool isWide = textCmtDesc->viewport()->width() < size.width();
  const qint32 bar = isWide ? textCmtDesc->horizontalScrollBar()->sizeHint().height() : 0;
  textCmtDesc->setFixedHeight(qCeil(size.height()) + bar);
}

void CTrkInfoPanel::editText(const QString& html, const std::function<void(const QString&)>& set) {
  const QPointer<CTextEditWidget> dlg = new CTextEditWidget(html, this);
  const bool isAccepted = dlg->exec() == QDialog::Accepted;
  if (dlg.isNull()) {
    // the track went away meanwhile, and this with it
    return;
  }
  const QString after = dlg->getHtml();
  delete dlg;
  if (isAccepted) {
    set(after);
  }
}

void CTrkInfoPanel::slotLinkActivated(const QUrl& url) {
  if (url.toString() == "comment") {
    editText(trk.getComment(), [this](const QString& html) { trk.setComment(html); });
  } else if (url.toString() == "description") {
    editText(trk.getDescription(), [this](const QString& html) { trk.setDescription(html); });
  } else if (url.toString() == "links") {
    QList<IGisItem::link_t> links = trk.getLinks();
    const QPointer<CLinksDialog> dlg = new CLinksDialog(links, this);
    const bool isAccepted = dlg->exec() == QDialog::Accepted;
    if (dlg.isNull()) {
      // the track went away meanwhile, and this with it
      return;
    }
    delete dlg;
    if (isAccepted) {
      trk.setLinks(links);
    }
  } else {
    QDesktopServices::openUrl(url);
  }
}

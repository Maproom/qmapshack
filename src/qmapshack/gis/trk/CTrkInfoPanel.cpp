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
#include "gis/trk/surface/CSurfaceWidget.h"
#include "helpers/CLinksDialog.h"
#include "widgets/CTextEditWidget.h"

using Part = CTrkScenario::Part;

namespace {
/** @return a scroll area around @p content, a child of @p parent */
QWidget* makeScrolled(QWidget* content, QWidget* parent) {
  QScrollArea* scroll = new QScrollArea(parent);
  scroll->setWidgetResizable(true);
  scroll->setWidget(content);
  return scroll;
}

/** @return a label for rich text at the top left, wrapped if @p isWrapped */
QLabel* makeLabel(bool isWrapped) {
  QLabel* label = new QLabel();
  label->setAlignment(Qt::AlignLeading | Qt::AlignLeft | Qt::AlignTop);
  label->setWordWrap(isWrapped);
  label->setMargin(3);
  label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::TextSelectableByMouse);
  return label;
}
}  // namespace

CTrkInfoPanel::CTrkInfoPanel(CGisItemTrk& trk, QWidget* parent) : QObject(parent), trk(trk), parentWidget(parent) {
  labelSummary = makeLabel(true);
  partSummary = makeScrolled(labelSummary, parent);

  // a table does not wrap: the part scrolls horizontally too
  labelActivities = makeLabel(false);
  partActivities = makeScrolled(labelActivities, parent);

  textComment = new QTextBrowser(parent);
  textComment->setOpenLinks(false);
  textComment->viewport()->setAutoFillBackground(false);
  // queued: a dialog of the slot can outlive the browser, which still works on its click
  connect(textComment, &QTextBrowser::anchorClicked, this, &CTrkInfoPanel::slotLinkActivated, Qt::QueuedConnection);

  widgetSurface = new CSurfaceWidget();
  partSurface = makeScrolled(widgetSurface, parent);
  connect(widgetSurface, &CSurfaceWidget::sigSetup, &CMainWindow::self(), &CMainWindow::slotCreateSurfaceDatabase);

  partSummary->setObjectName("partSummary");
  partActivities->setObjectName("partActivities");
  textComment->setObjectName("partComment");
  partSurface->setObjectName("partSurface");
}

QWidget* CTrkInfoPanel::widget(Part part) const {
  switch (part) {
    case Part::eSummary:
      return partSummary;
    case Part::eActivities:
      return partActivities;
    case Part::eComment:
      return textComment;
    case Part::eSurface:
      return partSurface;
    case Part::eGraph:
    case Part::eMap:
    case Part::ePointInfo:
    case Part::ePoints:
      break;
  }
  return nullptr;
}

void CTrkInfoPanel::updateData() {
  labelSummary->setText(trk.getInfo(IGisItem::eFeatureNone));

  QString str;
  trk.getActivities().printSummary(str);
  labelActivities->setText(str);

  // setHtml() scrolls to the top: an update keeps the place
  const qint32 position = textComment->verticalScrollBar()->value();
  textComment->setHtml(IGisItem::createText(trk.isReadOnly(), trk.getComment(), trk.getDescription(), trk.getLinks()));
  textComment->verticalScrollBar()->setValue(position);
  widgetSurface->setData(trk.getSurface());
}

void CTrkInfoPanel::editText(const QString& html, const std::function<void(const QString&)>& set) {
  const QPointer<CTextEditWidget> dlg = new CTextEditWidget(html, parentWidget);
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
    const QPointer<CLinksDialog> dlg = new CLinksDialog(links, parentWidget);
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

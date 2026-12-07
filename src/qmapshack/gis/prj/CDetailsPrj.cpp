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

#include "gis/prj/CDetailsPrj.h"

#include <QPrintDialog>
#include <QPrinter>
#include <QtWidgets>

#include "CMainWindow.h"
#include "canvas/CCanvas.h"
#include "gis/IGisItem.h"
#include "gis/prj/CDiaryData.h"
#include "gis/prj/CDiaryTiles.h"
#include "gis/prj/IGisProject.h"
#include "gis/trk/CGisItemTrk.h"
#include "helpers/CLinksDialog.h"
#include "theme/CUiTheme.h"
#include "widgets/CTextEditWidget.h"

namespace {
// larger projects start as a list
constexpr qint32 kMaxItemsOpened = 12;
constexpr qint32 kPrintResolution = 300;
constexpr qreal kPrintMarginMm = 15;
}  // namespace

CDetailsPrj::CDetailsPrj(IGisProject& prj, QWidget* parent)
    : QWidget(parent), INotifyTrk(CGisItemTrk::eVisualProject), prj(prj) {
  setupUi(this);

  const int N = prj.childCount();
  for (int i = 0; i < N; i++) {
    CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(prj.child(i));
    if (nullptr != trk) {
      trk->registerVisual(this);
    }
  }

  tiles = new CDiaryTiles(prj, this);
  connect(diary, &CDiaryView::sigTilesNeeded, tiles, &CDiaryTiles::slotDraw);
  connect(tiles, &CDiaryTiles::sigTile, diary, &CDiaryView::slotSetTile);

  // queued, as the dialogs must not run inside the page's request
  connect(diary, &CDiaryView::sigLinkActivated, this, &CDetailsPrj::slotLinkActivated, Qt::QueuedConnection);
  connect(toolReload, &QToolButton::clicked, this, [this]() {
    tiles->stop();
    diary->refreshTiles();
    slotSetupGui();
  });
  connect(toolPrint, &QToolButton::clicked, this, &CDetailsPrj::slotPrint);
  connect(toolReadOnly, &QToolButton::clicked, this, &CDetailsPrj::slotReadOnly);

  connect(lineFilter, &QLineEdit::textChanged, diary, &CDiaryView::slotSetFilter);

  const qint32 count = prj.getItemCountByType(IGisItem::eTypeTrk) + prj.getItemCountByType(IGisItem::eTypeRte) +
                       prj.getItemCountByType(IGisItem::eTypeOvl);
  checkDetails->setChecked(count <= kMaxItemsOpened);
  connect(checkDetails, &QCheckBox::toggled, this, &CDetailsPrj::slotSetupGui);

  connect(comboSort, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
          &CDetailsPrj::slotSortMode);

  timerUpdateTime = new QTimer(this);
  timerUpdateTime->setSingleShot(true);
  timerUpdateTime->setInterval(500);
  connect(timerUpdateTime, &QTimer::timeout, this, &CDetailsPrj::slotSetupGui);

  comboSort->setEnabled(!prj.isOnDevice());

  timerUpdateTime->start();
}

CDetailsPrj::~CDetailsPrj() {
  const int N = prj.childCount();
  for (int i = 0; i < N; i++) {
    CGisItemTrk* trk = dynamic_cast<CGisItemTrk*>(prj.child(i));
    if (nullptr != trk) {
      trk->unregisterVisual(this);
    }
  }
}

void CDetailsPrj::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);

  // the page holds the palette colours and themed icons
  if (CUiTheme::isPaletteChange(e)) {
    timerUpdateTime->start();
  }
}

void CDetailsPrj::hideEvent(QHideEvent* e) {
  QWidget::hideEvent(e);
  // not when the window is minimized
  if (!e->spontaneous()) {
    tiles->stop();
  }
}

void CDetailsPrj::slotSetupGui() {
  if (diary->getIsPrinting()) {
    timerUpdateTime->start();
    return;
  }
  if (!mutex.tryLock()) {
    // the question about the correlation runs the event loop
    timerUpdateTime->start();
    return;
  }

  QSignalBlocker blocker(comboSort);
  comboSort->setCurrentIndex(prj.getSortingRoadbook());
  if ((prj.getSortingRoadbook() > IGisProject::eSortRoadbookNone) && !prj.doCorrelation()) {
    blocker.unblock();

    QString msg =
        tr("You want to sort waypoints along a track, but you switched off track and waypoint correlation. Do you want "
           "to switch it on again?");
    int res =
        QMessageBox::question(this, tr("Correlation..."), msg, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (res == QMessageBox::Yes) {
      prj.switchOnCorrelation();
    } else {
      comboSort->setCurrentIndex(IGisProject::eSortRoadbookNone);
    }
    timerUpdateTime->start();

    mutex.unlock();
    return;
  }

  const int N = prj.childCount();
  if (N == 0) {
    toolReadOnly->setChecked(false);
    toolReadOnly->setEnabled(false);
  } else {
    toolReadOnly->setChecked(true);
    toolReadOnly->setEnabled(!prj.isOnDevice());
    for (int n = 0; n < N; n++) {
      IGisItem* item = dynamic_cast<IGisItem*>(prj.child(n));
      if (item && !item->isReadOnly()) {
        toolReadOnly->setChecked(false);
        break;
      }
    }
  }
  blocker.unblock();

  {
    CCanvasCursorLock cursorLock(Qt::WaitCursor, __func__);
    setWindowTitle(prj.getName());
    const bool isReadOnly = prj.isOnDevice() || toolReadOnly->isChecked();
    tiles->discard();
    diary->setData(CDiaryData::build(prj, checkDetails->isChecked(), isReadOnly));

    QTabWidget* tabWidget = dynamic_cast<QTabWidget*>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
    if (tabWidget) {
      int idx = tabWidget->indexOf(this);
      if (idx != NOIDX) {
        setObjectName(prj.getName());
        QString tempName = prj.getName();
        tabWidget->setTabText(idx, tempName.replace("&", "&&"));
      }
    }
  }
  comboSort->setEnabled(!prj.isOnDevice());
  mutex.unlock();
}

void CDetailsPrj::slotLinkActivated(const QUrl& url) {
  if (url.scheme() != CDiaryView::kEditScheme) {
    QDesktopServices::openUrl(url);
    return;
  }

  const QString& what = url.path();
  if (what == "open") {
    QDesktopServices::openUrl(QUrl(QUrlQuery(url).queryItemValue("url", QUrl::FullyDecoded)));
    return;
  }

  IGisItem::key_t key;
  key.project = prj.getKey();
  key.device = prj.getDeviceKey();
  key.item = QUrlQuery(url).queryItemValue("key", QUrl::FullyDecoded);
  if (key.item.isEmpty()) {
    editProject(what);
  } else if (IGisItem* item = prj.getItemByKey(key)) {
    editItem(*item, what);
  }
  slotSetupGui();
}

void CDetailsPrj::editProject(const QString& what) {
  if (what == "name") {
    const QString& name = QInputDialog::getText(this, tr("Edit name..."), tr("Enter new project name."),
                                                QLineEdit::Normal, prj.getName());
    if (!name.trimmed().isEmpty()) {
      prj.setName(name);
    }
  } else if (what == "keywords") {
    bool ok = false;
    const QString& keywords = QInputDialog::getText(this, tr("Edit keywords..."), tr("Enter keywords."),
                                                    QLineEdit::Normal, prj.getKeywords(), &ok);
    if (ok) {
      prj.setKeywords(keywords);
    }
  } else if (what == "description") {
    CTextEditWidget dlg(prj.getDescription(), this);
    if (dlg.exec() == QDialog::Accepted) {
      prj.setDescription(dlg.getHtml());
    }
  } else if (what == "links") {
    QList<IGisItem::link_t> links = prj.getLinks();
    CLinksDialog dlg(links, this);
    if (dlg.exec() == QDialog::Accepted) {
      prj.setLinks(links);
    }
  }
}

void CDetailsPrj::editItem(IGisItem& item, const QString& what) {
  if (what == "description") {
    CTextEditWidget dlg(item.getDescription(), this);
    if (dlg.exec() == QDialog::Accepted) {
      item.setDescription(dlg.getHtml());
    }
  } else if (what == "comment") {
    CTextEditWidget dlg(item.getComment(), this);
    if (dlg.exec() == QDialog::Accepted) {
      item.setComment(dlg.getHtml());
    }
  } else if (what == "links") {
    QList<IGisItem::link_t> links = item.getLinks();
    CLinksDialog dlg(links, this);
    if (dlg.exec() == QDialog::Accepted) {
      item.setLinks(links);
    }
  } else if (what == "edit") {
    item.edit();
  }
}

void CDetailsPrj::slotPrint() {
  auto printer = QSharedPointer<QPrinter>::create();
  printer->setResolution(kPrintResolution);
  printer->setPageSize(QPageSize(QPageSize::A4));
  printer->setPageMargins(QMarginsF(kPrintMarginMm, kPrintMarginMm, kPrintMarginMm, kPrintMarginMm),
                          QPageLayout::Millimeter);
  printer->setDocName(prj.getName());
  QPrintDialog dialog(printer.get(), this);
  dialog.setWindowTitle(tr("Print Diary"));
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  toolPrint->setEnabled(false);

  // modal, the page must not change until it is printed
  QProgressDialog* progress = new QProgressDialog(tr("Drawing maps..."), tr("Cancel"), 0, 0, this);
  progress->setWindowTitle(tr("Print Diary"));
  progress->setWindowModality(Qt::ApplicationModal);
  progress->setAutoReset(false);
  progress->setAutoClose(false);
  connect(progress, &QProgressDialog::canceled, tiles, &CDiaryTiles::stop);
  connect(progress, &QProgressDialog::canceled, progress, &QObject::deleteLater);
  connect(progress, &QObject::destroyed, diary, [this]() {
    diary->stopPrinting();
    toolPrint->setEnabled(true);
  });
  connect(
      tiles, &CDiaryTiles::sigTile, progress, [progress]() { progress->setValue(progress->value() + 1); },
      Qt::QueuedConnection);

  connect(diary, &CDiaryView::sigPrintTilesNeeded, progress, [this, progress, printer](const QStringList& keys) {
    progress->setMaximum(keys.size());
    progress->setValue(0);
    connect(
        tiles, &CDiaryTiles::sigFinished, progress,
        [this, progress, printer]() {
          progress->setLabelText(tr("Printing..."));
          // closing the dialog only hides it from here on
          disconnect(progress, &QProgressDialog::canceled, nullptr, nullptr);
          progress->setCancelButton(nullptr);
          progress->setRange(0, 0);
          diary->printPage(printer);
        },
        Qt::SingleShotConnection);
    tiles->slotDraw(keys);
  });
  // queued, as the message must not run inside a call of the page
  connect(
      diary, &CDiaryView::sigPrinted, progress,
      [this, progress](bool ok) {
        progress->deleteLater();
        if (!ok) {
          QMessageBox::warning(this, tr("Print Diary"), tr("Failed to print the diary."));
        }
      },
      Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
  progress->show();
  diary->startPrinting();
}

void CDetailsPrj::slotReadOnly(bool on) {
  prj.blockUpdateItems(true);
  const int N = prj.childCount();
  for (int n = 0; n < N; n++) {
    IGisItem* item = dynamic_cast<IGisItem*>(prj.child(n));
    if (item && (item->isReadOnly() != on)) {
      item->setReadOnlyMode(on);
    }
  }
  prj.blockUpdateItems(false);
  slotSetupGui();
}

void CDetailsPrj::slotSortMode(int idx) {
  comboSort->setEnabled(false);
  prj.setSortingRoadbook(IGisProject::sorting_roadbook_e(idx));
  slotSetupGui();
}

void CDetailsPrj::updateData() {
  if (!prj.isNoUpdate()) {
    // once for a change of many tracks
    timerUpdateTime->start();
  }
}

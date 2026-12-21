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
#include "helpers/CSettings.h"
#include "theme/CUiTheme.h"
#include "widgets/CTextEditWidget.h"

namespace {
constexpr qint32 kPrintResolution = 300;
constexpr qreal kPrintMarginMm = 15;

constexpr char kKeySetups[] = "ProjectDetails/setups";
// changed parts of the built-in setups by id
constexpr char kKeyFixedSetup[] = "ProjectDetails/fixedSetups/%1";

// The ids are stored in the projects. QMapShack up to V1.22 reads them as mode of the roadbook: 1 to 3 are on, 0 and
// below are off. New ids have to be negative.
constexpr qint32 kDiary = 0;
constexpr qint32 kRoadbook = 1;
constexpr qint32 kTrackSummary = -1;
constexpr qint32 kGeocaches = -2;
// all ids of user setups are below
constexpr qint32 kMaxUserSetup = -0x40000000;

// how the profile of a track shows the activities, see diary.js; none of them is Fill, as in setups saved by V1.23
constexpr char kProfileNone[] = "tracks.profile.none";
constexpr char kProfileLine[] = "tracks.profile.line";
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
  connect(toolPdf, &QToolButton::clicked, this, &CDetailsPrj::slotSavePdf);
  connect(toolReadOnly, &QToolButton::clicked, this, &CDetailsPrj::slotReadOnly);

  lineFilter->addAction(actionClearFilter, QLineEdit::TrailingPosition);
  connect(actionClearFilter, &QAction::triggered, lineFilter, &QLineEdit::clear);
  connect(lineFilter, &QLineEdit::textChanged, diary, &CDiaryView::slotSetFilter);
  connect(lineFilter, &QLineEdit::textChanged, this, [this](const QString& str) {
    actionClearFilter->setIcon(str.isEmpty() ? QIcon("://icons/Filter.svgt") : QIcon("://icons/Cancel.svgt"));
  });

  connect(checkDetails, &QCheckBox::clicked, this, [this]() {
    // the box follows the page, not the click
    checkDetails->setCheckState(expanded);
    diary->setExpanded(expanded == Qt::Unchecked);
  });
  connect(diary, &CDiaryView::sigExpanded, this, [this](Qt::CheckState state) {
    expanded = state;
    checkDetails->setCheckState(state);
  });

  // the ids are also in fixedSetups(), in diary.js and in the saved setups
  parts = {{"totals", checkTotals},
           {"activities", checkActivities},
           {"tracks", groupTrk},
           {"tracks.activities", checkTrkActivities},
           {"tracks.facts", checkTrkFacts},
           {"tracks.texts", checkTrkTexts},
           {"tracks.waypoints", checkTrkWaypoints},
           {"tracks.roadbook", checkTrkRoadbook},
           {"waypoints", groupWpt},
           {"waypoints.facts", checkWptFacts},
           {"waypoints.texts", checkWptTexts},
           {"waypoints.geocache", checkWptGeocache},
           {"routes", groupRte},
           {"routes.facts", checkRteFacts},
           {"routes.texts", checkRteTexts},
           {"areas", groupArea},
           {"areas.facts", checkAreaFacts},
           {"areas.texts", checkAreaTexts}};

  // in the order of CPlotSetup::Activities
  comboTrkProfile->addItems({tr("None"), tr("Line on the x axis"), tr("Fill")});
  connect(comboTrkProfile, &QComboBox::activated, this, &CDetailsPrj::slotPartsChanged);

  fillSetupCombo(setupIdOf(prj));
  selectParts(currentSetup().parts);
  markSetup();
  for (const part_t& part : std::as_const(parts)) {
    if (QGroupBox* group = qobject_cast<QGroupBox*>(part.widget)) {
      connect(group, &QGroupBox::clicked, this, &CDetailsPrj::slotPartsChanged);
    } else if (QCheckBox* check = qobject_cast<QCheckBox*>(part.widget)) {
      connect(check, &QCheckBox::clicked, this, &CDetailsPrj::slotPartsChanged);
    }
  }
  connect(comboSetup, &QComboBox::activated, this, &CDetailsPrj::slotSelectSetup);
  connect(pushSaveSetup, &QPushButton::clicked, this, &CDetailsPrj::slotSaveSetup);
  connect(pushSaveSetupAs, &QPushButton::clicked, this, &CDetailsPrj::slotSaveSetupAs);
  connect(pushRenameSetup, &QPushButton::clicked, this, &CDetailsPrj::slotRenameSetup);
  connect(pushDeleteSetup, &QPushButton::clicked, this, &CDetailsPrj::slotDeleteSetup);
  connect(pushResetSetup, &QPushButton::clicked, this, &CDetailsPrj::slotResetSetup);
  connect(checkTrkRoadbook, &QCheckBox::clicked, this, [this](bool on) {
    if (on) {
      askForCorrelation();
    }
  });

  widgetContents->hide();
  connect(toolContents, &QToolButton::toggled, widgetContents, &QWidget::setVisible);

  timerUpdateTime = new QTimer(this);
  timerUpdateTime->setSingleShot(true);
  timerUpdateTime->setInterval(500);
  connect(timerUpdateTime, &QTimer::timeout, this, &CDetailsPrj::slotSetupGui);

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

void CDetailsPrj::showEvent(QShowEvent* e) {
  QWidget::showEvent(e);
  // another page may have changed the setups
  const bool wasChanged = isSetupChanged();
  fillSetupCombo(currentSetup().id);
  if (!wasChanged && isSetupChanged()) {
    selectParts(currentSetup().parts);
    markSetup();
  }
  arrangeContents();
}

void CDetailsPrj::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  arrangeContents();
}

void CDetailsPrj::arrangeContents() {
  const QList<QWidget*> groups = {groupSummary, groupTrk, groupWpt, groupRte, groupArea, groupSetup};
  const qsizetype N = groups.size();
  int widthRow = 0;
  for (const QWidget* group : groups) {
    widthRow += group->minimumSizeHint().width() + layoutContents->horizontalSpacing();
  }
  const qsizetype columns = widthRow <= contentsRect().width() ? N : (N + 1) / 2;
  for (qsizetype n = 0; n < N; n++) {
    layoutContents->addWidget(groups[n], n / columns, n % columns);
    layoutContents->setColumnStretch(n, n < columns ? 1 : 0);
  }
}

void CDetailsPrj::slotSetupGui() {
  if (diary->getIsPrinting()) {
    timerUpdateTime->start();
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

  {
    CCanvasCursorLock cursorLock(Qt::WaitCursor, __func__);
    setWindowTitle(prj.getName());
    const bool isReadOnly = prj.isOnDevice() || toolReadOnly->isChecked();
    tiles->discard();
    diary->setData(CDiaryData::build(prj, isReadOnly, palette()));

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
  print(printer, false);
}

void CDetailsPrj::slotSavePdf() {
  SETTINGS;
  const QString& path = cfg.value("Paths/lastPdfPath", QDir::homePath()).toString();
  // the dialog adds the suffix before it asks to overwrite
  QFileDialog dialog(this, tr("Save as PDF..."), QDir(path).filePath(prj.getName() + ".pdf"), tr("PDF file (*.pdf)"));
  dialog.setAcceptMode(QFileDialog::AcceptSave);
  dialog.setDefaultSuffix("pdf");
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  const QString& filename = dialog.selectedFiles().value(0);
  cfg.setValue("Paths/lastPdfPath", QFileInfo(filename).absolutePath());

  // the width of the page and the margins; the height follows the page
  auto printer = QSharedPointer<QPrinter>::create();
  printer->setPageSize(QPageSize(QPageSize::A4));
  printer->setPageMargins(QMarginsF(kPrintMarginMm, kPrintMarginMm, kPrintMarginMm, kPrintMarginMm),
                          QPageLayout::Millimeter);
  printer->setOutputFormat(QPrinter::PdfFormat);
  printer->setOutputFileName(filename);
  print(printer, true);
}

void CDetailsPrj::print(const QSharedPointer<QPrinter>& printer, bool isPageless) {
  toolPrint->setEnabled(false);
  toolPdf->setEnabled(false);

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
    toolPdf->setEnabled(true);
  });
  connect(
      tiles, &CDiaryTiles::sigTile, progress, [progress]() { progress->setValue(progress->value() + 1); },
      Qt::QueuedConnection);

  connect(diary, &CDiaryView::sigPrintTilesNeeded, progress,
          [this, progress, printer, isPageless](const QStringList& keys) {
            progress->setMaximum(keys.size());
            progress->setValue(0);
            connect(
                tiles, &CDiaryTiles::sigFinished, progress,
                [this, progress, printer, isPageless]() {
                  progress->setLabelText(tr("Printing..."));
                  // closing the dialog only hides it from here on
                  disconnect(progress, &QProgressDialog::canceled, nullptr, nullptr);
                  progress->setCancelButton(nullptr);
                  progress->setRange(0, 0);
                  diary->printPage(printer, isPageless);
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

QString CDetailsPrj::selectedParts() const {
  QStringList ids;
  for (const part_t& part : parts) {
    if (part.widget->property("checked").toBool()) {
      ids << part.id;
    }
  }
  switch (CPlotSetup::Activities(comboTrkProfile->currentIndex())) {
    case CPlotSetup::Activities::eNone:
      ids << kProfileNone;
      break;
    case CPlotSetup::Activities::eLine:
      ids << kProfileLine;
      break;
    case CPlotSetup::Activities::eFill:
      break;
  }
  return ids.join(' ');
}

void CDetailsPrj::selectParts(const QString& ids) {
  const QStringList& list = ids.split(' ');
  for (const part_t& part : std::as_const(parts)) {
    part.widget->setProperty("checked", list.contains(part.id));
  }
  comboTrkProfile->setCurrentIndex(qint32(profileActivities(list)));
  diary->setParts(list);
}

CPlotSetup::Activities CDetailsPrj::profileActivities(const QStringList& ids) {
  if (ids.contains(kProfileNone)) {
    return CPlotSetup::Activities::eNone;
  }
  return ids.contains(kProfileLine) ? CPlotSetup::Activities::eLine : CPlotSetup::Activities::eFill;
}

void CDetailsPrj::slotPartsChanged() {
  diary->setParts(selectedParts().split(' '));
  markSetup();
}

bool CDetailsPrj::isUserSetup() const { return currentSetup().id < kMaxUserSetup; }

bool CDetailsPrj::isSetupChanged() const {
  const QStringList& ids = currentSetup().parts.split(' ');
  return comboTrkProfile->currentIndex() != qint32(profileActivities(ids)) ||
         std::any_of(parts.cbegin(), parts.cend(), [&ids](const part_t& part) {
           return part.widget->property("checked").toBool() != ids.contains(part.id);
         });
}

// 2 and 3 are old modes of the roadbook
qint32 CDetailsPrj::setupIdOf(const IGisProject& prj) { return qMin(prj.getDetailsSetup(), kRoadbook); }

void CDetailsPrj::storeSetup() {
  // an old mode of the roadbook is not a change
  if (currentSetup().id != setupIdOf(prj)) {
    prj.setDetailsSetup(currentSetup().id);
  }
}

QList<CDetailsPrj::setup_t> CDetailsPrj::fixedSetups() {
  return {{kDiary, tr("Diary"),
           "totals activities tracks tracks.activities tracks.facts tracks.texts tracks.waypoints tracks.profile.line "
           "waypoints waypoints.facts waypoints.texts routes routes.facts routes.texts areas areas.facts areas.texts"},
          {kTrackSummary, tr("Track summary"),
           "totals activities tracks tracks.activities tracks.facts tracks.texts tracks.profile.line"},
          {kRoadbook, tr("Roadbook"), "tracks tracks.facts tracks.texts tracks.roadbook tracks.profile.line"},
          {kGeocaches, tr("Geocaches"),
           "waypoints waypoints.facts waypoints.texts waypoints.geocache tracks.profile.line"}};
}

CDetailsPrj::setup_t CDetailsPrj::userSetup(const QString& name, const QString& parts) {
  const QByteArray& hash = QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha1);
  const qint32 checksum = qFromBigEndian<quint32>(hash.constData()) % 0x3FFFFFFF;
  return {kMaxUserSetup - 1 - checksum, name, parts};
}

QList<CDetailsPrj::setup_t> CDetailsPrj::loadUserSetups() {
  QList<setup_t> setups;
  SETTINGS;
  const int N = cfg.beginReadArray(kKeySetups);
  for (int n = 0; n < N; n++) {
    cfg.setArrayIndex(n);
    setups << userSetup(cfg.value("name").toString(), cfg.value("parts").toString());
  }
  cfg.endArray();
  return setups;
}

void CDetailsPrj::saveUserSetups(const QList<setup_t>& setups) {
  SETTINGS;
  cfg.remove(kKeySetups);
  cfg.beginWriteArray(kKeySetups, setups.size());
  for (qsizetype n = 0; n < setups.size(); n++) {
    cfg.setArrayIndex(n);
    cfg.setValue("name", setups[n].name);
    cfg.setValue("parts", setups[n].parts);
  }
  cfg.endArray();
}

QList<CDetailsPrj::setup_t> CDetailsPrj::allSetups() {
  QList<setup_t> setups = fixedSetups();
  SETTINGS;
  for (setup_t& setup : setups) {
    setup.parts = cfg.value(QString(kKeyFixedSetup).arg(setup.id), setup.parts).toString();
  }
  return setups + loadUserSetups();
}

void CDetailsPrj::fillSetupCombo(qint32 id) {
  setups = allSetups();
  comboSetup->clear();
  for (const setup_t& setup : std::as_const(setups)) {
    comboSetup->addItem(setup.name, setup.id);
  }
  // the first one if the setup does not exist
  comboSetup->setCurrentIndex(qMax(0, comboSetup->findData(id)));
  markSetup();
}

void CDetailsPrj::markSetup() {
  for (int i = 0; i < comboSetup->count(); i++) {
    const bool isChanged = i == comboSetup->currentIndex() && isSetupChanged();
    comboSetup->setItemText(i, isChanged ? setups[i].name + " *" : setups[i].name);
  }
  pushSaveSetup->setEnabled(isSetupChanged());
  pushRenameSetup->setEnabled(isUserSetup());
  pushDeleteSetup->setVisible(isUserSetup());
  pushResetSetup->setVisible(!isUserSetup());
  SETTINGS;
  pushResetSetup->setEnabled(isSetupChanged() || cfg.contains(QString(kKeyFixedSetup).arg(currentSetup().id)));
}

void CDetailsPrj::selectSetup(qint32 id) {
  fillSetupCombo(id);
  slotSelectSetup(comboSetup->currentIndex());
}

void CDetailsPrj::slotSelectSetup(int idx) {
  selectParts(setups[idx].parts);
  markSetup();
  storeSetup();
  if (groupTrk->isChecked() && checkTrkRoadbook->isChecked()) {
    askForCorrelation();
  }
}

QString CDetailsPrj::askSetupName(const QString& title) {
  const QString& name = QInputDialog::getText(this, title, tr("Enter a name for the setup."), QLineEdit::Normal,
                                              isUserSetup() ? currentSetup().name : QString())
                            .trimmed();
  const QList<setup_t>& fixed = fixedSetups();
  for (const setup_t& setup : fixed) {
    if (setup.name == name) {
      QMessageBox::information(this, title, tr("\"%1\" exists already. Please enter another name.").arg(name));
      return {};
    }
  }
  return name;
}

void CDetailsPrj::saveSetup(const setup_t& setup) {
  if (setup.id < kMaxUserSetup) {
    QList<setup_t> userSetups = loadUserSetups();
    auto it =
        std::find_if(userSetups.begin(), userSetups.end(), [&setup](const setup_t& s) { return s.id == setup.id; });
    if (it == userSetups.end()) {
      userSetups << setup;
    } else {
      *it = setup;
    }
    saveUserSetups(userSetups);
  } else {
    SETTINGS;
    cfg.setValue(QString(kKeyFixedSetup).arg(setup.id), setup.parts);
  }
  fillSetupCombo(setup.id);
  storeSetup();
}

void CDetailsPrj::slotSaveSetup() { saveSetup({currentSetup().id, currentSetup().name, selectedParts()}); }

void CDetailsPrj::slotSaveSetupAs() {
  const QString& title = tr("Save setup...");
  const QString& name = askSetupName(title);
  if (name.isEmpty()) {
    return;
  }
  const setup_t& setup = userSetup(name, selectedParts());
  if (setup.id != currentSetup().id && comboSetup->findData(setup.id) != NOIDX &&
      QMessageBox::question(this, title, tr("\"%1\" exists already. Do you want to replace it?").arg(name)) !=
          QMessageBox::Yes) {
    return;
  }
  saveSetup(setup);
}

void CDetailsPrj::slotRenameSetup() {
  const QString& title = tr("Rename setup...");
  const qint32 id = currentSetup().id;
  const QString& name = askSetupName(title);
  if (name.isEmpty() || name == currentSetup().name) {
    return;
  }
  QList<setup_t> userSetups = loadUserSetups();
  for (const setup_t& setup : std::as_const(userSetups)) {
    if (setup.name == name) {
      QMessageBox::information(this, title, tr("\"%1\" exists already. Please enter another name.").arg(name));
      return;
    }
  }
  for (setup_t& setup : userSetups) {
    if (setup.id == id) {
      setup = userSetup(name, setup.parts);
    }
  }
  saveUserSetups(userSetups);
  // a new name is a new id: other projects with this setup show the first one
  fillSetupCombo(userSetup(name, {}).id);
  storeSetup();
}

void CDetailsPrj::slotDeleteSetup() {
  const qint32 id = currentSetup().id;
  if (QMessageBox::question(this, tr("Delete setup..."),
                            tr("Do you want to delete \"%1\"?").arg(currentSetup().name)) != QMessageBox::Yes) {
    return;
  }
  QList<setup_t> userSetups = loadUserSetups();
  userSetups.removeIf([id](const setup_t& setup) { return setup.id == id; });
  saveUserSetups(userSetups);
  selectSetup(kDiary);
}

void CDetailsPrj::slotResetSetup() {
  const qint32 id = currentSetup().id;
  if (QMessageBox::question(this, tr("Reset setup..."),
                            tr("Do you want to reset \"%1\" to its default?").arg(currentSetup().name)) !=
      QMessageBox::Yes) {
    return;
  }
  SETTINGS;
  cfg.remove(QString(kKeyFixedSetup).arg(id));
  selectSetup(id);
}

void CDetailsPrj::askForCorrelation() {
  if (prj.doCorrelation() || prj.isOnDevice()) {
    return;
  }
  const QString& msg =
      tr("The roadbook needs the correlation of tracks and waypoints, which is switched off for this project. Do you "
         "want to switch it on again?");
  // a reload of the project deletes this and the dialog with it: no dialog on the stack
  const QPointer<QMessageBox> dlg = new QMessageBox(QMessageBox::Question, tr("Correlation..."),
                                                    QString("<h3>%1</h3>").arg(prj.getName().toHtmlEscaped()) + msg,
                                                    QMessageBox::Yes | QMessageBox::No, this);
  dlg->setDefaultButton(QMessageBox::Yes);
  const bool isYes = dlg->exec() == QMessageBox::Yes;
  if (dlg.isNull()) {
    return;
  }
  delete dlg;
  if (isYes) {
    prj.switchOnCorrelation();
    prj.setChanged();
    slotSetupGui();
  }
}

void CDetailsPrj::updateData() {
  if (!prj.isNoUpdate()) {
    // once for a change of many tracks
    timerUpdateTime->start();
  }
}

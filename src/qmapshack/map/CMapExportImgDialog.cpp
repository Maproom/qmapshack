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

#include "map/CMapExportImgDialog.h"

#include <QtWidgets>

#include "export/CToolExportImg.h"
#include "helpers/CSettings.h"
#include "setup/IAppSetup.h"
#include "shell/CShell.h"

CMapExportImgDialog::CMapExportImgDialog(const QString& filename, QWidget* parent)
    : QDialog(parent), filename(filename) {
  setupUi(this);
  setAttribute(Qt::WA_DeleteOnClose);

  const QFileInfo fi(filename);
  labelMap->setText(tr("Map: %1").arg(QDir::toNativeSeparators(filename)));

  form = new CToolExportImg();
  verticalLayout->insertWidget(verticalLayout->indexOf(labelMap) + 1, form);

  shell = new CShell(this, /*isSingleton=*/false);
  shell->setVisible(false);
  shell->setMinimumHeight(8 * shell->fontMetrics().lineSpacing());
  verticalLayout->insertWidget(verticalLayout->indexOf(buttonBox), shell);

  pushStart = buttonBox->addButton(tr("Export"), QDialogButtonBox::ActionRole);

  SETTINGS;
  cfg.beginGroup("MapExportImg");
  form->loadSettings(cfg);
  cfg.endGroup();

  form->setDescription(fi.completeBaseName());
  lineTarget->setText(QDir::toNativeSeparators(fi.absoluteDir().filePath(fi.completeBaseName() + ".img")));

  connect(form, &CToolExportImg::sigChanged, this, &CMapExportImgDialog::slotUpdateStart);
  connect(lineTarget, &QLineEdit::textChanged, this, &CMapExportImgDialog::slotUpdateStart);
  connect(toolTarget, &QToolButton::clicked, this, &CMapExportImgDialog::slotSelectTarget);
  connect(pushStart, &QPushButton::clicked, this, &CMapExportImgDialog::slotStart);
  connect(buttonBox, &QDialogButtonBox::rejected, this, &CMapExportImgDialog::reject);
  connect(shell, &CShell::sigFinishedJob, this, &CMapExportImgDialog::slotJobFinished);

  slotUpdateStart();
}

CMapExportImgDialog::~CMapExportImgDialog() {
  SETTINGS;
  cfg.beginGroup("MapExportImg");
  form->saveSettings(cfg);
  cfg.endGroup();
}

void CMapExportImgDialog::reject() {
  if (isJobRunning()) {
    close();  // closeEvent() asks before it aborts
    return;
  }
  QDialog::reject();
}

void CMapExportImgDialog::closeEvent(QCloseEvent* e) {
  if (isJobRunning()) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Abort"), tr("The export is still running.\n\nAbort it and remove the incomplete file?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
      e->ignore();
      return;
    }
    // the export can end while the question is open
    if (isJobRunning()) {
      canceling = true;
      shell->slotCancel();
      e->ignore();
      return;
    }
  }
  QDialog::closeEvent(e);
}

QString CMapExportImgDialog::targetFile() const {
  QString target = QDir::fromNativeSeparators(lineTarget->text().trimmed());
  if (!target.isEmpty() && QFileInfo(target).suffix().toLower() != "img") {
    target += ".img";
  }
  return target;
}

void CMapExportImgDialog::slotSelectTarget() {
  const QString& target =
      QFileDialog::getSaveFileName(this, tr("Select target file..."), targetFile(), tr("Garmin IMG (*.img)"));
  if (!target.isEmpty()) {
    lineTarget->setText(QDir::toNativeSeparators(target));
  }
}

void CMapExportImgDialog::slotUpdateStart() {
  pushStart->setEnabled(!isJobRunning() && form->isComplete() && !targetFile().isEmpty());
}

void CMapExportImgDialog::slotStart() {
  const QString& map2img = IAppSetup::getPlatformInstance()->findExecutable("qmt_map2img");
  if (map2img.isEmpty()) {
    QMessageBox::warning(this, tr("qmt_map2img not found"),
                         tr("Could not locate qmt_map2img. Make sure it is installed next to QMapShack or on PATH."));
    return;
  }

  runningTarget = targetFile();
  if (QFileInfo::exists(runningTarget)) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Replace file"),
        tr("%1 already exists.\n\nDo you want to replace it?").arg(QDir::toNativeSeparators(runningTarget)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
      return;
    }
  }

  QStringList args = form->getArgs();
  args << "-o" << runningTarget << filename;

  jobStart = QDateTime::currentDateTimeUtc();
  jobId = shell->execute({CShellCmd(map2img, args)});
  if (jobId < 0) {
    jobId = 0;
    return;
  }

  shell->setVisible(true);
  form->setEnabled(false);
  lineTarget->setEnabled(false);
  toolTarget->setEnabled(false);
  slotUpdateStart();
}

void CMapExportImgDialog::slotJobFinished(qint32 id) {
  if (id != jobId) {
    return;
  }
  jobId = 0;

  // qmt_map2img writes the IMG file last: one changed since the start is incomplete (FAT keeps 2 s steps)
  const QFileInfo fi(runningTarget);
  if (!shell->lastJobSucceeded() && fi.exists() && fi.lastModified().toUTC() >= jobStart.addSecs(-2)) {
    if (QFile::remove(runningTarget)) {
      shell->stdOut(tr("Removed the incomplete file %1.\n").arg(QDir::toNativeSeparators(runningTarget)));
    }
  }

  form->setEnabled(true);
  lineTarget->setEnabled(true);
  toolTarget->setEnabled(true);
  slotUpdateStart();

  if (canceling) {
    canceling = false;
    close();
  }
}

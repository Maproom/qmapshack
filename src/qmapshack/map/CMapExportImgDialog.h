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

#ifndef CMAPEXPORTIMGDIALOG_H
#define CMAPEXPORTIMGDIALOG_H

#include <QDialog>
#include <memory>

#include "ui_IMapExportImgDialog.h"

class CShell;
class CToolExportImg;
class QPushButton;
class QTemporaryDir;

/**
   @brief Export a raster map to a Garmin IMG file by qmt_map2img.

   Shown with show(), not exec(); deletes itself on close (Qt::WA_DeleteOnClose).
 */
class CMapExportImgDialog : public QDialog, private Ui::IMapExportImgDialog {
  Q_OBJECT
 public:
  /**
     @param filename the map file to export
     @param map2img  the path of qmt_map2img
     @param parent   the parent widget
   */
  CMapExportImgDialog(const QString& filename, const QString& map2img, QWidget* parent);
  virtual ~CMapExportImgDialog();

 protected:
  void closeEvent(QCloseEvent* e) override;
  void reject() override;

 private slots:
  void slotSelectTarget();
  void slotStart();
  void slotJobFinished(qint32 id);
  void slotUpdateStart();

 private:
  /** @return the target file with the suffix .img */
  QString targetFile() const;
  bool isJobRunning() const { return jobId != 0; }

  const QString filename;
  const QString map2img;
  CToolExportImg* form = nullptr;
  CShell* shell = nullptr;
  QPushButton* pushStart = nullptr;
  qint32 jobId = 0;
  QString runningTarget;                  /**< the IMG file written by the running job */
  std::unique_ptr<QTemporaryDir> workDir; /**< holds qmt_map2img's working folder; removed after the job */
  bool closeWhenJobEnds = false;          /**< the user confirmed closing during a job: close once it has ended */
};

#endif  // CMAPEXPORTIMGDIALOG_H

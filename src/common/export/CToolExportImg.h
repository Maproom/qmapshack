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

#ifndef CTOOLEXPORTIMG_H
#define CTOOLEXPORTIMG_H

#include <memory>

#include "ui_IToolExportImg.h"

class QSettings;
class QTemporaryDir;

/** Map options for qmt_map2img; an empty optional field leaves the encoder's default. */
class CToolExportImg : public QWidget, private Ui::IToolExportImg {
  Q_OBJECT
 public:
  CToolExportImg();
  virtual ~CToolExportImg() = default;

  /** @return true if every mandatory field is set and every field is valid */
  bool isComplete() const;
  /** @return the map options as command line arguments */
  QStringList getArgs() const;
  /** @brief Set the description; the field keeps at most 50 characters. */
  void setDescription(const QString& text);
  /** @return a new folder for qmt_map2img's --tmpdir, removed with the object; nullptr after a warning if none could
   * be made */
  static std::unique_ptr<QTemporaryDir> createWorkDir(QWidget* parent);

  /** @brief Store every field's text, also an empty one. */
  void saveSettings(QSettings& cfg) const;
  void loadSettings(QSettings& cfg);

 signals:
  void sigChanged();

 protected:
  void changeEvent(QEvent* e) override;

 private:
  /** @return false for an empty mandatory field and for a filled one its validator rejects */
  bool isValid(const QLineEdit* line) const;
  /** @brief Mark every field that is not valid with the error colours. */
  void updateMarks();
};

#endif  // CTOOLEXPORTIMG_H

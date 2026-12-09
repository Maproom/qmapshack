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

#include "export/CToolExportImg.h"

#include <QtWidgets>
#include <algorithm>

#include "theme/CUiTheme.h"

CToolExportImg::CToolExportImg() {
  setupUi(this);

  const QString required = tr("required");
  lineDescription->setPlaceholderText(required);
  lineMapId->setPlaceholderText(required);
  lineFamilyId->setPlaceholderText(required);
  lineProductId->setPlaceholderText(tr("default: 1"));
  lineFamilyName->setPlaceholderText(tr("default: the description"));
  lineSeriesName->setPlaceholderText(tr("default: the description"));
  lineAreaName->setPlaceholderText(tr("default: empty"));
  lineCopyright->setPlaceholderText(tr("default: none"));
  lineDrawPriority->setPlaceholderText(tr("default: 20"));

  lineDescription->setMaxLength(50);
  for (QLineEdit* line : {lineFamilyName, lineSeriesName, lineAreaName, lineCopyright}) {
    line->setMaxLength(255);
  }
  // digits only, as the encoder takes them: QIntValidator also accepts group separators and a sign
  lineMapId->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{8}"), this));
  lineFamilyId->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,5}"), this));
  lineProductId->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,5}"), this));
  lineDrawPriority->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,3}"), this));

  // rich text, so the tooltip wraps; the label shows it, too
  auto setToolTip = [](QLineEdit* line, QLabel* label, const QString& text) {
    const QString& html = "<p>" + text.toHtmlEscaped() + "</p>";
    line->setToolTip(html);
    label->setToolTip(html);
  };
  setToolTip(lineDescription, labelDescription,
             tr("The map's name. The device lists the map by it in its map list. At most 50 characters."));
  setToolTip(
      lineMapId, labelMapId,
      tr("The number of the map's first tile, 8 digits; a large map has several tiles, numbered on from this one. "
         "Every map on a device needs numbers of its own: maps whose numbers overlap get in each other's way."));
  setToolTip(lineFamilyId, labelFamilyId,
             tr("Identifies the map on the device, 1 to 65535. Every map on a device needs a family ID of its own."));
  setToolTip(lineProductId, labelProductId,
             tr("Product within the family, 1 to 65535. Stored in the map; where a device shows or uses "
                "it is not known."));
  setToolTip(lineFamilyName, labelFamilyName,
             tr("Name of the map family. Stored in the map; where a device shows it is not known."));
  setToolTip(lineSeriesName, labelSeriesName,
             tr("Name of the map series. Stored in the map; where a device shows it is not known."));
  setToolTip(lineAreaName, labelAreaName,
             tr("Name of the area the map covers. Stored in the map; where a device shows it is not known."));
  setToolTip(lineCopyright, labelCopyright,
             tr("Copyright notice. Stored in the map; where a device shows it is not known."));
  setToolTip(lineDrawPriority, labelDrawPriority,
             tr("0 to 255. Where maps overlap, the one with the higher value is drawn on top."));

  for (QLineEdit* line : findChildren<QLineEdit*>()) {
    connect(line, &QLineEdit::textChanged, this, &CToolExportImg::updateMarks);
    connect(line, &QLineEdit::textChanged, this, &CToolExportImg::sigChanged);
  }
  updateMarks();
}

void CToolExportImg::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if (CUiTheme::isPaletteChange(e)) {
    updateMarks();
  }
}

bool CToolExportImg::isValid(const QLineEdit* line) const {
  if (line->text().trimmed().isEmpty()) {
    return line != lineDescription && line != lineMapId && line != lineFamilyId;
  }
  if (!line->hasAcceptableInput()) {
    return false;
  }
  const qint32 min = line == lineDrawPriority ? 0 : 1;
  const qint32 max = line == lineDrawPriority ? 255 : 65535;
  if (line == lineFamilyId || line == lineProductId || line == lineDrawPriority) {
    const qint32 value = line->text().toInt();
    return value >= min && value <= max;
  }
  return true;
}

void CToolExportImg::updateMarks() {
  const QString& error = "QLineEdit {" + CUiTheme::css(CUiTheme::Role::eError) + "}";
  for (QLineEdit* line : findChildren<QLineEdit*>()) {
    const QString& sheet = isValid(line) ? QString() : error;
    // a style sheet set again restyles the widget, so only on a change
    if (line->styleSheet() != sheet) {
      line->setStyleSheet(sheet);
    }
  }
}

void CToolExportImg::saveSettings(QSettings& cfg) const {
  cfg.beginGroup("Img");
  for (const QLineEdit* line : findChildren<QLineEdit*>()) {
    cfg.setValue(line->objectName(), line->text());
  }
  cfg.endGroup();
}

void CToolExportImg::loadSettings(QSettings& cfg) {
  cfg.beginGroup("Img");
  for (QLineEdit* line : findChildren<QLineEdit*>()) {
    line->setText(cfg.value(line->objectName(), "").toString());
  }
  cfg.endGroup();
}

bool CToolExportImg::isComplete() const {
  const QList<QLineEdit*>& lines = findChildren<QLineEdit*>();
  return std::all_of(lines.begin(), lines.end(), [this](const QLineEdit* line) { return isValid(line); });
}

void CToolExportImg::setDescription(const QString& text) { lineDescription->setText(text); }

std::unique_ptr<QTemporaryDir> CToolExportImg::createWorkDir(QWidget* parent) {
  // a killed qmt_map2img leaves its working folder: give it one to remove afterwards
  auto dir = std::make_unique<QTemporaryDir>(QDir::temp().filePath("qmt_map2img-XXXXXX"));
  if (!dir->isValid()) {
    QMessageBox::warning(parent, tr("Export failed"),
                         tr("Could not create a temporary folder: %1").arg(dir->errorString()));
    return nullptr;
  }
  return dir;
}

QStringList CToolExportImg::getArgs() const {
  QStringList args;
  auto add = [&args](const QString& option, const QLineEdit* line) {
    const QString& value = line->text().trimmed();
    if (!value.isEmpty()) {
      args << option << value;
    }
  };
  add("--description", lineDescription);
  add("--mapname", lineMapId);
  add("--family-id", lineFamilyId);
  add("--product-id", lineProductId);
  add("--family-name", lineFamilyName);
  add("--series-name", lineSeriesName);
  add("--area-name", lineAreaName);
  add("--copyright-message", lineCopyright);
  add("--draw-priority", lineDrawPriority);
  return args;
}

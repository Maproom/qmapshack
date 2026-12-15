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

#include "plot/CPlotLimitsDialog.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSignalBlocker>

#include "gis/trk/CGisItemTrk.h"
#include "helpers/CLimit.h"
#include "plot/CPlotController.h"

namespace {
constexpr qreal kLimitMax = 1000000;

QDoubleSpinBox* createSpin(const QString& name, QWidget* parent) {
  QDoubleSpinBox* spin = new QDoubleSpinBox(parent);
  spin->setObjectName(name);
  spin->setRange(-kLimitMax, kLimitMax);
  // shown at the minimum, which stands for no limit
  spin->setSpecialValueText("-");
  // a half typed number is no limit yet
  spin->setKeyboardTracking(false);
  return spin;
}

void showValue(QDoubleSpinBox* spin, qreal val, const CLimit& limit) {
  const QSignalBlocker block(spin);
  spin->setSuffix(limit.getUnit());
  spin->setValue(val == NOFLOAT ? spin->minimum() : val);
  spin->setEnabled(limit.getMode() != CLimit::eModeAuto);
}
}  // namespace

CPlotLimitsDialog::CPlotLimitsDialog(CGisItemTrk& trk, const QStringList& keys, QWidget* parent) : QDialog(parent) {
  setupUi(this);
  // Enter ends the input of a limit, not the dialog
  buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);
  for (const QString& key : keys) {
    addRow(trk, key);
  }
}

void CPlotLimitsDialog::fillModes(QComboBox* combo, const QString& labelAuto) {
  combo->addItem(labelAuto, QVariant::fromValue(CLimit::eModeAuto));
  combo->addItem(tr("This track"), QVariant::fromValue(CLimit::eModeUser));
  combo->addItem(tr("All tracks"), QVariant::fromValue(CLimit::eModeSys));
}

void CPlotLimitsDialog::addRow(CGisItemTrk& trk, const QString& key) {
  QComboBox* combo = new QComboBox(this);
  combo->setObjectName("comboMode_" + key);
  combo->setToolTip(
      tr("Limits of the value: automatic, for this track only, or shared by all tracks with this setting"));
  fillModes(combo, tr("Automatic"));
  QDoubleSpinBox* spinMin = createSpin("spinMin_" + key, this);
  QDoubleSpinBox* spinMax = createSpin("spinMax_" + key, this);

  CLimit& limit = trk.getGraphLimit(key);
  const auto update = [&trk, &limit, key, combo, spinMin, spinMax]() {
    combo->setCurrentIndex(combo->findData(QVariant::fromValue(limit.getMode())));
    // automatic limits leave a side open that fits the data
    const qreal min = limit.getMin();
    const qreal max = limit.getMax();
    showValue(spinMin, min == NOFLOAT ? trk.getMin(key) : min, limit);
    showValue(spinMax, max == NOFLOAT ? trk.getMax(key) : max, limit);
  };
  connect(&limit, &CLimit::sigChanged, this, update);
  connect(combo, &QComboBox::activated, this,
          [&limit, combo]() { limit.setMode(combo->currentData().value<CLimit::mode_e>()); });
  connect(spinMin, &QDoubleSpinBox::valueChanged, this,
          [&limit, spinMin](double val) { limit.setMin(val == spinMin->minimum() ? NOFLOAT : val); });
  connect(spinMax, &QDoubleSpinBox::valueChanged, this,
          [&limit, spinMax](double val) { limit.setMax(val == spinMax->minimum() ? NOFLOAT : val); });
  update();

  const qint32 n = layoutLimits->rowCount();
  layoutLimits->addWidget(new QLabel(CPlotController::valueName(key), this), n, 0);
  layoutLimits->addWidget(combo, n, 1);
  layoutLimits->addWidget(spinMin, n, 2);
  layoutLimits->addWidget(spinMax, n, 3);
}

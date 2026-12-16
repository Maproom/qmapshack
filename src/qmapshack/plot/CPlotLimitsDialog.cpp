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

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <algorithm>
#include <functional>

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CTrkScenarioStore.h"
#include "helpers/CLimit.h"
#include "plot/CPlotController.h"

namespace {
constexpr qreal kLimitMax = 1000000;

/** A limit; the field is empty without one, which is the minimum of the range */
class CSpinLimit : public QDoubleSpinBox {
 public:
  CSpinLimit(const QString& name, std::function<qreal()> getAuto, QWidget* parent)
      : QDoubleSpinBox(parent), funcGetAuto(getAuto) {
    setObjectName(name);
    setRange(-kLimitMax, kLimitMax);
    lineEdit()->setPlaceholderText(CPlotLimitsDialog::tr("auto"));
    // a half typed number is no limit yet
    setKeyboardTracking(false);
  }
  virtual ~CSpinLimit() = default;

  QValidator::State validate(QString& text, int& pos) const override {
    return text.isEmpty() ? QValidator::Acceptable : QDoubleSpinBox::validate(text, pos);
  }

  qreal valueFromText(const QString& text) const override {
    return text.isEmpty() ? minimum() : QDoubleSpinBox::valueFromText(text);
  }

  QString textFromValue(qreal val) const override {
    return val == minimum() ? QString() : QDoubleSpinBox::textFromValue(val);
  }

  void stepBy(int steps) override {
    // the steps start at the range shown
    const qreal start = value() == minimum() ? funcGetAuto() : NOFLOAT;
    if (start == NOFLOAT) {
      QDoubleSpinBox::stepBy(steps);
    } else {
      setValue(start);
    }
  }

 private:
  const std::function<qreal()> funcGetAuto;
};

void showValue(QDoubleSpinBox* spin, qreal val) {
  const QSignalBlocker block(spin);
  spin->setValue(val == NOFLOAT ? spin->minimum() : val);
}
}  // namespace

CPlotLimitsDialog::CPlotLimitsDialog(CGisItemTrk& trk, const QStringList& keys, QWidget* parent)
    : QDialog(parent), trk(trk) {
  setupUi(this);
  // Enter ends the input of a limit, not the dialog
  buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);
  for (const QString& key : keys) {
    addRow(trk, key);
  }
  updateHint();
}

void CPlotLimitsDialog::addRow(CGisItemTrk& trk, const QString& key) {
  CLimit& limit = trk.getGraphLimit(key);
  const auto getMin = [&trk, &limit, key]() { return limit.getMin() == NOFLOAT ? trk.getMin(key) : limit.getMin(); };
  const auto getMax = [&trk, &limit, key]() { return limit.getMax() == NOFLOAT ? trk.getMax(key) : limit.getMax(); };
  QDoubleSpinBox* spinMin = new CSpinLimit("spinMin_" + key, getMin, this);
  QDoubleSpinBox* spinMax = new CSpinLimit("spinMax_" + key, getMax, this);
  for (QDoubleSpinBox* spin : {spinMin, spinMax}) {
    spin->setToolTip(tr("Empty: automatic, the range of the track"));
  }
  QCheckBox* check = new QCheckBox(tr("Only this track"), this);
  check->setObjectName("checkOnlyTrack_" + key);
  check->setToolTip(tr("The track has its own limits, whatever the scenario has"));
  checksOnlyTrack << check;

  const auto update = [this, &limit, check, spinMin, spinMax]() {
    check->setChecked(limit.getMode() != CLimit::eModeSys);
    showValue(spinMin, limit.getMinSet());
    showValue(spinMax, limit.getMaxSet());
    updateHint();
  };
  connect(&limit, &CLimit::sigChanged, this, update);
  connect(check, &QCheckBox::clicked, this, [&limit](bool on) {
    const qreal min = limit.getMinSet();
    const qreal max = limit.getMaxSet();
    limit.setMode(on ? CLimit::eModeUser : CLimit::eModeSys);
    if (on) {
      // the numbers shown stay
      limit.setMin(min);
      limit.setMax(max);
    }
  });
  connect(spinMin, &QDoubleSpinBox::valueChanged, this,
          [&limit, spinMin](double val) { limit.setMin(val == spinMin->minimum() ? NOFLOAT : val); });
  connect(spinMax, &QDoubleSpinBox::valueChanged, this,
          [&limit, spinMax](double val) { limit.setMax(val == spinMax->minimum() ? NOFLOAT : val); });
  update();

  const qint32 n = layoutLimits->rowCount();
  const QString& name = CPlotController::valueName(key);
  const QString& unit = limit.getUnit();
  layoutLimits->addWidget(new QLabel(unit.isEmpty() ? name : QString("%1 [%2]").arg(name, unit), this), n, 0);
  layoutLimits->addWidget(spinMin, n, 1);
  layoutLimits->addWidget(spinMax, n, 2);
  layoutLimits->addWidget(check, n, 3);
}

void CPlotLimitsDialog::updateHint() {
  const qsizetype count = std::count_if(checksOnlyTrack.cbegin(), checksOnlyTrack.cend(),
                                        [](const QCheckBox* check) { return check->isChecked(); });
  const QString& name = CTrkScenarioStore::self().get(trk.getScenarioId()).name;
  if (count == checksOnlyTrack.size()) {
    labelHint->setText(tr("These limits apply to this track only."));
  } else if (count == 0) {
    labelHint->setText(tr("These limits apply to all tracks with the scenario \"%1\" once it is saved.").arg(name));
  } else {
    labelHint->setText(
        tr("Limits without a tick apply to all tracks with the scenario \"%1\" once it is saved.").arg(name));
  }
}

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

#include "gis/trk/CTrkStyleWindow.h"

#include <QtWidgets>

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/CKnownExtension.h"
#include "helpers/Signals.h"

CTrkStyleWindow::CTrkStyleWindow(CGisItemTrk& trk, QWidget* parent) : QWidget(parent, Qt::Tool), trk(trk) {
  setupUi(this);

  QPixmap icon(14, 14);
  for (const IGisItem::color_t& color : IGisItem::getColorMap()) {
    icon.fill(color.color);
    comboColor->addItem(icon, color.label, color.color);
  }
  layoutLegend->setAlignment(Qt::AlignTop);
  widgetColorActivity->setTrack(&trk);

  comboLimitStyle->addItem(tr("Automatic (track's range)"), QVariant::fromValue(CLimit::eModeAuto));
  comboLimitStyle->addItem(tr("This track"), QVariant::fromValue(CLimit::eModeUser));
  comboLimitStyle->addItem(tr("All tracks"), QVariant::fromValue(CLimit::eModeSys));
  for (QComboBox* combo : {comboLineWidthMode, comboArrowsMode}) {
    combo->addItem(tr("This track"), QVariant::fromValue(CValue::eModeUser));
    combo->addItem(tr("All tracks"), QVariant::fromValue(CValue::eModeSys));
  }
  setTabOrder(comboLimitStyle, spinLimitHigh);
  setTabOrder(spinLimitHigh, spinLimitLow);

  connect(radioColorSolid, &QRadioButton::clicked, this, [this]() { this->trk.setColorizeSource(QString()); });
  connect(radioColorActivity, &QRadioButton::clicked, this, [this]() { this->trk.setColorizeSource("activity"); });
  connect(radioColorValue, &QRadioButton::clicked, this,
          [this]() { this->trk.setColorizeSource(comboColorSource->currentData().toString()); });
  connect(comboColor, &QComboBox::currentIndexChanged, this, &CTrkStyleWindow::slotColorChanged);
  connect(comboColorSource, &QComboBox::currentIndexChanged, this, &CTrkStyleWindow::slotColorSourceChanged);

  connect(comboLimitStyle, &QComboBox::activated, this, &CTrkStyleWindow::slotSetLimitMode);
  connect(spinLimitHigh, &CDoubleSpinBox::valueChangedByStep, this, &CTrkStyleWindow::slotColorLimitHighChanged);
  connect(spinLimitHigh, &CDoubleSpinBox::editingFinished, this, &CTrkStyleWindow::slotColorLimitHighChanged);
  connect(spinLimitLow, &CDoubleSpinBox::valueChangedByStep, this, &CTrkStyleWindow::slotColorLimitLowChanged);
  connect(spinLimitLow, &CDoubleSpinBox::editingFinished, this, &CTrkStyleWindow::slotColorLimitLowChanged);

  connect(spinLineWidth, &QSpinBox::valueChanged, this, &CTrkStyleWindow::slotLineWidth);
  connect(comboLineWidthMode, &QComboBox::activated, this, &CTrkStyleWindow::slotLineWidthMode);
  connect(checkWithArrows, &QCheckBox::toggled, this, &CTrkStyleWindow::slotWithArrows);
  connect(comboArrowsMode, &QComboBox::activated, this, &CTrkStyleWindow::slotWithArrowsMode);
}

bool CTrkStyleWindow::event(QEvent* e) {
  // the window of another track can have changed the values for all tracks
  if (e->type() == QEvent::WindowActivate) {
    X______________BlockAllSignals______________X(this);
    updateWidthAndArrows();
    X_____________UnBlockAllSignals_____________X(this);
  }
  return QWidget::event(e);
}

void CTrkStyleWindow::updateWidthAndArrows() {
  const bool isNogo = trk.isNogo();
  spinLineWidth->setValue(trk.lineScale.val().toDouble());
  comboLineWidthMode->setCurrentIndex(comboLineWidthMode->findData(QVariant::fromValue(trk.lineScale.getMode())));

  checkWithArrows->setEnabled(!isNogo);
  checkWithArrows->setChecked(!isNogo && trk.showArrows.val().toBool());
  comboArrowsMode->setEnabled(!isNogo);
  comboArrowsMode->setCurrentIndex(comboArrowsMode->findData(QVariant::fromValue(trk.showArrows.getMode())));
}

void CTrkStyleWindow::updateData() {
  setWindowTitle(tr("Style: %1").arg(trk.getName()));

  X______________BlockAllSignals______________X(this);

  comboColor->setCurrentIndex(trk.getColorIdx());
  updateWidthAndArrows();

  // the value selected last stays selected if the track is colored by something else
  QString value = comboColorSource->currentData().toString();
  comboColorSource->clear();
  const QList<QString>& keys = trk.getExistingDataSources();
  for (const QString& key : keys) {
    const CKnownExtension& ext = CKnownExtension::get(key);
    QIcon icon(ext.icon);
    comboColorSource->addItem(icon, ext.known ? ext.nameLongText : key, key);
  }

  QString source = trk.getColorizeSource();
  const bool enabledActivity = source == "activity";
  if (!source.isEmpty() && !enabledActivity) {
    if (keys.contains(source)) {
      value = source;
    } else {
      trk.setColorizeSource(QString());
      source.clear();
    }
  }
  comboColorSource->setCurrentIndex(qMax(0, comboColorSource->findData(value)));

  const CKnownExtension extColor = CKnownExtension::get(source);
  const bool enabledSolid = source.isEmpty();
  const bool enabledValue = !enabledSolid && !enabledActivity;
  const bool enabledColorize = enabledValue && !extColor.isCategorical();

  radioColorSolid->setChecked(enabledSolid);
  radioColorActivity->setChecked(enabledActivity);
  radioColorValue->setChecked(enabledValue);
  radioColorValue->setEnabled(!keys.isEmpty());

  labelColorSource->setVisible(enabledValue);
  comboColorSource->setVisible(enabledValue);
  labelColor->setVisible(!enabledValue);
  comboColor->setVisible(enabledSolid);
  widgetLegend->setVisible(enabledValue);
  widgetLegend->setCategories(extColor.categories);

  // another colorize source has other limits
  disconnect(connectionColorLimit);
  connectionColorLimit = connect(&trk.getColorLimit(), &CLimit::sigChanged, this, [this]() {
    spinLimitLow->setValue(trk.getColorizeLimitLow());
    spinLimitHigh->setValue(trk.getColorizeLimitHigh());
  });

  const CLimit::mode_e limitMode = trk.getColorLimit().getMode();
  labelLimitStyle->setVisible(enabledColorize);
  comboLimitStyle->setVisible(enabledColorize);
  comboLimitStyle->setCurrentIndex(comboLimitStyle->findData(QVariant::fromValue(limitMode)));
  spinLimitLow->setVisible(enabledColorize);
  spinLimitLow->setEnabled(limitMode != CLimit::eModeAuto);
  spinLimitHigh->setVisible(enabledColorize);
  spinLimitHigh->setEnabled(limitMode != CLimit::eModeAuto);

  if (enabledColorize) {
    const CKnownExtension& ext = CKnownExtension::get(source);

    spinLimitLow->setMinimum(ext.minimum);
    spinLimitLow->setMaximum(ext.maximum);
    spinLimitLow->setSuffix(ext.unit);
    spinLimitLow->setValue(trk.getColorizeLimitLow());

    spinLimitHigh->setMinimum(ext.minimum);
    spinLimitHigh->setMaximum(ext.maximum);
    spinLimitHigh->setSuffix(ext.unit);
    spinLimitHigh->setValue(trk.getColorizeLimitHigh());

    widgetLegend->setMinimum(spinLimitLow->value());
    widgetLegend->setMaximum(spinLimitHigh->value());
    widgetLegend->setUnit(ext.unit);
  }

  widgetColorActivity->updateData();
  widgetColorActivity->setVisible(enabledActivity);

  X_____________UnBlockAllSignals_____________X(this);
}

void CTrkStyleWindow::slotColorChanged(int idx) {
  if (trk.getColorIdx() != idx) {
    trk.setColor(idx);
  }
}

void CTrkStyleWindow::slotColorSourceChanged(int idx) {
  trk.setColorizeSource(comboColorSource->itemData(idx).toString());
}

void CTrkStyleWindow::slotColorLimitHighChanged() {
  const qreal val = spinLimitHigh->value();
  trk.setColorizeLimitHigh(val);
  widgetLegend->setMaximum(val);
}

void CTrkStyleWindow::slotColorLimitLowChanged() {
  const qreal val = spinLimitLow->value();
  trk.setColorizeLimitLow(val);
  widgetLegend->setMinimum(val);
}

void CTrkStyleWindow::slotSetLimitMode() {
  trk.getColorLimit().setMode(comboLimitStyle->currentData().value<CLimit::mode_e>());
  trk.updateVisuals(CGisItemTrk::eVisualColorLegend | CGisItemTrk::eVisualDetails,
                    "CTrkStyleWindow::slotSetLimitMode()");
}

void CTrkStyleWindow::slotLineWidthMode() {
  trk.lineScale.setMode(comboLineWidthMode->currentData().value<CValue::mode_e>());
  spinLineWidth->setValue(trk.lineScale.val().toDouble());
}

void CTrkStyleWindow::slotLineWidth(int width) { trk.lineScale = width; }

void CTrkStyleWindow::slotWithArrowsMode() {
  trk.showArrows.setMode(comboArrowsMode->currentData().value<CValue::mode_e>());
  checkWithArrows->setChecked(trk.showArrows.val().toBool());
}

void CTrkStyleWindow::slotWithArrows(bool yes) { trk.showArrows = yes; }

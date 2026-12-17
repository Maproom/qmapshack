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

#include "plot/CPlotSetupDialog.h"

#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <algorithm>

#include "gis/trk/CGisItemTrk.h"
#include "plot/CPlotController.h"
#include "plot/CPlotRenderer.h"
#include "theme/CUiTheme.h"

using YSide = CPlotData::YSide;
using Kind = CPlotAxis::Kind;
using Activities = CPlotSetup::Activities;

namespace {
/** Size of the line in a value's colour, logical pixels */
constexpr QSize kLineSize(18, 3);
/** Width of a value's name, average characters */
constexpr qint32 kNameWidth = 30;
}  // namespace

CPlotSetupDialog::CPlotSetupDialog(const CGisItemTrk& trk, const CPlotSetup& newSetup, QWidget* parent)
    : QDialog(parent), setup(newSetup), choices(CPlotController::choices(trk)) {
  setupUi(this);

  // a value the track has no more has no row and must not take an axis
  setup.values.removeIf([this](const CPlotSetup::value_t& value) {
    return std::none_of(choices.cbegin(), choices.cend(),
                        [&value](const CPlotSetup::choice_t& choice) { return choice.key == value.key; });
  });

  layoutValues->addWidget(new QLabel(tr("Value"), this), 0, 0);
  layoutValues->addWidget(new QLabel(tr("Axis"), this), 0, 1);
  layoutValues->addWidget(new QLabel(tr("Filled"), this), 0, 2);
  for (const CPlotSetup::choice_t& choice : choices) {
    addRow(choice);
  }
  const qint32 n = layoutValues->rowCount();
  radioNoFill = new QRadioButton(this);
  radioNoFill->setObjectName("radioNoFill");
  radioNoFill->setToolTip(tr("All values are lines."));
  radioNoFill->setAutoExclusive(false);
  labelNoFill = new QLabel(tr("None"), this);
  layoutValues->addWidget(radioNoFill, n, 2, Qt::AlignCenter);
  // beside its button: it is a choice of the filled column, not a value
  layoutValues->addWidget(labelNoFill, n, 3, 1, 2);
  connect(radioNoFill, &QRadioButton::clicked, this, [this]() {
    setup.isFilled = false;
    applyChange();
  });
  layoutValues->setRowStretch(layoutValues->rowCount(), 1);

  // a graph over time keeps its axis on a track without times
  radioTime->setEnabled(trk.getTimeStart().isValid() || (setup.xKind == Kind::eTime));

  connect(radioTime, &QRadioButton::toggled, this, [this](bool on) {
    setup.setXKind(on ? Kind::eTime : Kind::eLinear, choices);
    applyChange();
  });
  // in the order of CPlotSetup::Activities
  comboActivities->addItems({tr("None"), tr("Line on the x axis"), tr("Fill")});
  connect(comboActivities, &QComboBox::currentIndexChanged, this, [this]() {
    setup.activities = Activities(comboActivities->currentIndex());
    applyChange();
  });

  updateUi();
}

void CPlotSetupDialog::addRow(const CPlotSetup::choice_t& choice) {
  row_t row;
  row.choice = choice;
  row.check = new QCheckBox(this);
  // an unknown extension has a long key for its name, it would push the other columns out of the view
  const QFontMetrics fm(row.check->font());
  const QString& name = fm.elidedText(choice.name, Qt::ElideMiddle, kNameWidth * fm.averageCharWidth());
  row.check->setText(choice.isAvailable ? name : tr("%1 (no data)").arg(name));
  row.check->setObjectName("check_" + choice.key);
  row.comboSide = new QComboBox(this);
  row.comboSide->setObjectName("comboSide_" + choice.key);
  row.comboSide->addItem(tr("Left"), QVariant::fromValue(YSide::eLeft));
  row.comboSide->addItem(tr("Right"), QVariant::fromValue(YSide::eRight));
  row.comboSide->setPlaceholderText("-");
  // the wheel scrolls the list
  row.comboSide->installEventFilter(this);
  row.radioFilled = new QRadioButton(this);
  row.radioFilled->setObjectName("radioFilled_" + choice.key);
  row.radioFilled->setToolTip(tr("The filled value is drawn behind the others, which are lines."));
  // updateUi() keeps one checked, or none without a value
  row.radioFilled->setAutoExclusive(false);
  row.buttonColor = new QToolButton(this);
  row.buttonColor->setObjectName("buttonColor_" + choice.key);
  row.buttonColor->setAutoRaise(true);
  row.buttonColor->setIconSize(kLineSize);
  row.buttonColor->setPopupMode(QToolButton::InstantPopup);
  row.buttonColor->setToolTip(tr("The colour of the line"));
  row.buttonColor->setMenu(colorMenu(choice.key));
  row.labelUnit = new QLabel(choice.unit, this);

  const QString& key = choice.key;
  connect(row.check, &QCheckBox::toggled, this, [this, key](bool on) {
    if (on) {
      setup.addValue(key, choices);
    } else {
      setup.removeValue(key);
    }
    applyChange();
  });
  connect(row.comboSide, &QComboBox::activated, this, [this, key, combo = row.comboSide]() {
    setup.setSide(key, combo->currentData().value<YSide>(), choices);
    applyChange();
  });

  connect(row.radioFilled, &QRadioButton::clicked, this, [this, key]() {
    setup.isFilled = true;
    setup.setFilledValue(key, choices);
    applyChange();
  });

  const qint32 n = layoutValues->rowCount();
  layoutValues->addWidget(row.check, n, 0);
  layoutValues->addWidget(row.comboSide, n, 1);
  layoutValues->addWidget(row.radioFilled, n, 2, Qt::AlignCenter);
  layoutValues->addWidget(row.buttonColor, n, 3);
  layoutValues->addWidget(row.labelUnit, n, 4);
  rows << row;
}

QIcon CPlotSetupDialog::colorSwatch(qint32 colorIdx) const {
  QPixmap pixmap(kLineSize);
  pixmap.fill(CPlotRenderer::seriesColor(colorIdx, palette()));
  return QIcon(pixmap);
}

QMenu* CPlotSetupDialog::colorMenu(const QString& key) {
  // in the order of the series colours
  const QStringList names = {tr("Blue"),   tr("Red"),  tr("Yellow"), tr("Green"),
                             tr("Purple"), tr("Cyan"), tr("Orange"), tr("Grey")};
  Q_ASSERT(names.size() == CPlotData::kColorCount);
  QMenu* menu = new QMenu(this);
  menu->addAction(tr("By its place in the graph"))->setData(-1);
  menu->addSeparator();
  for (qint32 colorIdx = 0; colorIdx < names.size(); colorIdx++) {
    menu->addAction(names[colorIdx])->setData(colorIdx);
  }
  // the swatches follow the colour scheme
  connect(menu, &QMenu::aboutToShow, this, [this, menu]() {
    const QList<QAction*>& entries = menu->actions();
    for (QAction* action : entries) {
      if (const qint32 colorIdx = action->data().toInt(); action->data().isValid() && colorIdx >= 0) {
        action->setIcon(colorSwatch(colorIdx));
      }
    }
  });
  connect(menu, &QMenu::triggered, this, [this, key](QAction* action) {
    setup.setColorIdx(key, action->data().toInt());
    applyChange();
  });
  return menu;
}

void CPlotSetupDialog::applyChange() {
  updateUi();
  emit sigChanged(setup);
}

void CPlotSetupDialog::updateUi() {
  const QSignalBlocker blockTime(radioTime);
  const QSignalBlocker blockActivities(comboActivities);
  radioDistance->setChecked(setup.xKind == Kind::eLinear);
  radioTime->setChecked(setup.xKind == Kind::eTime);
  comboActivities->setCurrentIndex(qint32(setup.activities));

  // the graph colours the lines it draws in the order of the setup
  QStringList keysLine;
  for (const CPlotSetup::value_t& value : std::as_const(setup.values)) {
    keysLine << value.key;
  }
  for (const CPlotSetup::choice_t& choice : choices) {
    if (!choice.isAvailable) {
      keysLine.removeOne(choice.key);
    }
  }

  for (const row_t& row : std::as_const(rows)) {
    const auto it = std::find_if(setup.values.cbegin(), setup.values.cend(),
                                 [&row](const CPlotSetup::value_t& value) { return value.key == row.choice.key; });
    const bool isShown = it != setup.values.cend();
    const bool isWrongAxis = row.choice.isTimeOnly && (setup.xKind != Kind::eTime);
    const bool canAdd = !isWrongAxis && setup.sideFor(row.choice, choices).has_value();

    const QSignalBlocker blockCheck(row.check);
    row.check->setChecked(isShown);
    row.check->setEnabled(isShown || canAdd);
    row.check->setToolTip(isWrongAxis ? tr("This value works over time only.") : row.choice.name);

    row.comboSide->setEnabled(isShown);
    row.comboSide->setCurrentIndex(isShown ? row.comboSide->findData(QVariant::fromValue(it->side)) : -1);

    const qsizetype idxLine = keysLine.indexOf(row.choice.key);
    // a value without data is not drawn, the next one is filled
    row.radioFilled->setEnabled(idxLine >= 0);
    row.radioFilled->setChecked(setup.isFilled && (idxLine == 0));

    const qint32 colorIdx = isShown ? it->colorIdx : -1;
    row.buttonColor->setEnabled(idxLine >= 0);
    row.buttonColor->setIcon(idxLine >= 0 ? colorSwatch(colorIdx >= 0 ? colorIdx : idxLine) : QIcon());
    row.labelUnit->setEnabled(isShown);
  }

  radioNoFill->setEnabled(!keysLine.isEmpty());
  labelNoFill->setEnabled(!keysLine.isEmpty());
  radioNoFill->setChecked(!setup.isFilled);

  buttonBox->button(QDialogButtonBox::Ok)->setEnabled(!setup.values.isEmpty());
}

bool CPlotSetupDialog::eventFilter(QObject* obj, QEvent* e) {
  if (e->type() == QEvent::Wheel) {
    // ignored, it goes on to the scroll area
    e->ignore();
    return true;
  }
  return QDialog::eventFilter(obj, e);
}

void CPlotSetupDialog::changeEvent(QEvent* e) {
  QDialog::changeEvent(e);
  if (CUiTheme::isPaletteChange(e)) {
    updateUi();
  }
}

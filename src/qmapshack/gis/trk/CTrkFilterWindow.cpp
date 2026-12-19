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

#include "gis/trk/CTrkFilterWindow.h"

#include <QtWidgets>

#include "gis/trk/CGisItemTrk.h"
#include "gis/trk/filter/CFilterChangeStartPoint.h"
#include "gis/trk/filter/CFilterDelete.h"
#include "gis/trk/filter/CFilterDeleteExtension.h"
#include "gis/trk/filter/CFilterDouglasPeuker.h"
#include "gis/trk/filter/CFilterInterpolateElevation.h"
#include "gis/trk/filter/CFilterInvalid.h"
#include "gis/trk/filter/CFilterLoopsCut.h"
#include "gis/trk/filter/CFilterMedian.h"
#include "gis/trk/filter/CFilterNewDate.h"
#include "gis/trk/filter/CFilterObscureDate.h"
#include "gis/trk/filter/CFilterOffsetElevation.h"
#include "gis/trk/filter/CFilterReplaceElevation.h"
#include "gis/trk/filter/CFilterReset.h"
#include "gis/trk/filter/CFilterSpeed.h"
#include "gis/trk/filter/CFilterSplitSegment.h"
#include "gis/trk/filter/CFilterSplitTrack.h"
#include "gis/trk/filter/CFilterSubPt2Pt.h"
#include "gis/trk/filter/CFilterTerrainSlope.h"
#include "gis/trk/filter/CFilterZeroSpeedDriftCleaner.h"
#include "theme/CUiTheme.h"

/** @brief Add a group header to the filter selection: it names the group and cannot be selected. */
static void addFilterGroup(QComboBox* combo, const QString& text) {
  combo->addItem(text);
  QStandardItem* item = qobject_cast<QStandardItemModel*>(combo->model())->item(combo->count() - 1);
  item->setFlags(Qt::NoItemFlags);
  QFont font = item->font();
  font.setBold(true);
  item->setFont(font);
}

/** @brief Draw the group headers in the text colour, not greyed out like a filter that cannot be used. */
static void colorFilterGroups(QComboBox* combo) {
  // The popup draws with the menu palette; the combo's own palette may not have followed a scheme switch yet.
  const QBrush text = QApplication::palette("QMenu").brush(QPalette::Active, QPalette::WindowText);
  QStandardItemModel* model = qobject_cast<QStandardItemModel*>(combo->model());
  for (qint32 i = 0; i < model->rowCount(); i++) {
    QStandardItem* item = model->item(i);
    if (item->flags() == Qt::NoItemFlags) {
      item->setForeground(text);
    }
  }
}

/** @brief Add a filter to the selection; the entry stores the index of the filter's page in the layout. */
template <typename filter>
static filter* addFilter(QComboBox* combo, QLayout* layout, CGisItemTrk& trk, const QString& name,
                         const QString& icon) {
  filter* page = new filter(trk, layout->parentWidget());
  layout->addWidget(page);
  combo->addItem(QIcon(icon), name, layout->count() - 1);
  return page;
}

CTrkFilterWindow::CTrkFilterWindow(CGisItemTrk& trk, QWidget* parent) : QWidget(parent, Qt::Tool), trk(trk) {
  setupUi(this);

  addFilterGroup(comboFilter, tr("Reduce visible track points"));
  addFilter<CFilterDouglasPeuker>(comboFilter, layoutFilter, trk, tr("Hide Points (Douglas Peuker)"),
                                  "://icons/PointHide.svgt");
  addFilter<CFilterZeroSpeedDriftCleaner>(comboFilter, layoutFilter, trk, tr("Hide Zero Speed Drift"),
                                          "://icons/FilterZeroSpeedDriftCleaner.svgt");
  addFilter<CFilterInvalid>(comboFilter, layoutFilter, trk, tr("Hide Invalid Points"), "://icons/PointHide.svgt");
  addFilter<CFilterReset>(comboFilter, layoutFilter, trk, tr("Reset Hidden Track Points"), "://icons/PointHide.svgt");
  addFilter<CFilterDelete>(comboFilter, layoutFilter, trk, tr("Remove Track Points"), "://icons/PointHide.svgt");

  addFilterGroup(comboFilter, tr("Change elevation of track points"));
  addFilter<CFilterMedian>(comboFilter, layoutFilter, trk, tr("Smooth Profile (Median Method)"),
                           "://icons/SetEle.svgt");
  addFilter<CFilterInterpolateElevation>(comboFilter, layoutFilter, trk, tr("Interpolate Elevation Data"),
                                         "://icons/SetEle.svgt");
  filterReplaceElevation = addFilter<CFilterReplaceElevation>(comboFilter, layoutFilter, trk,
                                                              tr("Replace Elevation Data"), "://icons/SetEle.svgt");
  addFilter<CFilterOffsetElevation>(comboFilter, layoutFilter, trk, tr("Offset Elevation"), "://icons/SetEle.svgt");

  addFilterGroup(comboFilter, tr("Change timestamp of track points"));
  addFilter<CFilterNewDate>(comboFilter, layoutFilter, trk, tr("Change Time"), "://icons/Time.svgt");
  addFilter<CFilterObscureDate>(comboFilter, layoutFilter, trk, tr("Obscure Timestamps"), "://icons/Time.svgt");
  filterSpeed = addFilter<CFilterSpeed>(comboFilter, layoutFilter, trk, tr("Change Speed"), "://icons/Time.svgt");

  addFilterGroup(comboFilter, tr("Miscellaneous"));
  filterDeleteExtension =
      addFilter<CFilterDeleteExtension>(comboFilter, layoutFilter, trk, tr("Remove Extension from all Track Points"),
                                        "://icons/FilterModifyExtension.svgt");
  addFilter<CFilterSplitSegment>(comboFilter, layoutFilter, trk, tr("Split Segments into Tracks"),
                                 "://icons/TrkCut.svgt");
  addFilter<CFilterSubPt2Pt>(comboFilter, layoutFilter, trk, tr("Convert track subpoints to points"),
                             "://icons/FilterSubPt2Pt.svgt");
  addFilter<CFilterTerrainSlope>(comboFilter, layoutFilter, trk, tr("Calculate Terrain Slope"),
                                 "://icons/CSrcSlope.svgt");
  filterChangeStartPoint = addFilter<CFilterChangeStartPoint>(comboFilter, layoutFilter, trk, tr("Change Start Point"),
                                                              "://icons/FilterChangeStartPoint.svgt");
  addFilter<CFilterLoopsCut>(comboFilter, layoutFilter, trk, tr("Cut Loops"), "://icons/FilterLoopsCut.svgt");
  addFilter<CFilterSplitTrack>(comboFilter, layoutFilter, trk, tr("Split Track"), "://icons/FilterSplitTrack.svgt");

  colorFilterGroups(comboFilter);

  connect(comboFilter, &QComboBox::currentIndexChanged, this, &CTrkFilterWindow::slotFilterSelected);
  // Entry 0 is the first group's header.
  comboFilter->setCurrentIndex(1);
}

void CTrkFilterWindow::changeEvent(QEvent* e) {
  QWidget::changeEvent(e);
  if (CUiTheme::isPaletteChange(e)) {
    colorFilterGroups(comboFilter);
  }
}

void CTrkFilterWindow::updateData() {
  setWindowTitle(tr("Filter: %1").arg(trk.getName()));
  filterDeleteExtension->updateUi();
  filterReplaceElevation->updateUi();
  filterSpeed->updateUi();
  filterChangeStartPoint->updateUi();
}

void CTrkFilterWindow::slotFilterSelected(int index) {
  const int page = comboFilter->itemData(index).toInt();
  // Not a QStackedWidget: its height for a width is the largest of all pages. A layout skips hidden widgets.
  for (int i = 0; i < layoutFilter->count(); i++) {
    layoutFilter->itemAt(i)->widget()->setVisible(i == page);
  }
}

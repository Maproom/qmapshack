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

#ifndef CDETAILSPRJ_H
#define CDETAILSPRJ_H

#include <QWidget>

#include "gis/trk/CGisItemTrk.h"
#include "ui_IDetailsPrj.h"

class CDetailsPrj;
class CDiaryTiles;
class IGisProject;
class CGisItemTrk;
class QTimer;

class CDetailsPrj : public QWidget, public INotifyTrk, private Ui::IDetailsPrj {
  Q_OBJECT
 public:
  CDetailsPrj(IGisProject& prj, QWidget* parent);
  virtual ~CDetailsPrj();

  void updateData() override;
  void setMouseFocus(const CTrackData::trkpt_t* pt) override {}
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override {}
  void setMouseClickFocus(const CTrackData::trkpt_t* pt) override {}

 protected:
  void changeEvent(QEvent* e) override;
  void hideEvent(QHideEvent* e) override;

 private slots:
  void slotLinkActivated(const QUrl& url);
  void slotPrint();
  void slotReadOnly(bool on);
  void slotPartsChanged();
  void slotSetupGui();

 private:
  /** @param what  the path of the link: name, keywords, description or links */
  void editProject(const QString& what);
  /** @param what  the path of the link: description, comment, links or edit for all details */
  void editItem(IGisItem& item, const QString& what);

  /** @brief A part of the page and the checkable widget that switches it */
  struct part_t {
    QString id;
    QWidget* widget;
  };

  /** @brief Waypoints are only found along the tracks with the correlation */
  void askForCorrelation();

  IGisProject& prj;
  CDiaryTiles* tiles;

  QList<part_t> parts;

  QTimer* timerUpdateTime;

  // the items on the page: all, some or none open
  Qt::CheckState expanded = Qt::Unchecked;
};

#endif  // CDETAILSPRJ_H

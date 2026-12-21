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
#include "plot/CPlotSetup.h"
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

  /** @brief A named selection of parts */
  struct setup_t {
    /// stored in the project
    qint32 id;
    QString name;
    QString parts;
  };

  /** @return the built-in setups with their changes, then the user's */
  static QList<setup_t> allSetups();
  /** @return the id of the setup stored in the project; the setup can have been deleted */
  static qint32 setupIdOf(const IGisProject& prj);
  /** @brief Show the setup with this id and store it in the project */
  void selectSetup(qint32 id);

  void updateData() override;
  void setMouseFocus(const CTrackData::trkpt_t* pt) override {}
  void setMouseRangeFocus(const CTrackData::trkpt_t* pt1, const CTrackData::trkpt_t* pt2) override {}
  void setMouseClickFocus(const CTrackData::trkpt_t* pt) override {}

 protected:
  void changeEvent(QEvent* e) override;
  void hideEvent(QHideEvent* e) override;
  void showEvent(QShowEvent* e) override;
  void resizeEvent(QResizeEvent* e) override;

 private slots:
  void slotLinkActivated(const QUrl& url);
  void slotPrint();
  void slotSavePdf();
  void slotReadOnly(bool on);
  void slotPartsChanged();
  void slotSelectSetup(int idx);
  void slotSaveSetup();
  void slotSaveSetupAs();
  void slotRenameSetup();
  void slotDeleteSetup();
  void slotResetSetup();
  void slotSetupGui();

 private:
  /** @brief Draw the maps for paper and print the page, see CDiaryView::printPage() */
  void print(const QSharedPointer<QPrinter>& printer, bool isPageless);
  /** @param what  the path of the link: name, keywords, description or links */
  void editProject(const QString& what);
  /** @param what  the path of the link: description, comment, links or edit for all details */
  void editItem(IGisItem& item, const QString& what);

  /** @brief A part of the page and the checkable widget that switches it */
  struct part_t {
    QString id;
    QWidget* widget;
  };

  /** @brief The built-in setups with their default parts */
  static QList<setup_t> fixedSetups();
  static QList<setup_t> loadUserSetups();
  static void saveUserSetups(const QList<setup_t>& setups);
  /** @brief The id is a checksum of the name */
  static setup_t userSetup(const QString& name, const QString& parts);

  /** @brief Place the groups of the contents in one row, or in two if the page is narrow */
  void arrangeContents();
  /** @brief Save a new or changed setup and select it */
  void saveSetup(const setup_t& setup);
  /** @brief Fill the combo box and select the setup with the id */
  void fillSetupCombo(qint32 id);
  /** @brief Mark the selected setup if the selection of parts differs */
  void markSetup();
  const setup_t& currentSetup() const { return setups[comboSetup->currentIndex()]; }
  bool isUserSetup() const;
  /** @brief True if the switches differ from the selected setup */
  bool isSetupChanged() const;
  void storeSetup();
  /** @return an empty string if cancelled or if a fixed setup has the name */
  QString askSetupName(const QString& title);
  QString selectedParts() const;
  void selectParts(const QString& ids);
  /** @return how the profile of a track shows the activities with the parts @p ids; Fill without an id */
  static CPlotSetup::Activities profileActivities(const QStringList& ids);
  /** @brief Waypoints are only found along the tracks with the correlation */
  void askForCorrelation();

  IGisProject& prj;
  CDiaryTiles* tiles;

  QList<part_t> parts;
  // in the order of the combo box
  QList<setup_t> setups;

  QTimer* timerUpdateTime;

  // the items on the page: all, some or none open
  Qt::CheckState expanded = Qt::Unchecked;
};

#endif  // CDETAILSPRJ_H

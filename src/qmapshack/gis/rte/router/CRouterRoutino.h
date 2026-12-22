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

#ifndef CROUTERROUTINO_H
#define CROUTERROUTINO_H

#include <routino.h>

#include <QPoint>

#include "gis/rte/router/IRouter.h"
#include "helpers/CFolderWatcher.h"
#include "ui_IRouterRoutino.h"

class CProgressDialog;

class CRouterRoutino : public IRouter, private Ui::IRouterRoutino {
  Q_OBJECT
 public:
  CRouterRoutino(QWidget* parent);
  static CRouterRoutino& self() { return *pSelf; }

  void calcRoute(const IGisItem::key_t& key) override;
  int calcRoute(const QPointF& p1, const QPointF& p2, QPolygonF& coords, qreal* costs, QVector<qint32>* eles) override;

  bool hasFastRouting() override;

  QString getOptions() override;

  static QPointer<CProgressDialog> progress;

  void setupPath(const QString& path);
  const QStringList& getPaths() const { return dbPaths; }
  /** @brief Register these paths only, and rebuild the database list from them */
  void setPaths(const QStringList& paths);

  /** @brief Rebuild the database list from the registered paths, as after adding or removing a database */
  void reloadDatabases();

 private slots:
  void slotSetupPaths();

 private:
  virtual ~CRouterRoutino();
  void buildDatabaseList();
  void freeDatabaseList();
  int loadProfiles(const QString& profilesPath);
  void updateHelpText();
  QString xlateRoutinoError(int err);
  static CRouterRoutino* pSelf;

  QStringList dbPaths;
  QString currentProfilesPath;
  CFolderWatcher folderWatcher{QStringList{"*.mem"}};

  QMutex mutex;
};

#endif  // CROUTERROUTINO_H

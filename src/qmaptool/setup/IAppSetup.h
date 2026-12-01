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

#ifndef IAPPSETUP_H
#define IAPPSETUP_H

#include <QApplication>
#include <QtCore>

#include "CAppOpts.h"

class IAppSetup : public QObject {
  Q_OBJECT
 public:
  static IAppSetup& self();
  static IAppSetup& createInstance(QObject* parent);

  virtual ~IAppSetup();

  virtual void initQMapTool() = 0;
  void initLogHandler();
  void processArguments();

  /**
     @brief Export a `--locale` option to the environment

     Desktop integrations translate their own contributions to the GUI - on KDE the standard button
     labels - through catalogs they pick by `LANGUAGE`, and they load them while the platform plugin
     comes up, inside the `QApplication` constructor. So this has to run before it, from `main()`, or
     `--locale` leaves those strings in the desktop's language.

     @param argc the argument count as passed to `main()`
     @param argv the argument list as passed to `main()`
   */
  static void exportLocaleEnv(int argc, char** argv);

  /**
     @brief Export the platform's preferred Qt style to the environment

     Sets `QT_STYLE_OVERRIDE` to `defaultStyle()` unless the user already set it. Qt ranks a `-style`
     argument above the variable, so an explicit choice still wins. This has to run before
     `QApplication` is created, which is when Qt picks the style.
   */
  void exportStyleEnv();

  virtual QString defaultCachePath() = 0;
  virtual QString userDataPath(QString subdir = 0) = 0;
  virtual QString logDir() = 0;
  virtual QString findExecutable(const QString& name) = 0;
  virtual QString helpFile() = 0;
  virtual bool setLock() = 0;

  QString getGdaladdo() const {
    return QFile::exists(pathGdaladdoOverride) ? pathGdaladdoOverride : QFile::exists(pathGdaladdo) ? pathGdaladdo : "";
  }

  QString getGdaltranslate() const {
    return QFile::exists(pathGdaltranslateOverride) ? pathGdaltranslateOverride
           : QFile::exists(pathGdaltranslate)       ? pathGdaltranslate
                                                    : "";
  }

  QString getGdalwarp() const {
    return QFile::exists(pathGdalwarpOverride) ? pathGdalwarpOverride : QFile::exists(pathGdalwarp) ? pathGdalwarp : "";
  }

  QString getGdalbuildvrt() const {
    return QFile::exists(pathGdalbuildvrtOverride) ? pathGdalbuildvrtOverride
           : QFile::exists(pathGdalbuildvrt)       ? pathGdalbuildvrt
                                                   : "";
  }

  QString getQmtrgb2pct() const {
    return QFile::exists(pathQmtrgb2pctOverride) ? pathQmtrgb2pctOverride
           : QFile::exists(pathQmtrgb2pct)       ? pathQmtrgb2pct
                                                 : "";
  }

  QString getQmtmap2jnx() const {
    return QFile::exists(pathQmtmap2jnxOverride) ? pathQmtmap2jnxOverride
           : QFile::exists(pathQmtmap2jnx)       ? pathQmtmap2jnx
                                                 : "";
  }

  QString getQmtmap2img() const {
    return QFile::exists(pathQmtmap2imgOverride) ? pathQmtmap2imgOverride
           : QFile::exists(pathQmtmap2img)       ? pathQmtmap2img
                                                 : "";
  }

  void setGdaladdoOverride(const QString& path) {
    pathGdaladdoOverride = path;
    emit sigSetupChanged();
  }

  void setGdaltranslateOverride(const QString& path) {
    pathGdaltranslateOverride = path;
    emit sigSetupChanged();
  }

  void setGdalwarpOverride(const QString& path) {
    pathGdalwarpOverride = path;
    emit sigSetupChanged();
  }

  void setGdalbuildvrtOverride(const QString& path) {
    pathGdalbuildvrtOverride = path;
    emit sigSetupChanged();
  }

  void setQmtrgb2pctOverride(const QString& path) {
    pathQmtrgb2pctOverride = path;
    emit sigSetupChanged();
  }

  void setQmtmap2jnxOverride(const QString& path) {
    pathQmtmap2jnxOverride = path;
    emit sigSetupChanged();
  }

  void setQmtmap2imgOverride(const QString& path) {
    pathQmtmap2imgOverride = path;
    emit sigSetupChanged();
  }

  void resetGdaladdoOverride() {
    pathGdaladdoOverride.clear();
    emit sigSetupChanged();
  }

  void resetGdaltranslateOverride() {
    pathGdaltranslateOverride.clear();
    emit sigSetupChanged();
  }

  void resetGdalwarpOverride() {
    pathGdalwarpOverride.clear();
    emit sigSetupChanged();
  }

  void resetGdalbuildvrtOverride() {
    pathGdalbuildvrtOverride.clear();
    emit sigSetupChanged();
  }

  void resetQmtrgb2pctOverride() {
    pathQmtrgb2pctOverride.clear();
    emit sigSetupChanged();
  }

  void resetQmtmap2jnxOverride() {
    pathQmtmap2jnxOverride.clear();
    emit sigSetupChanged();
  }

  void resetQmtmap2imgOverride() {
    pathQmtmap2imgOverride.clear();
    emit sigSetupChanged();
  }

  bool isGdaladdoOverride() const { return !pathGdaladdoOverride.isEmpty(); }

  bool isGdaltranslateOverride() const { return !pathGdaltranslateOverride.isEmpty(); }

  bool isGdalwarpOverride() const { return !pathGdalwarpOverride.isEmpty(); }

  bool isGdalbuildvrtOverride() const { return !pathGdalbuildvrtOverride.isEmpty(); }

  bool isQmtrgb2pctOverride() const { return !pathQmtrgb2pctOverride.isEmpty(); }

  bool isQmtmap2jnxOverride() const { return !pathQmtmap2jnxOverride.isEmpty(); }

  bool isQmtmap2imgOverride() const { return !pathQmtmap2imgOverride.isEmpty(); }

 signals:
  void sigSetupChanged();

 protected:
  /**
     @brief The Qt style this platform prefers over Qt's default

     @return the style name, or an empty string to keep Qt's choice
   */
  virtual QString defaultStyle() { return {}; }

  static IAppSetup* pSelf;

  IAppSetup(QObject* parent) : QObject(parent) { pSelf = this; }

  void prepareGdal(QString gdalDataDir, QString gdalPluginsDir, QString projDataDir);
  /**
     @brief Install the Qt and application translators for the effective locale

     The application catalog decides: without one for the locale Qt's catalog is not loaded either.
     The application catalog comes from @p appPath; with an explicit `--locale`, else from the catalogs
     compiled in under `:/locale`.

     @param appPath the directory holding the application's `.qm` files
     @param appPrefix the application catalog prefix including the trailing underscore
     @param qtPath the directory holding Qt's `.qm` files
   */
  void prepareTranslators(const QString& appPath, const QString& appPrefix, const QString& qtPath);
  void prepareToolPaths();

  QString path(QString path, QString subdir, bool mkdir, QString debugName);

  QString pathGdaladdo;
  QString pathGdaltranslate;
  QString pathGdalwarp;
  QString pathGdalbuildvrt;
  QString pathQmtrgb2pct;
  QString pathQmtmap2jnx;
  QString pathQmtmap2img;

  QString pathGdaladdoOverride;
  QString pathGdaltranslateOverride;
  QString pathGdalwarpOverride;
  QString pathGdalbuildvrtOverride;
  QString pathQmtrgb2pctOverride;
  QString pathQmtmap2jnxOverride;
  QString pathQmtmap2imgOverride;
};

#endif  // IAPPSETUP_H

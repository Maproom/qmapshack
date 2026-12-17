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

#ifndef CTRKSCENARIOSTORE_H
#define CTRKSCENARIOSTORE_H

#include <QList>
#include <QObject>
#include <QString>
#include <optional>

#include "gis/trk/CTrkScenario.h"

/**
   @brief The scenarios of the track details, shared by all of them

   "Standard" is built in; the user can change and reset it. All others are the user's own. Each is a file in folder()
   with the name of the scenario, a changed "Standard" too. The id is in the file.
 */
class CTrkScenarioStore : public QObject {
  Q_OBJECT
 public:
  struct entry_t {
    QString id; /**< stored in the tracks, stays when the scenario is renamed */
    QString name;
    CTrkScenario scenario;
    QString fileName = {}; /**< in folder() */
  };

  /** The id of the built-in scenario */
  static constexpr QLatin1StringView kStandard{"standard"};
  /** The folder for scenarios in the main path */
  static constexpr QLatin1StringView kFolder{"Scenarios"};

  static CTrkScenarioStore& self();
  CTrkScenarioStore();

  /** @return where the user's scenarios are; empty if there is neither a folder set nor a main path */
  static QString folder();
  /** @brief Use this folder instead of the one in the main path, and read the scenarios in it */
  void setFolder(const QString& path);
  /** @brief Read all scenarios again */
  void reload();

  /** @return "Standard", then the user's scenarios sorted by name */
  const QList<entry_t>& list() const { return entries; }
  /** @return the scenario with this id, "Standard" if there is none; valid until the next change */
  const entry_t& get(const QString& id) const;
  /** @return the id of the scenario with this name in upper or lower case, empty if there is none */
  QString idOf(const QString& name) const;
  /** @return true if the folder has a file of this scenario */
  bool hasFile(const QString& id) const;
  /** @return true if the user saved a change of "Standard" */
  bool isStandardChanged() const;

  // all return false or an empty id if nothing was changed: without a folder(), or as the file cannot be written

  /** @brief Replace the stored scenario with this id */
  bool save(const QString& id, const CTrkScenario& scenario);
  /** @return the id of the new scenario; empty, too, if the name is empty or exists already */
  QString saveAs(const QString& name, const CTrkScenario& scenario);
  /** @brief Rename one of the user's scenarios; not to a name that is empty or exists already */
  bool rename(const QString& id, const QString& name);
  /** @brief Delete one of the user's scenarios */
  bool remove(const QString& id);
  /** @brief Make "Standard" the built-in one again */
  bool resetStandard();
  /** @brief Take @p scenario as the built-in "Standard" from now on: the self test's cases need cells that stay */
  void setBuiltInStandard(const CTrkScenario& scenario);

 signals:
  /** a scenario was saved, renamed or deleted, or all were read again */
  void sigChanged();

 private:
  CTrkScenario builtInStandard() const;
  /** @return the complete path of the file, empty without a folder() */
  static QString pathOf(const QString& file);
  /**
     @return a name for the file of the scenario @p name that works on every system and is not in use

     @param current  the present file of this scenario, empty for a new one
   */
  static QString unusedFileName(const QString& name, const QString& current);
  static bool write(const entry_t& entry);

  /** @return the index in entries, -1 if there is none */
  qsizetype indexOf(const QString& id) const;
  /** @brief Write the entry and take it over in place of the one with its id, or as a new one */
  bool store(const entry_t& entry);
  void sort();

  QList<entry_t> entries;              /**< the first one is "Standard" */
  std::optional<CTrkScenario> builtIn; /**< in place of the resource, see setBuiltInStandard() */
};

#endif  // CTRKSCENARIOSTORE_H

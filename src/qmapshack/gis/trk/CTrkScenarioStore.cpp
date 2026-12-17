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

#include "gis/trk/CTrkScenarioStore.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>
#include <optional>

#include "helpers/CSettings.h"

namespace {
constexpr QLatin1StringView kKeyFolder{"Paths/scenarios"};
constexpr QLatin1StringView kKeyHomePath{"Paths/homePath"};
constexpr QLatin1StringView kKeyId{"id"};
constexpr QLatin1StringView kKeyName{"name"};
constexpr QLatin1StringView kKeyScenario{"scenario"};
constexpr QLatin1StringView kSuffix{".json"};
constexpr QLatin1StringView kFileStandard{"standard.json"};
// a file name can have 255 bytes, a character up to 3 of them; the rest is for " (2).json"
constexpr qsizetype kMaxFileChars = 60;

QJsonObject readFile(const QString& filename) {
  QFile file(filename);
  return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

/** @return the name with nothing in it that Windows, the strictest system, does not allow for a file */
QString toFileName(const QString& name) {
  static const QRegularExpression unsafe(R"([<>:"/\\|?*\x00-\x1f\x7f])");
  static const QRegularExpression reserved(R"(^(CON|PRN|AUX|NUL|COM\d|LPT\d)(\..*)?$)",
                                           QRegularExpression::CaseInsensitiveOption);
  QString file = name.normalized(QString::NormalizationForm_C);
  file.replace(unsafe, "_").truncate(kMaxFileChars);
  if (!file.isEmpty() && file.back().isHighSurrogate()) {
    file.chop(1);
  }
  // a dot in front hides the file
  return (file.startsWith('.') || reserved.match(file).hasMatch()) ? "_" + file : file;
}
}  // namespace

CTrkScenarioStore::CTrkScenarioStore() { reload(); }

CTrkScenarioStore& CTrkScenarioStore::self() {
  static CTrkScenarioStore* instance = new CTrkScenarioStore();
  return *instance;
}

QString CTrkScenarioStore::folder() {
  SETTINGS;
  const QString& path = cfg.value(kKeyFolder).toString();
  if (!path.isEmpty()) {
    return path;
  }
  const QString& homePath = cfg.value(kKeyHomePath).toString();
  return homePath.isEmpty() ? QString() : QDir(homePath).absoluteFilePath(kFolder);
}

void CTrkScenarioStore::setFolder(const QString& path) {
  SETTINGS;
  cfg.setValue(kKeyFolder, path);
  reload();
}

void CTrkScenarioStore::reload() {
  entries = {{kStandard, tr("Standard"), builtInStandard(), kFileStandard}};

  const QString& path = folder();
  const QFileInfoList& files =
      path.isEmpty() ? QFileInfoList() : QDir(path).entryInfoList({"*" + kSuffix}, QDir::Files);
  for (const QFileInfo& file : files) {
    const bool isStandard = file.fileName() == kFileStandard;
    const QJsonObject& root = readFile(file.absoluteFilePath());
    const QString& id = root[kKeyId].toString(file.completeBaseName());
    const QString& name = root[kKeyName].toString().trimmed();
    const std::optional<CTrkScenario>& scenario = CTrkScenario::fromJson(root[kKeyScenario].toObject());
    if (!scenario || (name.isEmpty() && !isStandard)) {
      qWarning() << "This file is no valid scenario of the track details and is ignored:" << file.absoluteFilePath();
      continue;
    }
    if (isStandard) {
      entries.first().scenario = *scenario;
      continue;
    }
    entry_t entry{id, name, *scenario, file.fileName()};
    const qsizetype idx = indexOf(id);
    if (idx < 0) {
      entries << entry;
      continue;
    }
    // of a file and its copy the one named like the scenario is the original
    if (entry.fileName == toFileName(name) + kSuffix) {
      std::swap(entries[idx], entry);
    }
    qWarning() << "This file is a copy of another scenario of the track details and is ignored:"
               << pathOf(entry.fileName);
  }
  sort();
  emit sigChanged();
}

const CTrkScenarioStore::entry_t& CTrkScenarioStore::get(const QString& id) const {
  return entries[qMax(qsizetype(0), indexOf(id))];
}

QString CTrkScenarioStore::idOf(const QString& name) const {
  const auto it = std::find_if(entries.cbegin(), entries.cend(), [&name](const entry_t& entry) {
    return entry.name.compare(name, Qt::CaseInsensitive) == 0;
  });
  return it == entries.cend() ? QString() : it->id;
}

bool CTrkScenarioStore::hasFile(const QString& id) const {
  const QString& file = pathOf(get(id).fileName);
  return !file.isEmpty() && QFileInfo::exists(file);
}

bool CTrkScenarioStore::isStandardChanged() const { return entries.first().scenario != builtInStandard(); }

bool CTrkScenarioStore::save(const QString& id, const CTrkScenario& scenario) {
  const qsizetype idx = indexOf(id);
  return (idx >= 0) && store({id, entries[idx].name, scenario, entries[idx].fileName});
}

QString CTrkScenarioStore::saveAs(const QString& name, const CTrkScenario& scenario) {
  const QString& newName = name.trimmed();
  if (newName.isEmpty() || !idOf(newName).isEmpty()) {
    return {};
  }
  const entry_t entry{QUuid::createUuid().toString(QUuid::WithoutBraces), newName, scenario,
                      unusedFileName(newName, {})};
  return store(entry) ? entry.id : QString();
}

bool CTrkScenarioStore::rename(const QString& id, const QString& name) {
  const qsizetype idx = indexOf(id);
  const QString& newName = name.trimmed();
  const QString& idSameName = idOf(newName);
  // the first one is "Standard"
  if ((idx < 1) || newName.isEmpty() || (!idSameName.isEmpty() && (idSameName != id))) {
    return false;
  }
  const QString fileBefore = entries[idx].fileName;
  const entry_t entry{id, newName, entries[idx].scenario, unusedFileName(newName, fileBefore)};
  if (entry.fileName == fileBefore) {
    return store(entry);
  }
  // two files with one id must not stay: Windows does not delete a file another program has open
  if (!write(entry)) {
    return false;
  }
  const QString& pathBefore = pathOf(fileBefore);
  if (QFileInfo::exists(pathBefore) && !QFile::remove(pathBefore)) {
    QFile::remove(pathOf(entry.fileName));
    return false;
  }
  entries[idx] = entry;
  sort();
  emit sigChanged();
  return true;
}

bool CTrkScenarioStore::remove(const QString& id) {
  const qsizetype idx = indexOf(id);
  // the first one is "Standard"
  if (idx < 1) {
    return false;
  }
  const QString& file = pathOf(entries[idx].fileName);
  if (QFileInfo::exists(file) && !QFile::remove(file)) {
    return false;
  }
  entries.removeAt(idx);
  emit sigChanged();
  return true;
}

bool CTrkScenarioStore::resetStandard() {
  const QString& file = pathOf(kFileStandard);
  if (QFileInfo::exists(file) && !QFile::remove(file)) {
    return false;
  }
  entries.first().scenario = builtInStandard();
  emit sigChanged();
  return true;
}

void CTrkScenarioStore::setBuiltInStandard(const CTrkScenario& scenario) {
  builtIn = scenario;
  reload();
}

CTrkScenario CTrkScenarioStore::builtInStandard() const {
  if (builtIn) {
    return *builtIn;
  }
  const std::optional<CTrkScenario>& scenario =
      CTrkScenario::fromJson(readFile("://scenarios/standard.json").value(kKeyScenario).toObject());
  Q_ASSERT(scenario);
  return scenario.value_or(CTrkScenario());
}

QString CTrkScenarioStore::pathOf(const QString& file) {
  const QString& path = folder();
  return path.isEmpty() ? QString() : QDir(path).absoluteFilePath(file);
}

QString CTrkScenarioStore::unusedFileName(const QString& name, const QString& current) {
  const QString& path = folder();
  QStringList taken = path.isEmpty() ? QStringList() : QDir(path).entryList(QDir::AllEntries | QDir::Hidden);
  taken.removeAll(current);
  taken << kFileStandard;

  const QString& base = toFileName(name);
  QString file = base + kSuffix;
  // not every system tells upper case from lower case
  for (qint32 n = 2; taken.contains(file, Qt::CaseInsensitive); n++) {
    file = QString("%1 (%2)").arg(base).arg(n) + kSuffix;
  }
  return file.compare(current, Qt::CaseInsensitive) == 0 ? current : file;
}

bool CTrkScenarioStore::write(const entry_t& entry) {
  const QString& name = pathOf(entry.fileName);
  if (name.isEmpty()) {
    return false;
  }
  // not mkpath(): a main path on a disk that is not mounted must not be created
  const QDir dir = QFileInfo(name).absoluteDir();
  if (!dir.exists() && !QDir().mkdir(dir.absolutePath())) {
    return false;
  }
  QSaveFile file(name);
  if (!file.open(QIODevice::WriteOnly)) {
    return false;
  }
  file.write(
      QJsonDocument({{kKeyId, entry.id}, {kKeyName, entry.name}, {kKeyScenario, entry.scenario.toJson()}}).toJson());
  return file.commit();
}

qsizetype CTrkScenarioStore::indexOf(const QString& id) const {
  const auto it =
      std::find_if(entries.cbegin(), entries.cend(), [&id](const entry_t& entry) { return entry.id == id; });
  return it == entries.cend() ? -1 : std::distance(entries.cbegin(), it);
}

bool CTrkScenarioStore::store(const entry_t& entry) {
  if (!write(entry)) {
    return false;
  }
  const qsizetype idx = indexOf(entry.id);
  if (idx < 0) {
    entries << entry;
  } else {
    entries[idx] = entry;
  }
  sort();
  emit sigChanged();
  return true;
}

void CTrkScenarioStore::sort() {
  std::sort(entries.begin() + 1, entries.end(),
            [](const entry_t& e1, const entry_t& e2) { return e1.name.localeAwareCompare(e2.name) < 0; });
}

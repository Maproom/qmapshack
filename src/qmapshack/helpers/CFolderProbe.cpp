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

#include "helpers/CFolderProbe.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QPointer>
#include <QSet>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>

#include "CMainWindow.h"

namespace {
using steady = std::chrono::steady_clock;

constexpr std::chrono::seconds kTimeout{5};
/** A finished test answers again for this long: loading a map list tests each map's folder several times */
constexpr std::chrono::seconds kValid{1};

struct probe_t {
  std::mutex mutex;
  std::condition_variable finished;
  steady::time_point started;
  steady::time_point when; /**< when the test finished */
  bool done = false;
  bool timedOut = false; /**< nobody waits for it: it exceeded kTimeout, or it tests a hung folder again */
  bool isDir = false;
};

struct state_t {
  std::mutex mutex;
  QHash<QString, std::shared_ptr<probe_t>> probes;
  QSet<QString> reported; /**< folders named in a message box this session */
};

state_t& state() {
  static state_t instance;
  return instance;
}

/** @return a running test of @p path, or nullptr if no thread could be started */
std::shared_ptr<probe_t> startProbe(const QString& path, bool timedOut) {
  std::shared_ptr<probe_t> probe = std::make_shared<probe_t>();
  probe->started = steady::now();
  probe->timedOut = timedOut;
  try {
    // Detached: a call blocked by the operating system cannot be cancelled, and nothing may wait for it on quit.
    std::thread([probe, path]() {
      const bool isDir = QFileInfo(path).isDir();
      std::lock_guard<std::mutex> lock(probe->mutex);
      probe->isDir = isDir;
      probe->when = steady::now();
      probe->done = true;
      probe->finished.notify_all();
    }).detach();
  } catch (const std::system_error& e) {
    qWarning() << "Cannot test folder" << path << e.what();
    return nullptr;
  }
  return probe;
}
}  // namespace

bool CFolderProbe::isDir(const QString& folder) {
  // one test per folder, however it is spelled
  const QString path = QDir::cleanPath(QFileInfo(folder).absoluteFilePath());
  state_t& s = state();
  std::shared_ptr<probe_t> probe;
  {
    std::lock_guard<std::mutex> lock(s.mutex);
    const std::shared_ptr<probe_t> last = s.probes.value(path);
    if (last) {
      std::lock_guard<std::mutex> lockLast(last->mutex);
      if (!last->done) {
        if (last->timedOut) {
          return false;
        }
        // another caller's test, still within its time
        probe = last;
      } else if (last->timedOut) {
        if (last->isDir) {
          qDebug() << "Folder" << path << "responds again";
          last->timedOut = false;
          last->when = steady::now();
          return true;
        }
        // A hung test that failed in the end: test again without waiting, the folder may hang again.
        const std::shared_ptr<probe_t>& next = startProbe(path, true);
        if (next) {
          s.probes.insert(path, next);
        }
        return false;
      } else if (steady::now() - last->when < kValid) {
        return last->isDir;
      }
    }

    if (!probe) {
      probe = startProbe(path, false);
      if (!probe) {
        return false;
      }
      s.probes.insert(path, probe);
    }
  }

  std::unique_lock<std::mutex> lock(probe->mutex);
  if (probe->finished.wait_until(lock, probe->started + kTimeout, [&probe] { return probe->done; })) {
    return probe->isDir;
  }
  const bool first = !probe->timedOut;
  probe->timedOut = true;
  lock.unlock();
  if (!first) {
    return false;
  }
  qWarning() << "Folder" << path << "does not respond. It is skipped until it does.";

  bool report = false;
  {
    std::lock_guard<std::mutex> lockState(s.mutex);
    if (!s.reported.contains(path)) {
      s.reported.insert(path);
      report = true;
    }
  }
  // queued: a message box runs an event loop, which must not run inside a folder scan
  if (report) {
    QMetaObject::invokeMethod(qApp, [path]() { showNotResponding(path); }, Qt::QueuedConnection);
  }
  return false;
}

void CFolderProbe::showNotResponding(const QString& path) {
  static QPointer<QMessageBox> box;
  static QStringList folders;
  if (box.isNull()) {
    folders.clear();
    QWidget* parent = CMainWindow::isNull() ? nullptr : &CMainWindow::self();
    box = new QMessageBox(QMessageBox::Warning, tr("Folders do not respond"), "", QMessageBox::Ok, parent);
    box->setWindowModality(Qt::NonModal);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setInformativeText(
        tr("A folder that responds again is loaded by itself. If it stays unavailable, remove it where you set it "
           "up."));
  }
  folders << QDir::toNativeSeparators(path);
  box->setText(tr("These folders do not respond and are skipped:") + "\n\n" + folders.join("\n"));
  box->show();
}

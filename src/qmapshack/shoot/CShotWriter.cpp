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

#include "shoot/CShotWriter.h"

#include <QAbstractAnimation>
#include <QApplication>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QLayout>
#include <QSaveFile>
#include <QThread>
#include <QWidget>
#include <algorithm>

#include "canvas/CCanvas.h"
#include "plot/CPlotTrack.h"
#include "shoot/CShotFiles.h"
#include "shoot/CShotPrivacy.h"
#include "shoot/CShotWait.h"

namespace {
constexpr qint32 kPollMs = 250;
constexpr qint32 kTimeoutMs = 20000;

/** @return the maps in the image of @p w: @p w itself or one visible to it; a page that is not current is not */
QList<CCanvas*> canvasesIn(QWidget* w) {
  QList<CCanvas*> canvases;
  if (CCanvas* canvas = qobject_cast<CCanvas*>(w); nullptr != canvas) {
    canvases << canvas;
  }
  const QList<CCanvas*>& children = w->findChildren<CCanvas*>();
  for (CCanvas* canvas : children) {
    if (canvas->isVisibleTo(w)) {
      canvases << canvas;
    }
  }
  return canvases;
}

/** @return the track maps in the image of @p w, as canvasesIn() */
QList<CPlotTrack*> trackMapsIn(QWidget* w) {
  QList<CPlotTrack*> maps;
  // CPlotTrack has no Q_OBJECT for findChildren() to cast by.
  const QList<QWidget*>& children = w->findChildren<QWidget*>();
  for (QWidget* child : children) {
    if (CPlotTrack* map = dynamic_cast<CPlotTrack*>(child); nullptr != map && map->isVisibleTo(w)) {
      maps << map;
    }
  }
  return maps;
}

bool holdsMap(QWidget* w) { return !canvasesIn(w).isEmpty() || !trackMapsIn(w).isEmpty(); }

/** @return true when no map in the image of @p w is drawing */
bool drawComplete(QWidget* w) {
  const QList<CCanvas*>& canvases = canvasesIn(w);
  const QList<CPlotTrack*>& maps = trackMapsIn(w);
  return std::all_of(canvases.begin(), canvases.end(),
                     [](const CCanvas* canvas) { return canvas->isDrawComplete(); }) &&
         std::all_of(maps.begin(), maps.end(), [](const CPlotTrack* map) { return map->isDrawComplete(); });
}

/** @return false when a worker thread of @p w's dialog is still running after kTimeoutMs */
bool dialogThreadsFinished(QWidget* w) {
  // A main window's threads are its maps', which the canvas wait covers.
  QDialog* dialog = qobject_cast<QDialog*>(w->window());
  if (nullptr == dialog) {
    return true;
  }
  const QList<QThread*>& threads = dialog->findChildren<QThread*>();
  const bool finished = CShotWait::waitFor(
      [&threads]() {
        return std::none_of(threads.begin(), threads.end(), [](const QThread* t) { return t->isRunning(); });
      },
      kTimeoutMs, kPollMs);
  if (!finished) {
    qWarning() << "shoot: a task of the dialog did not finish within" << kTimeoutMs << "ms";
  }
  return finished;
}
}  // namespace

CShotWriter::CShotWriter(const QString& outDir) : outDir(outDir) {}

void CShotWriter::settle(QWidget* w) {
  w->ensurePolished();

  // Animations run on wall time; event loop passes do not end them.
  const QList<QAbstractAnimation*>& animations = w->window()->findChildren<QAbstractAnimation*>();
  for (QAbstractAnimation* animation : animations) {
    const qint32 total = animation->totalDuration();
    if (QAbstractAnimation::Running == animation->state() && total >= 0) {
      animation->setCurrentTime(QAbstractAnimation::Forward == animation->direction() ? total : 0);
    }
  }

  // A layout activates from a posted LayoutRequest.
  for (qint32 i = 0; i < 3; i++) {
    if (nullptr != w->layout()) {
      w->layout()->activate();
    }
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  }
}

bool CShotWriter::settleStable(QWidget* w) {
  const QList<CCanvas*>& canvases = canvasesIn(w);
  for (const CCanvas* canvas : canvases) {
    // A hidden canvas never paints, so its redraw never completes.
    if (!canvas->isVisible()) {
      qWarning() << "shoot: a map in the image is hidden and paints nothing";
      return false;
    }
  }

  QElapsedTimer timer;
  timer.start();
  QImage last;
  while (!timer.hasExpired(kTimeoutMs)) {
    // processEvents() returns once nothing is pending; tiles need a real wait.
    CShotWait::wait(kPollMs);

    // Before rendering: a draw finishing mid-render swaps the buffer after it was read.
    const bool complete = drawComplete(w);

    // Rendering paints the canvas, which starts an outstanding redraw.
    const QImage& image = renderAtDpr1(w, false);

    if (complete && image == last) {
      qint32 failed = 0;
      for (const CCanvas* canvas : std::as_const(canvases)) {
        failed += canvas->failedTiles();
      }
      if (0 != failed) {
        qWarning() << "shoot:" << failed << "tiles in the image are holes; the map is incomplete";
        return false;
      }
      return true;
    }
    last = image;
  }

  qWarning() << "shoot: the map did not complete within" << kTimeoutMs << "ms";
  return false;
}

QImage CShotWriter::render(QWidget* w, const QSize& size) {
  settle(w);
  // A child keeps its layout size; resizing it would outlive the shot.
  if (w->isWindow()) {
    w->resize(size.isValid() ? size : w->size().expandedTo(w->sizeHint()));
    settle(w);
  }

  if (!dialogThreadsFinished(w)) {
    return QImage();
  }
  // A finished worker's last signals are queued: settle once more to show them.
  settle(w);
  if (holdsMap(w) && !settleStable(w)) {
    return QImage();
  }
  return renderAtDpr1(w, true);
}

QHash<const QWidget*, QImage> CShotWriter::renderAll(const QList<QWidget*>& parts) {
  // settleStable() takes two passes of its own; a window's maps are those of every part in it.
  QHash<const QWidget*, bool> mapsComplete;
  QHash<const QWidget*, QImage> images;
  for (QWidget* w : parts) {
    settle(w);
    if (!dialogThreadsFinished(w)) {
      images.insert(w, QImage());
      continue;
    }
    settle(w);
    if (holdsMap(w)) {
      QWidget* window = w->window();
      if (!mapsComplete.contains(window)) {
        mapsComplete.insert(window, settleStable(window));
      }
      // Rendering a part paints its map, which may start a redraw the next part would catch half done.
      if (!mapsComplete.value(window) || (!drawComplete(w) && !settleStable(w))) {
        images.insert(w, QImage());
        continue;
      }
    }
    images.insert(w, renderAtDpr1(w, true));
  }
  return images;
}

QString CShotWriter::write(const QImage& image, const QString& id) const {
  if (image.isNull()) {
    qWarning() << "shoot:" << id << "has no image";
    return QString();
  }

  if (!CShotFiles::staysInside(id)) {
    qWarning() << "shoot:" << id << "names a place outside" << outDir;
    return QString();
  }
  const QString& path = QDir(outDir).absoluteFilePath(id + ".png");
  // QSaveFile: publish may move the file at any moment and must never find half an image.
  QSaveFile out(path);
  // Twice: publish removes a directory it emptied, possibly between mkpath() and open().
  bool opened = false;
  for (qint32 attempt = 0; attempt < 2 && !opened; attempt++) {
    opened = QDir().mkpath(QFileInfo(path).absolutePath()) && out.open(QIODevice::WriteOnly);
  }
  if (!opened || !image.save(&out, "PNG") || !out.commit()) {
    qWarning() << "shoot:" << id << "cannot be written to" << path;
    return QString();
  }

  qDebug() << "shoot:" << id << image.size() << path;
  return path;
}

QImage CShotWriter::renderAtDpr1(QWidget* w, bool hidePrivate) {
  QImage image(w->size(), QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  if (hidePrivate) {
    // Only around the render: it keeps pointers that an event loop could delete.
    const CShotPrivacy privacy({w});
    w->render(&image);
  } else {
    w->render(&image);
  }

  // Drop the alpha channel of an opaque image.
  for (qint32 y = 0; y < image.height(); y++) {
    const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
    for (qint32 x = 0; x < image.width(); x++) {
      if (255 != qAlpha(line[x])) {
        return image;
      }
    }
  }
  return image.convertToFormat(QImage::Format_RGB32);
}

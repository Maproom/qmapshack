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

#include "helpers/CWaitCursor.h"

#include <QApplication>
#include <QEvent>
#include <algorithm>

#include "helpers/CProgressDialog.h"

QList<const CWaitCursor*> CWaitCursor::waits;
bool CWaitCursor::isShown = false;

/** Qt blocks and unblocks the other windows as a modal dialog opens and closes, native ones included. */
class CWaitCursor::CModalFilter : public QObject {
 public:
  bool eventFilter(QObject* /*watched*/, QEvent* e) override {
    if ((e->type() == QEvent::WindowBlocked) || (e->type() == QEvent::WindowUnblocked)) {
      update();
    }
    return false;
  }
};

CWaitCursor::CWaitCursor() : startedFrom(QApplication::activeModalWidget()) {
  static CModalFilter* filter = nullptr;
  if (filter == nullptr) {
    filter = new CModalFilter();
    filter->setParent(qApp);
    qApp->installEventFilter(filter);
  }

  waits << this;
  update();
}

CWaitCursor::~CWaitCursor() {
  waits.removeOne(this);
  update();
}

void CWaitCursor::update() {
  const QWidget* active = QApplication::activeModalWidget();
  bool show = false;
  if (qobject_cast<const CProgressDialog*>(active) == nullptr) {
    show =
        std::any_of(waits.cbegin(), waits.cend(), [active](const CWaitCursor* w) { return w->startedFrom == active; });
  }
  if (show == isShown) {
    return;
  }

  isShown = show;
  if (show) {
    QApplication::setOverrideCursor(Qt::WaitCursor);
  } else {
    QApplication::restoreOverrideCursor();
  }
}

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

#ifndef CWAITCURSOR_H
#define CWAITCURSOR_H

#include <QList>
#include <QPointer>
#include <QWidget>

/**
   @brief Shows the wait cursor in all windows for its lifetime.

   A modal dialog that opens meanwhile hides the wait cursor until it closes. An operation started from that dialog
   shows it again. A progress dialog never shows it, as the user can cancel there. GUI thread only.
 */
class CWaitCursor {
 public:
  CWaitCursor();
  ~CWaitCursor();
  Q_DISABLE_COPY_MOVE(CWaitCursor)

 private:
  class CModalFilter;

  /** @brief Show or hide the wait cursor for the modal dialog open now. */
  static void update();

  /** the modal dialog open when the operation started, null if none was open or it is deleted */
  const QPointer<QWidget> startedFrom;

  static QList<const CWaitCursor*> waits;
  static bool isShown;
};

#endif  // CWAITCURSOR_H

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

#ifndef CFOLDERPROBE_H
#define CFOLDERPROBE_H

#include <QCoreApplication>
#include <QString>

/**
   @brief A folder test that cannot block: a folder on a hung network share is reported missing after a timeout
 */
class CFolderProbe {
  Q_DECLARE_TR_FUNCTIONS(CFolderProbe)

 public:
  /**
     @brief Test in a thread of its own whether @p folder is a folder, waiting at most a few seconds

     A folder that did not answer in time stays missing, without a new wait, until a test finds it again. It is
     named once per session in a message box. Different spellings of a folder share one test.

     @param folder  the folder to test
     @return true if @p folder is a folder and answered in time
   */
  static bool isDir(const QString& folder);

 private:
  /** @brief Add @p path to the message box listing the folders that do not respond; GUI thread only */
  static void showNotResponding(const QString& path);
};

#endif  // CFOLDERPROBE_H

/**********************************************************************************************
    Copyright (C) 2020 Oliver Eichler <oliver.eichler@gmx.de>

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

#pragma once

#include <chrono>
#include <ctime>

/** Current time in UTC; thread safe, which std::gmtime is not. */
inline std::tm utcNow() {
  using namespace std::chrono;
  const sys_seconds now = floor<seconds>(system_clock::from_time_t(std::time(nullptr)));
  const sys_days day = floor<days>(now);
  const year_month_day ymd(day);
  const hh_mm_ss<seconds> hms(now - day);
  std::tm tm{};
  tm.tm_year = int(ymd.year()) - 1900;
  tm.tm_mon = int(unsigned(ymd.month())) - 1;
  tm.tm_mday = int(unsigned(ymd.day()));
  tm.tm_hour = int(hms.hours().count());
  tm.tm_min = int(hms.minutes().count());
  tm.tm_sec = int(hms.seconds().count());
  return tm;
}

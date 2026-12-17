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

#include <QTest>
#include <limits>

#include "plot/CPlotAxis.h"

using Kind = CPlotAxis::Kind;

namespace {
constexpr qreal kDay = 86400;

QStringList ticLabels(const CPlotAxis& axis) {
  QStringList list;
  const QList<CPlotAxis::tic_t>& ticList = axis.tics();
  for (const CPlotAxis::tic_t& tic : ticList) {
    list << tic.label;
  }
  return list;
}

QString date(qint32 y, qint32 m, qint32 d) { return QLocale::c().toString(QDate(y, m, d), QLocale::ShortFormat); }

qreal utc(qint32 y, qint32 m, qint32 d, qint32 h, qint32 min) {
  return qreal(QDateTime(QDate(y, m, d), QTime(h, min), QTimeZone::UTC).toSecsSinceEpoch());
}
}  // namespace

class test_CPlotAxis : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanup();
  void invalid_data();
  void invalid();
  void linearTics_data();
  void linearTics();
  void linearLocale();
  void fineLabel_data();
  void fineLabel();
  void timeTics_data();
  void timeTics();
  void ticsStayInRange_data();
  void ticsStayInRange();
};

void test_CPlotAxis::initTestCase() { QLocale::setDefault(QLocale::c()); }

// a test that changes the locale and fails must not leave it to the next one
void test_CPlotAxis::cleanup() { QLocale::setDefault(QLocale::c()); }

void test_CPlotAxis::invalid_data() {
  QTest::addColumn<CPlotAxis>("axis");

  const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
  const qreal inf = std::numeric_limits<qreal>::infinity();
  QTest::newRow("default") << CPlotAxis();
  QTest::newRow("reversed") << CPlotAxis(Kind::eLinear, 5, 1);
  QTest::newRow("nan") << CPlotAxis(Kind::eLinear, 0, nan);
  QTest::newRow("inf") << CPlotAxis(Kind::eLinear, -inf, 1);
  QTest::newRow("factor 0") << CPlotAxis(Kind::eLinear, 0, 1, 0);
  QTest::newRow("factor < 0") << CPlotAxis(Kind::eLinear, 0, 1, -1);
  QTest::newRow("bad zone") << CPlotAxis(Kind::eTime, 0, 3600, 1, QTimeZone("Nowhere/Nothing"));
  QTest::newRow("time past 9999") << CPlotAxis(Kind::eTime, 1e16, 1e16 + 3600);
  QTest::newRow("time before 1") << CPlotAxis(Kind::eTime, -1e16, 0);
}

void test_CPlotAxis::invalid() {
  QFETCH(CPlotAxis, axis);
  QVERIFY(!axis.isValid());
  QCOMPARE(axis.interval(), 0.0);
  QVERIFY(axis.tics().isEmpty());
  QVERIFY(axis.label(1).isEmpty());
}

void test_CPlotAxis::linearTics_data() {
  QTest::addColumn<qreal>("min");
  QTest::addColumn<qreal>("max");
  QTest::addColumn<qreal>("factor");
  QTest::addColumn<qreal>("interval");
  QTest::addColumn<QStringList>("labels");

  QTest::newRow("0..1000") << 0.0 << 1000.0 << 1.0 << 100.0
                           << QStringList{"0", "100", "200", "300", "400", "500", "600", "700", "800", "900", "1000"};
  QTest::newRow("m to km") << 0.0 << 12345.0 << 0.001 << 2000.0 << QStringList{"0", "2", "4", "6", "8", "10", "12"};
  QTest::newRow("0..1") << 0.0 << 1.0 << 1.0 << 0.1
                        << QStringList{"0.0", "0.1", "0.2", "0.3", "0.4", "0.5", "0.6", "0.7", "0.8", "0.9", "1.0"};
  QTest::newRow("-5..5") << -5.0 << 5.0 << 1.0 << 1.0
                         << QStringList{"-5", "-4", "-3", "-2", "-1", "0", "1", "2", "3", "4", "5"};
  QTest::newRow("3..97") << 3.0 << 97.0 << 1.0 << 10.0
                         << QStringList{"10", "20", "30", "40", "50", "60", "70", "80", "90"};
  QTest::newRow("small") << 0.0012 << 0.0047 << 1.0 << 0.0005
                         << QStringList{"0.0015", "0.0020", "0.0025", "0.0030", "0.0035", "0.0040", "0.0045"};
  QTest::newRow("flat 100") << 100.0 << 100.0 << 1.0 << 2.0
                            << QStringList{"90", "92", "94", "96", "98", "100", "102", "104", "106", "108", "110"};
  QTest::newRow("flat 0") << 0.0 << 0.0 << 1.0 << 0.02
                          << QStringList{"-0.10", "-0.08", "-0.06", "-0.04", "-0.02", "0.00",
                                         "0.02",  "0.04",  "0.06",  "0.08",  "0.10"};
  QTest::newRow("too narrow for a double")
      << 1.0 << 1.0 + 4.4e-16 << 1.0 << 0.02
      << QStringList{"0.90", "0.92", "0.94", "0.96", "0.98", "1.00", "1.02", "1.04", "1.06", "1.08", "1.10"};
  QTest::newRow("flat -50") << -50.0 << -50.0 << 1.0 << 1.0
                            << QStringList{"-55", "-54", "-53", "-52", "-51", "-50", "-49", "-48", "-47", "-46", "-45"};
}

void test_CPlotAxis::linearTics() {
  QFETCH(qreal, min);
  QFETCH(qreal, max);
  QFETCH(qreal, factor);
  QFETCH(qreal, interval);
  QFETCH(QStringList, labels);

  const CPlotAxis axis(Kind::eLinear, min, max, factor);
  QVERIFY(axis.isValid());
  QVERIFY(qFuzzyCompare(axis.interval(), interval));
  QCOMPARE(ticLabels(axis), labels);
}

void test_CPlotAxis::linearLocale() {
  QLocale::setDefault(QLocale(QLocale::German));
  QCOMPARE(CPlotAxis(Kind::eLinear, 0, 1).label(0.5), "0,5");
  QCOMPARE(CPlotAxis(Kind::eLinear, 0, 20000).label(12000), "12000");
}

void test_CPlotAxis::fineLabel_data() {
  QTest::addColumn<qreal>("max");
  QTest::addColumn<qreal>("factor");
  QTest::addColumn<qreal>("val");
  QTest::addColumn<QString>("text");

  QTest::newRow("tics of 0.5") << 4.5 << 1.0 << 2.874 << "2.87";
  QTest::newRow("tics of 1") << 6.3 << 1.0 << 6.24 << "6.2";
  QTest::newRow("tics of 1, scaled") << 1.75 << 3.6 << 0.1 << "0.4";
  QTest::newRow("tics of 5") << 45.0 << 1.0 << 41.26 << "41.3";
  QTest::newRow("tics of 10") << 95.0 << 1.0 << 41.26 << "41";
  QTest::newRow("tics of 1000") << 9739.0 << 1.0 << 9738.6 << "9739";
}

// a value between the tics is not rounded to a tic
void test_CPlotAxis::fineLabel() {
  QFETCH(qreal, max);
  QFETCH(qreal, factor);
  QFETCH(qreal, val);
  QFETCH(QString, text);

  QCOMPARE(CPlotAxis(Kind::eLinear, 0, max, factor).fineLabel(val), text);
}

void test_CPlotAxis::timeTics_data() {
  QTest::addColumn<qreal>("min");
  QTest::addColumn<qreal>("max");
  QTest::addColumn<QString>("zone");
  QTest::addColumn<qreal>("interval");
  QTest::addColumn<QStringList>("labels");

  QTest::newRow("30 s") << 0.0 << 30.0 << "UTC" << 5.0 << QStringList{"00:00:00", "00:00:05", "00:00:10", "00:00:15",
                                                                      "00:00:20", "00:00:25", "00:00:30"};
  QTest::newRow("1 h") << 0.0 << 3600.0 << "UTC" << 600.0
                       << QStringList{"00:00", "00:10", "00:20", "00:30", "00:40", "00:50", "01:00"};
  QTest::newRow("unaligned") << 100.0 << 3700.0 << "UTC" << 600.0
                             << QStringList{"00:10", "00:20", "00:30", "00:40", "00:50", "01:00"};
  QTest::newRow("flat") << 1000.0 << 1000.0 << "UTC" << 1.0 << QStringList{"00:16:39", "00:16:40", "00:16:41"};

  // B12: ranges of 60 h and more
  QTest::newRow("3 days") << 0.0 << 3 * kDay << "UTC" << 43200.0
                          << QStringList{date(1970, 1, 1), "12:00", date(1970, 1, 2), "12:00",
                                         date(1970, 1, 3), "12:00", date(1970, 1, 4)};
  QStringList days;
  for (qint32 d = 1; d <= 11; d++) {
    days << date(1970, 1, d);
  }
  QTest::newRow("10 days") << 0.0 << 10 * kDay << "UTC" << kDay << days;
  QTest::newRow("30 days, Mondays") << 0.0 << 30 * kDay << "UTC" << 7 * kDay
                                    << QStringList{date(1970, 1, 5), date(1970, 1, 12), date(1970, 1, 19),
                                                   date(1970, 1, 26)};
  QStringList twenty;
  for (qint32 d = 4; d <= 184; d += 20) {
    twenty << QLocale::c().toString(QDate(1970, 1, 1).addDays(d), QLocale::ShortFormat);
  }
  QTest::newRow("200 days") << 0.0 << 200 * kDay << "UTC" << 20 * kDay << twenty;

  // B13: labels in the given time zone, tics aligned to its wall clock
  QTest::newRow("Berlin") << 0.0 << 3600.0 << "Europe/Berlin" << 600.0
                          << QStringList{"01:00", "01:10", "01:20", "01:30", "01:40", "01:50", "02:00"};
  QTest::newRow("Kolkata +05:30") << 0.0 << 21600.0 << "Asia/Kolkata" << 3600.0
                                  << QStringList{"06:00", "07:00", "08:00", "09:00", "10:00", "11:00"};
  QTest::newRow("Berlin, DST starts") << utc(2026, 3, 29, 0, 0) << utc(2026, 3, 29, 4, 0) << "Europe/Berlin" << 1800.0
                                      << QStringList{"01:00", "01:30", "03:00", "03:30", "04:00",
                                                     "04:30", "05:00", "05:30", "06:00"};
  // 02:00 to 03:00 local time comes twice
  QTest::newRow("Berlin, DST ends") << utc(2026, 10, 25, 0, 0) << utc(2026, 10, 25, 3, 0) << "Europe/Berlin" << 1800.0
                                    << QStringList{"02:00", "02:30", "02:00", "02:30", "03:00", "03:30", "04:00"};
}

void test_CPlotAxis::timeTics() {
  QFETCH(qreal, min);
  QFETCH(qreal, max);
  QFETCH(QString, zone);
  QFETCH(qreal, interval);
  QFETCH(QStringList, labels);

  const CPlotAxis axis(Kind::eTime, min, max, 1.0, QTimeZone(zone.toLatin1()));
  QVERIFY(axis.isValid());
  QCOMPARE(axis.interval(), interval);
  QCOMPARE(ticLabels(axis), labels);
}

void test_CPlotAxis::ticsStayInRange_data() {
  QTest::addColumn<qint32>("kind");

  QTest::newRow("linear") << qint32(Kind::eLinear);
  QTest::newRow("time") << qint32(Kind::eTime);
}

void test_CPlotAxis::ticsStayInRange() {
  QFETCH(qint32, kind);

  const QList<qreal> starts = {-12345.6, -1, 0, 0.3, 17, 1.7e9};
  const QList<qreal> spans = {1e-3, 0.7, 3, 59, 61, 999, 3601, 86399, 86401, 2.5e5, 1e6, 3e7};
  for (const qreal start : starts) {
    for (const qreal span : spans) {
      const CPlotAxis axis(Kind(kind), start, start + span, 1.0, QTimeZone("Europe/Berlin"));
      QVERIFY(axis.isValid());
      const QList<CPlotAxis::tic_t>& tics = axis.tics();
      QVERIFY2(tics.size() <= CPlotAxis::kMaxTics + 1, qPrintable(QString("%1 + %2").arg(start).arg(span)));
      for (qsizetype i = 0; i < tics.size(); i++) {
        QVERIFY2(tics[i].val >= axis.min() && tics[i].val <= axis.max(), qPrintable(QString("%1 outside %2..%3")
                                                                                        .arg(tics[i].val, 0, 'g', 17)
                                                                                        .arg(axis.min(), 0, 'g', 17)
                                                                                        .arg(axis.max(), 0, 'g', 17)));
        QVERIFY(i == 0 || tics[i].val > tics[i - 1].val);
      }
    }
  }
}

QTEST_GUILESS_MAIN(test_CPlotAxis)
#include "test_CPlotAxis.moc"

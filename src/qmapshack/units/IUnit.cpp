/**********************************************************************************************
    Copyright (C) 2008 Oliver Eichler <oliver.eichler@gmx.de>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111 USA

**********************************************************************************************/
#include <QtWidgets>

#include "CMainWindow.h"
#include "gis/GeoMath.h"
#include "gis/proj_x.h"
#include "helpers/CSettings.h"
#include "units/CUnitAviation.h"
#include "units/CUnitImperial.h"
#include "units/CUnitMetric.h"
#include "units/CUnitNautic.h"
const IUnit* IUnit::m_self = nullptr;

const QPointF NOPOINTF(NOFLOAT, NOFLOAT);
const QPoint NOPOINT(NOINT, NOINT);

IUnit::tz_mode_e IUnit::timeZoneMode = IUnit::eTZUtc;
IUnit::coord_format_e IUnit::coordFormat = IUnit::eCoordFormat1;
QByteArray IUnit::timeZone = "UTC";
bool IUnit::useShortFormat = false;

IUnit::slope_mode_e IUnit::slopeMode = IUnit::eSlopeDegrees;

const char* IUnit::tblTimezone[] = {"Africa/Abidjan",
                                    "Africa/Accra",
                                    "Africa/Addis_Ababa",
                                    "Africa/Algiers",
                                    "Africa/Asmara",
                                    "Africa/Bamako",
                                    "Africa/Bangui",
                                    "Africa/Banjul",
                                    "Africa/Bissau",
                                    "Africa/Blantyre",
                                    "Africa/Brazzaville",
                                    "Africa/Bujumbura",
                                    "Africa/Cairo",
                                    "Africa/Casablanca",
                                    "Africa/Conakry",
                                    "Africa/Dakar",
                                    "Africa/Dar_es_Salaam",
                                    "Africa/Djibouti",
                                    "Africa/Douala",
                                    "Africa/El_Aaiun",
                                    "Africa/Freetown",
                                    "Africa/Gaborone",
                                    "Africa/Harare",
                                    "Africa/Johannesburg",
                                    "Africa/Kampala",
                                    "Africa/Khartoum",
                                    "Africa/Kigali",
                                    "Africa/Kinshasa",
                                    "Africa/Lagos",
                                    "Africa/Libreville",
                                    "Africa/Lome",
                                    "Africa/Luanda",
                                    "Africa/Lubumbashi",
                                    "Africa/Lusaka",
                                    "Africa/Malabo",
                                    "Africa/Maputo",
                                    "Africa/Maseru",
                                    "Africa/Mbabane",
                                    "Africa/Mogadishu",
                                    "Africa/Monrovia",
                                    "Africa/Nairobi",
                                    "Africa/Ndjamena",
                                    "Africa/Niamey",
                                    "Africa/Nouakchott",
                                    "Africa/Ouagadougou",
                                    "Africa/Porto-Novo",
                                    "Africa/Sao_Tome",
                                    "Africa/Tripoli",
                                    "Africa/Tunis",
                                    "Africa/Windhoek",
                                    "America/Adak",
                                    "America/Anguilla",
                                    "America/Antigua",
                                    "America/Araguaina",
                                    "America/Argentina/Buenos_Aires",
                                    "America/Argentina/Catamarca",
                                    "America/Argentina/Cordoba",
                                    "America/Argentina/Jujuy",
                                    "America/Argentina/La_Rioja",
                                    "America/Argentina/Mendoza",
                                    "America/Argentina/Rio_Gallegos",
                                    "America/Argentina/San_Juan",
                                    "America/Argentina/San_Luis",
                                    "America/Argentina/Tucuman",
                                    "America/Argentina/Ushuaia",
                                    "America/Aruba",
                                    "America/Asuncion",
                                    "America/Atikokan",
                                    "America/Bahia",
                                    "America/Barbados",
                                    "America/Belem",
                                    "America/Belize",
                                    "America/Blanc-Sablon",
                                    "America/Boa_Vista",
                                    "America/Bogota",
                                    "America/Boise",
                                    "America/Cambridge_Bay",
                                    "America/Campo_Grande",
                                    "America/Cancun",
                                    "America/Caracas",
                                    "America/Cayenne",
                                    "America/Cayman",
                                    "America/Chicago",
                                    "America/Chihuahua",
                                    "America/Coral_Harbour",
                                    "America/Costa_Rica",
                                    "America/Cuiaba",
                                    "America/Curacao",
                                    "America/Dawson",
                                    "America/Dawson_Creek",
                                    "America/Denver",
                                    "America/Dominica",
                                    "America/Edmonton",
                                    "America/Eirunepe",
                                    "America/El_Salvador",
                                    "America/Fortaleza",
                                    "America/Glace_Bay",
                                    "America/Goose_Bay",
                                    "America/Grand_Turk",
                                    "America/Grenada",
                                    "America/Guadeloupe",
                                    "America/Guatemala",
                                    "America/Guayaquil",
                                    "America/Guyana",
                                    "America/Halifax",
                                    "America/Havana",
                                    "America/Hermosillo",
                                    "America/Indiana/Indianapolis",
                                    "America/Indiana/Knox",
                                    "America/Indiana/Marengo",
                                    "America/Indiana/Petersburg",
                                    "America/Indiana/Vevay",
                                    "America/Indiana/Vincennes",
                                    "America/Indiana/Winamac",
                                    "America/Inuvik",
                                    "America/Iqaluit",
                                    "America/Jamaica",
                                    "America/Juneau",
                                    "America/Kentucky/Louisville",
                                    "America/Kentucky/Monticello",
                                    "America/La_Paz",
                                    "America/Lima",
                                    "America/Los_Angeles",
                                    "America/Maceio",
                                    "America/Managua",
                                    "America/Manaus",
                                    "America/Marigot",
                                    "America/Martinique",
                                    "America/Mazatlan",
                                    "America/Menominee",
                                    "America/Merida",
                                    "America/Mexico_City",
                                    "America/Miquelon",
                                    "America/Moncton",
                                    "America/Monterrey",
                                    "America/Montevideo",
                                    "America/Montreal",
                                    "America/Montserrat",
                                    "America/Nassau",
                                    "America/New_York",
                                    "America/Nipigon",
                                    "America/Noronha",
                                    "America/North_Dakota/Center",
                                    "America/North_Dakota/Salem",
                                    "America/Panama",
                                    "America/Pangnirtung",
                                    "America/Paramaribo",
                                    "America/Phoenix",
                                    "America/Port-au-Prince",
                                    "America/Port_of_Spain",
                                    "America/Porto_Velho",
                                    "America/Puerto_Rico",
                                    "America/Rainy_River",
                                    "America/Rankin_Inlet",
                                    "America/Recife",
                                    "America/Regina",
                                    "America/Resolute",
                                    "America/Rio_Branco",
                                    "America/Santarem",
                                    "America/Santiago",
                                    "America/Santo_Domingo",
                                    "America/Sao_Paulo",
                                    "America/St_Barthelemy",
                                    "America/St_Johns",
                                    "America/St_Kitts",
                                    "America/St_Lucia",
                                    "America/St_Thomas",
                                    "America/St_Vincent",
                                    "America/Tegucigalpa",
                                    "America/Thunder_Bay",
                                    "America/Tijuana",
                                    "America/Toronto",
                                    "America/Tortola",
                                    "America/Vancouver",
                                    "America/Whitehorse",
                                    "America/Winnipeg",
                                    "America/Yellowknife",
                                    "Ameriica/Swift_Current",
                                    "Arctic/Longyearbyen",
                                    "Asia/Aden",
                                    "Asia/Almaty",
                                    "Asia/Amman",
                                    "Asia/Anadyr",
                                    "Asia/Aqtau",
                                    "Asia/Aqtobe",
                                    "Asia/Ashgabat",
                                    "Asia/Baghdad",
                                    "Asia/Bahrain",
                                    "Asia/Baku",
                                    "Asia/Bangkok",
                                    "Asia/Beirut",
                                    "Asia/Bishkek",
                                    "Asia/Brunei",
                                    "Asia/Choibalsan",
                                    "Asia/Chongqing",
                                    "Asia/Colombo",
                                    "Asia/Damascus",
                                    "Asia/Dhaka",
                                    "Asia/Dili",
                                    "Asia/Dubai",
                                    "Asia/Dushanbe",
                                    "Asia/Gaza",
                                    "Asia/Harbin",
                                    "Asia/Ho_Chi_Minh",
                                    "Asia/Hong_Kong",
                                    "Asia/Hovd",
                                    "Asia/Irkutsk",
                                    "Asia/Jakarta",
                                    "Asia/Jayapura",
                                    "Asia/Jerusalem",
                                    "Asia/Kabul",
                                    "Asia/Kamchatka",
                                    "Asia/Karachi",
                                    "Asia/Kashgar",
                                    "Asia/Katmandu",
                                    "Asia/Kolkata",
                                    "Asia/Krasnoyarsk",
                                    "Asia/Kuala_Lumpur",
                                    "Asia/Kuching",
                                    "Asia/Kuwait",
                                    "Asia/Macau",
                                    "Asia/Magadan",
                                    "Asia/Makassar",
                                    "Asia/Manila",
                                    "Asia/Muscat",
                                    "Asia/Nicosia",
                                    "Asia/Novosibirsk",
                                    "Asia/Omsk",
                                    "Asia/Oral",
                                    "Asia/Phnom_Penh",
                                    "Asia/Pontianak",
                                    "Asia/Pyongyang",
                                    "Asia/Qatar",
                                    "Asia/Qyzylorda",
                                    "Asia/Rangoon",
                                    "Asia/Riyadh",
                                    "Asia/Sakhalin",
                                    "Asia/Samarkand",
                                    "Asia/Seoul",
                                    "Asia/Shanghai",
                                    "Asia/Singapore",
                                    "Asia/Taipei",
                                    "Asia/Tashkent",
                                    "Asia/Tbilisi",
                                    "Asia/Tehran",
                                    "Asia/Thimphu",
                                    "Asia/Tokyo",
                                    "Asia/Ulaanbaatar",
                                    "Asia/Urumqi",
                                    "Asia/Vientiane",
                                    "Asia/Vladivostok",
                                    "Asia/Yakutsk",
                                    "Asia/Yekaterinburg",
                                    "Asia/Yerevan",
                                    "Atlantic/Azores",
                                    "Atlantic/Bermuda",
                                    "Atlantic/Canary",
                                    "Atlantic/Cape_Verde",
                                    "Atlantic/Faroe",
                                    "Atlantic/Madeira",
                                    "Atlantic/Reykjavik",
                                    "Atlantic/South_Georgia",
                                    "Atlantic/St_Helena",
                                    "Atlantic/Stanley",
                                    "Australia/Adelaide",
                                    "Australia/Brisbane",
                                    "Australia/Broken_Hill",
                                    "Australia/Currie",
                                    "Australia/Darwin",
                                    "Australia/Eucla",
                                    "Australia/Hobart",
                                    "Australia/Lindeman",
                                    "Australia/Lord_Howe",
                                    "Australia/Melbourne",
                                    "Australia/Perth",
                                    "Australia/Sydney",
                                    "Europe/Amsterdam",
                                    "Europe/Andorra",
                                    "Europe/Athens",
                                    "Europe/Belgrade",
                                    "Europe/Berlin",
                                    "Europe/Bratislava",
                                    "Europe/Brussels",
                                    "Europe/Bucharest",
                                    "Europe/Budapest",
                                    "Europe/Chisinau",
                                    "Europe/Copenhagen",
                                    "Europe/Dublin",
                                    "Europe/Gibraltar",
                                    "Europe/Guernsey",
                                    "Europe/Helsinki",
                                    "Europe/Isle_of_Man",
                                    "Europe/Istanbul",
                                    "Europe/Jersey",
                                    "Europe/Kaliningrad",
                                    "Europe/Kiev",
                                    "Europe/Lisbon",
                                    "Europe/Ljubljana",
                                    "Europe/London",
                                    "Europe/Luxembourg",
                                    "Europe/Madrid",
                                    "Europe/Malta",
                                    "Europe/Marienhamn",
                                    "Europe/Minsk",
                                    "Europe/Monaco",
                                    "Europe/Moscow",
                                    "Europe/Oslo",
                                    "Europe/Paris",
                                    "Europe/Podgorica",
                                    "Europe/Prague",
                                    "Europe/Riga",
                                    "Europe/Rome",
                                    "Europe/Samara",
                                    "Europe/San_Marino",
                                    "Europe/Sarajevo",
                                    "Europe/Simferopol",
                                    "Europe/Skopje",
                                    "Europe/Sofia",
                                    "Europe/Stockholm",
                                    "Europe/Tallinn",
                                    "Europe/Tirane",
                                    "Europe/Uzhgorod",
                                    "Europe/Vaduz",
                                    "Europe/Vatican",
                                    "Europe/Vienna",
                                    "Europe/Vilnius",
                                    "Europe/Volgograd",
                                    "Europe/Warsaw",
                                    "Europe/Zagreb",
                                    "Europe/Zaporozhye",
                                    "Europe/Zurich",
                                    "Indian/Antananarivo",
                                    "Indian/Chagos",
                                    "Indian/Christmas",
                                    "Indian/Cocos",
                                    "Indian/Comoro",
                                    "Indian/Kerguelen",
                                    "Indian/Mahe",
                                    "Indian/Maldives",
                                    "Indian/Mauritius",
                                    "Indian/Mayotte",
                                    "Indian/Reunion",
                                    "Pacific/Apia",
                                    "Pacific/Auckland",
                                    "Pacific/Chatham",
                                    "Pacific/Easter",
                                    "Pacific/Efate",
                                    "Pacific/Enderbury",
                                    "Pacific/Fakaofo",
                                    "Pacific/Fiji",
                                    "Pacific/Funafuti",
                                    "Pacific/Galapagos",
                                    "Pacific/Gambier",
                                    "Pacific/Guadalcanal",
                                    "Pacific/Guam",
                                    "Pacific/Honolulu",
                                    "Pacific/Johnston",
                                    "Pacific/Kiritimati",
                                    "Pacific/Kosrae",
                                    "Pacific/Kwajalein",
                                    "Pacific/Majuro",
                                    "Pacific/Marquesas",
                                    "Pacific/Midway",
                                    "Pacific/Nauru",
                                    "Pacific/Niue",
                                    "Pacific/Norfolk",
                                    "Pacific/Noumea",
                                    "Pacific/Pago_Pago",
                                    "Pacific/Palau",
                                    "Pacific/Pitcairn",
                                    "Pacific/Ponape",
                                    "Pacific/Port_Moresby",
                                    "Pacific/Rarotonga",
                                    "Pacific/Saipan",
                                    "Pacific/Tahiti",
                                    "Pacific/Tarawa",
                                    "Pacific/Tongatapu",
                                    "Pacific/Truk",
                                    "Pacific/Wake",
                                    "Pacific/Wallis",
                                    0};

const int N_TIMEZONES = sizeof(IUnit::tblTimezone) / sizeof(const char*);

const QRegularExpression IUnit::reCoord1(
    QRegularExpression::anchoredPattern("^\\s*([NS])\\s*(0?90(?=\\D+[\\.0]+[^\\.\\d])|0?[0-8]?\\d)[\\s°º]\\s*([0-5]?"
                                        "\\d(?:\\.\\d+)?)(?:[\\s'′’]\\s*,?|,?)\\s*([EWO])\\s*(180(?=\\D+[\\.0]+(?:[^\\."
                                        "\\d]|$))|1[0-7]\\d|0?\\d?\\d)[\\s°º]\\s*([0-5]?\\d(?:\\.\\d+)?)['′’]?\\s*$"));

const QRegularExpression IUnit::reCoord1T(QRegularExpression::anchoredPattern(
    "^\\s*(0?90(?=\\D+[\\.0]+[^\\.\\d])|0?[0-8]?\\d)[\\s°º]\\s*([0-5]?\\d(?:\\.\\d+)?)['′’]?\\s*([NS])\\s*,?\\s*(180(?="
    "\\D+[\\.0]+[^\\.\\d])|1[0-7]\\d|0?\\d?\\d)[\\s°º]\\s*([0-5]?\\d(?:\\.\\d+)?)['′’]?\\s*([EWO])\\s*$"));

const QRegularExpression IUnit::reCoord2(QRegularExpression::anchoredPattern(
    "^\\s*([NS])\\s*(0?90(?:\\.0+)?|0?[0-8]?\\d(?:\\.\\d+)?)(?:[\\s°º]\\s*,?|,?)\\s*([EWO])\\s*(180(?:\\.0+)?|1[0-7]"
    "\\d(?:\\.\\d+)?|0?\\d?\\d(?:\\.\\d+)?)[°º]?\\s*$"));

const QRegularExpression IUnit::reCoord2T(
    QRegularExpression::anchoredPattern("^\\s*(0?90(?:\\.0+)?|0?[0-8]?\\d(?:\\.\\d+)?)[°º]?\\s*([NS])\\s*,?\\s*(180(?:"
                                        "\\.0+)?|1[0-7]\\d(?:\\.\\d+)?|0?\\d?\\d(?:\\.\\d+)?)[°º]?\\s*([EWO])\\s*$"));

const QRegularExpression IUnit::reCoord3(QRegularExpression::anchoredPattern(
    "^\\s*([NS])\\s*(0?90(?=\\D+0+\\D+[\\.0]+[^\\.\\d])|0?[0-8]?\\d)[\\s°º]\\s*([0-5]?\\d)[\\s'′’]\\s*([0-5]?\\d(?:\\."
    "\\d+)?)(?:[\\s\"″”]\\s*,?|,?)\\s*([EWO])\\s*(180(?=\\D+0+\\D+[\\.0]+(?:[^\\.\\d]|$))|1[0-7]\\d|0?\\d?\\d)[\\s°º]"
    "\\s*([0-5]?\\d)[\\s'′’]\\s*([0-5]?\\d(?:\\.\\d+)?)[\"″”]?\\s*"));

const QRegularExpression IUnit::reCoord3T(QRegularExpression::anchoredPattern(
    "^\\s*(0?90(?=\\D+0+\\D+[\\.0]+[^\\.\\d])|0?[0-8]?\\d)[\\s°º]\\s*([0-5]?\\d)[\\s'′’]\\s*([0-5]?\\d(?:\\.\\d+)?)["
    "\"″”]?\\s*([NS])\\s*,?\\s*(180(?=\\D+0+\\D+[\\.0]+[^\\.\\d])|1[0-7]\\d|0?\\d?\\d)[\\s°º]\\s*([0-5]?\\d)[\\s'′’]"
    "\\s*([0-5]?\\d(?:\\.\\d+)?)[\"″”]?\\s*([EWO])\\s*$"));

const QRegularExpression IUnit::reCoord4(QRegularExpression::anchoredPattern(
    "^\\s*([+−-]?(?:0?90(?:\\.0+)?|0?[0-8]?\\d(?:\\.\\d+)?))(?:[°º]\\s*|[°º]?\\s*,\\s*|\\s+|(?=[+−-]))([+−-]?(?:180(?:"
    "\\.0+)?|1[0-7]\\d(?:\\.\\d+)?|0?\\d?\\d(?:\\.\\d+)?))[°º]?\\s*$"));

const QStringList IUnit::coordFormats = {"{N|S} ddd mm[.mmm] {W|E} ddd mm[.mmm]",
                                         "{N|S} ddd[.ddd] {W|E} ddd[.ddd]",
                                         "{N|S} ddd mm ss[.ss] {W|E} ddd mm ss[.ss]",
                                         "ddd mm[.mmm] {N|S} ddd mm[.mmm] {W|E}",
                                         "ddd[.ddd] {N|S} ddd[.ddd] {W|E}",
                                         "ddd mm ss[.ss] {N|S} ddd mm ss[.ss] {W|E}",
                                         "[+|-]ddd[.ddd] [+|-]ddd[.ddd]"};

IUnit::IUnit(const type_e& type, const QString& baseUnit, const qreal baseFactor, const QString& speedUnit,
             const qreal speedFactor, const QString& elevationUnit, const qreal elevationFactor, QObject* parent)
    : QObject(parent),
      type(type),
      baseUnit(baseUnit),
      baseFactor(baseFactor),
      speedUnit(speedUnit),
      speedFactor(speedFactor),
      elevationUnit(elevationUnit),
      elevationFactor(elevationFactor) {
  // there can be only one...
  delete m_self;
  m_self = this;
}

void IUnit::meter2elevation(qreal meter, QString& val, QString& unit) const {
  if (meter == NOFLOAT || meter == NOINT) {
    val = "-";
    unit.clear();
  } else {
    val = QString::asprintf("%1.0f", meter * elevationFactor);
    unit = elevationUnit;
  }
}

void IUnit::meter2elevation(qreal meter, qreal& val, QString& unit) const {
  if (meter == NOFLOAT) {
    val = NOFLOAT;
    unit.clear();
  } else {
    val = meter * elevationFactor;
    unit = elevationUnit;
  }
}

void IUnit::meter2base(qreal meter, QString& val, QString& unit) const {
  unit = baseUnit;
  val = QString::asprintf("%1.0f", meter * baseFactor);
}

bool IUnit::convert(qreal& value, QString& unit, const QString& targetUnit) {
  unit = unit.toLower();  // since comparison is made in lower
  if (unit == targetUnit) {
    return true;
  } else {
    qreal toBase = NOFLOAT;
    unit_type_e unitType;
    if (timeToMKSMap.contains(unit)) {
      toBase = timeToMKSMap[unit];
      unitType = eUnitTypeTime;
    } else if (distanceToMKSMap.contains(unit)) {
      toBase = distanceToMKSMap[unit];
      unitType = eUnitTypeDistance;
    } else if (speedToMKSMap.contains(unit)) {
      toBase = speedToMKSMap[unit];
      unitType = eUnitTypeSpeed;
    } else if (areaToMKSMap.contains(unit)) {
      toBase = areaToMKSMap[unit];
      unitType = eUnitTypeArea;
    } else {
      return false;
    }

    qreal fromTarget = NOFLOAT;
    switch (unitType) {
      case eUnitTypeTime:
        fromTarget = timeToMKSMap.value(targetUnit.toLower(), NOFLOAT);
        if (fromTarget == NOFLOAT) {
          return false;
        }
        break;

      case eUnitTypeDistance:
        fromTarget = distanceToMKSMap.value(targetUnit.toLower(), NOFLOAT);
        if (fromTarget == NOFLOAT) {
          return false;
        }
        break;

      case eUnitTypeSpeed:
        fromTarget = speedToMKSMap.value(targetUnit.toLower(), NOFLOAT);
        if (fromTarget == NOFLOAT) {
          return false;
        }
        break;

      case eUnitTypeArea:
        fromTarget = areaToMKSMap.value(targetUnit.toLower(), NOFLOAT);
        if (fromTarget == NOFLOAT) {
          return false;
        }
        break;

      default:
        return false;
    }

    unit = targetUnit;
    value = value * toBase / fromTarget;
    return true;
  }
}

void IUnit::slope2string(qreal slope, QString& val, QString& unit) {
  if (slope == NOFLOAT) {
    val = "-";
    unit = "";
    return;
  }

  switch (slopeMode) {
    case eSlopeDegrees:
      val = QString::asprintf("%.1f", slope);
      unit = "°";
      break;

    case eSlopePercent:
      val = QString::asprintf("%.0f", qTan(qDegreesToRadians(slope)) * 100.0);
      unit = "%";
      break;
  }
}

qreal IUnit::slopeConvert(IUnit::slope_mode_e fromMode, qreal fromSlope) {
  qreal ret = NOFLOAT;
  if (fromMode == eSlopeDegrees) {
    ret = qTan(qDegreesToRadians(fromSlope)) * 100.0;
  } else if (fromMode == eSlopePercent) {
    ret = qAtan2(fromSlope, 100.0) * RAD_TO_DEG;
  }
  return ret;
}

void IUnit::slope2unit(qreal slope, qreal& val, QString& unit) {
  switch (slopeMode) {
    case eSlopeDegrees:
      val = slope;
      unit = "°";
      break;

    case eSlopePercent:
      val = qTan(qDegreesToRadians(slope)) * 100.0;
      unit = "%";
      break;
  }
}

void IUnit::setUnitType(type_e t, QObject* parent) {
  switch (t) {
    case eTypeMetric:
      new CUnitMetric(parent);
      break;

    case eTypeImperial:
      new CUnitImperial(parent);
      break;

    case eTypeNautic:
      new CUnitNautic(parent);
      break;

    case eTypeAviation:
      new CUnitAviation(parent);
      break;
  }

  SETTINGS;
  cfg.setValue("Units/type", t);
}

void IUnit::meter2speed(qreal meter, QString& val, QString& unit) const {
  if (meter == NOFLOAT) {
    val = "-";
    unit.clear();
    return;
  }

  val = QString::asprintf("%2.2f", meter * speedFactor);
  unit = speedUnit;
}

void IUnit::meter2speed(qreal meter, qreal& val, QString& unit) const {
  if (meter == NOFLOAT) {
    val = NOFLOAT;
    unit.clear();
    return;
  }

  val = meter * speedFactor;
  unit = speedUnit;
}

void IUnit::seconds2time(quint32 ttime, QString& val, QString& unit) const {
  if (ttime == 0) {
    val = "-";
    unit = "";
  } else {
    QTime time(0, 0, 0);
    quint32 days = ttime / 86400;

    time = time.addSecs(ttime);

    if (days) {
      val = QString("%1:").arg(days) + time.toString("HH:mm:ss");
      unit = "d";
    } else {
      val = time.toString("HH:mm:ss");
      unit = "h";
    }
  }
}

bool IUnit::parseTimestamp(const QString& time, QDateTime& datetime) {
  datetime = QDateTime::fromString(time, Qt::ISODateWithMs);
  return datetime.isValid();
}

QString IUnit::datetime2string(const QDateTime& time, time_format_e format, const QPointF& pos) {
  QTimeZone tz;

  tz_mode_e tmpMode = (pos != NOPOINTF) ? timeZoneMode : eTZLocal;

  switch (tmpMode) {
    case eTZUtc:
      tz = QTimeZone("UTC");
      break;

    case eTZLocal:
      tz = QTimeZone(QTimeZone::systemTimeZoneId());
      break;

    case eTZAuto:
      tz = QTimeZone(pos2timezone(pos));
      break;

    case eTZSelected:
      tz = QTimeZone(timeZone);
      break;
  }

  const QDateTime& tmp = time.toTimeZone(tz);
  // QLocale(), not QLocale::system(): --locale has to reach the timestamps too. Without the option
  // the default locale is the system one, so nothing changes for a normal run.
  const QLocale& locale = QLocale();

  switch (format) {
    case eTimeFormatLong:
      return locale.toString(tmp, locale.dateTimeFormat(useShortFormat ? QLocale::ShortFormat : QLocale::LongFormat));
    case eTimeFormatShort:
      return locale.toString(tmp, locale.dateTimeFormat(QLocale::ShortFormat));
    case eTimeFormatShortPlusSecs:
      return locale.toString(tmp, "yyyy-MM-dd hh:mm:ss");
    case eTimeFormatIso:
      return tmp.toString(Qt::ISODate);
    case eTimeFormatTime:
      return locale.toString(tmp, "hh:mm:ss");
  }

  return locale.toString(tmp, locale.dateTimeFormat(QLocale::LongFormat));
}

QByteArray IUnit::pos2timezone(const QPointF& pos) {
  static QImage imgTimezone = QPixmap(":/pics/timezones.png").toImage();

  // a bounding box centre across 180° has a longitude past 180°
  const qreal lon = std::remainder(pos.x() * RAD_TO_DEG, 360.0);
  // the image is 2048 x 1024 px: column 2048 is column 0 (180° = -180°), the poles stay on the edge rows
  int x = qRound(2048.0 / 360.0 * (180.0 + lon)) % 2048;
  int y = qBound(0, qRound(1024.0 / 180.0 * (90.0 - pos.y() * RAD_TO_DEG)), 1023);

  QRgb rgb = imgTimezone.pixel(x, y);

  if (qRed(rgb) == 0 && qGreen(rgb) == 0) {
    return "UTC";
  }

  int tz = ((qRed(rgb) & 248) << 1) + ((qGreen(rgb) >> 4) & 15);
  if (tz >= N_TIMEZONES) {
    return 0;
  }

  return tblTimezone[tz];
}

void IUnit::degToStr(const qreal& x, const qreal& y, QString& str) {
  if (x == NOFLOAT || y == NOFLOAT) {
    str = "-";
    return;
  }

  QString strLat, strLon;
  switch (coordFormat) {
    case eCoordFormat1:
    case eCoordFormat1T: {
      // Round to the printed thousandth of a minute before splitting off the
      // degrees, so that 59.9996' carries into the degrees instead of showing 60.000
      const qint64 thousandthsN = qRound64(qAbs(y) * 60000.0);
      const qint64 thousandthsE = qRound64(qAbs(x) * 60000.0);

      strLat = QString::asprintf("%02d°%06.3f'", int(thousandthsN / 60000), (thousandthsN % 60000) / 1000.0);
      strLon = QString::asprintf("%03d°%06.3f'", int(thousandthsE / 60000), (thousandthsE % 60000) / 1000.0);
      break;
    }

    case eCoordFormat2:
    case eCoordFormat2T: {
      strLat = QString::asprintf("%02.6f°", qAbs(y));
      strLon = QString::asprintf("%03.6f°", qAbs(x));
      break;
    }

    case eCoordFormat3:
    case eCoordFormat3T: {
      // Round to the printed hundredth of a second first, see above
      const qint64 hundredthsN = qRound64(qAbs(y) * 360000.0);
      const qint64 hundredthsE = qRound64(qAbs(x) * 360000.0);

      strLat = QString::asprintf("%02d°%02d'%05.2f\"", int(hundredthsN / 360000), int(hundredthsN / 6000 % 60),
                                 (hundredthsN % 6000) / 100.0);
      strLon = QString::asprintf("%03d°%02d'%05.2f\"", int(hundredthsE / 360000), int(hundredthsE / 6000 % 60),
                                 (hundredthsE % 6000) / 100.0);
      break;
    }
  }

  const QString& dirLat = (y < 0) ? "S" : "N";
  const QString& dirLon = (x < 0) ? "W" : "E";
  str = coordFormat > eCoordFormat3 ? strLat + dirLat + " " + strLon + dirLon : dirLat + strLat + " " + dirLon + strLon;
}

bool IUnit::validateCoordString(const QString& str, qreal& lon, qreal& lat, QString& msg) {
  {
    const QRegularExpressionMatch& match = reCoord1.match(str);
    if (match.hasMatch()) {
      bool signLat = match.captured(1) == "S";
      int degLat = match.captured(2).toInt();
      qreal minLat = match.captured(3).toDouble();

      GPS_Math_DegMin_To_Deg(signLat, degLat, minLat, lat);

      bool signLon = match.captured(4) == "W";
      int degLon = match.captured(5).toInt();
      qreal minLon = match.captured(6).toDouble();

      GPS_Math_DegMin_To_Deg(signLon, degLon, minLon, lon);
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord1T.match(str);
    if (match.hasMatch()) {
      int degLat = match.captured(1).toInt();
      qreal minLat = match.captured(2).toDouble();
      bool signLat = match.captured(3) == "S";

      GPS_Math_DegMin_To_Deg(signLat, degLat, minLat, lat);

      int degLon = match.captured(4).toInt();
      qreal minLon = match.captured(5).toDouble();
      bool signLon = match.captured(6) == "W";

      GPS_Math_DegMin_To_Deg(signLon, degLon, minLon, lon);
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord2.match(str);
    if (match.hasMatch()) {
      bool signLat = match.captured(1) == "S";
      qreal absLat = match.captured(2).toDouble();
      lat = signLat ? -absLat : absLat;

      bool signLon = match.captured(3) == "W";
      qreal absLon = match.captured(4).toDouble();
      lon = signLon ? -absLon : absLon;
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord2T.match(str);
    if (match.hasMatch()) {
      qreal absLat = match.captured(1).toDouble();
      bool signLat = match.captured(2) == "S";
      lat = signLat ? -absLat : absLat;

      qreal absLon = match.captured(3).toDouble();
      bool signLon = match.captured(4) == "W";
      lon = signLon ? -absLon : absLon;
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord3.match(str);
    if (match.hasMatch()) {
      bool signLat = match.captured(1) == "S";
      int degLat = match.captured(2).toInt();
      int minLat = match.captured(3).toInt();
      qreal secLat = match.captured(4).toFloat();

      GPS_Math_DegMinSec_To_Deg(signLat, degLat, minLat, secLat, lat);

      bool signLon = match.captured(5) == "W";
      int degLon = match.captured(6).toInt();
      int minLon = match.captured(7).toInt();
      qreal secLon = match.captured(8).toFloat();

      GPS_Math_DegMinSec_To_Deg(signLon, degLon, minLon, secLon, lon);
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord3T.match(str);
    if (match.hasMatch()) {
      int degLat = match.captured(1).toInt();
      int minLat = match.captured(2).toInt();
      qreal secLat = match.captured(3).toFloat();
      bool signLat = match.captured(4) == "S";

      GPS_Math_DegMinSec_To_Deg(signLat, degLat, minLat, secLat, lat);

      int degLon = match.captured(5).toInt();
      int minLon = match.captured(6).toInt();
      qreal secLon = match.captured(7).toFloat();
      bool signLon = match.captured(8) == "W";

      GPS_Math_DegMinSec_To_Deg(signLon, degLon, minLon, secLon, lon);
      return true;
    }
  }

  {
    const QRegularExpressionMatch& match = reCoord4.match(str);
    if (match.hasMatch()) {
      // replace typographic minus by hyphen minus
      lat = match.captured(1).replace("−", "-").toDouble();
      lon = match.captured(2).replace("−", "-").toDouble();
      return true;
    }
  }

  msg = tr("Invalid position.") % "\n" % tr("Valid formats");
  for (const QString& item : coordFormats) {
    msg += "\n• " % item;
  }
  msg += "\n" % tr("Valid values") % "\n• 0° ≤ ddd[.ddd] ≤ 90° N|S" % "\n• 0° ≤ ddd[.ddd] ≤ 180° W|E" %
         "\n• 0' ≤ mm[.mmm] < 60'" % "\n• 0\" ≤ ss[.ss] < 60\"";
  return false;
}

bool IUnit::strToDeg(const QString& str, qreal& lon, qreal& lat) {
  QString msg;
  bool isValid = validateCoordString(str, lon, lat, msg);
  if (!isValid) {
    QMessageBox::warning(CMainWindow::getBestWidgetForParent(), tr("Error"), msg, QMessageBox::Ok,
                         QMessageBox::NoButton);
  }
  return isValid;
}

QMap<QString, qreal> IUnit::timeToMKSMap = {
    {"s", 1.0}, {"min", 60.0}, {"h", 3600.0}, {"с", 1.0}, {"мин", 60.0}, {"ч", 3600.0},
};

QMap<QString, qreal> IUnit::distanceToMKSMap = {
    {"m", 1.0}, {"km", 1000.0}, {"mi", 1.0 / CUnitImperial::milePerMeter}, {"ft", 1.0 / CUnitImperial::footPerMeter},
    {"м", 1.0}, {"км", 1000.0},
};

QMap<QString, qreal> IUnit::speedToMKSMap = {
    {"m/s", 1.0},
    {"m/min", 1.0 / 60},
    {"m/h", 1.0 / 3600},
    {"km/s", 1000.0},
    {"km/min", 1000.0 / 60},
    {"km/h", 1000.0 / 3600},
    {"mi/s", 1.0 / CUnitImperial::milePerMeter},
    {"mi/min", 1.0 / (CUnitImperial::milePerMeter * 60)},
    {"mi/h", 1.0 / (CUnitImperial::milePerMeter * 3600)},
    {"ft/s", 1.0 / CUnitImperial::footPerMeter},
    {"ft/min", 1.0 / (CUnitImperial::footPerMeter * 60)},
    {"ft/h", 1.0 / (CUnitImperial::footPerMeter * 3600)},
    {"м/с", 1.0},
    {"м/мин", 1.0 / 60},
    {"м/ч", 1.0 / 3600},
    {"км/с", 1000.0},
    {"км/мин", 1000.0 / 60},
    {"км/ч", 1000.0 / 3600},
};

QMap<QString, qreal> IUnit::areaToMKSMap = {
    {"m²", 1.0},
    {"km²", 1000.0 * 1000},
    {"mi²", 1.0 / (CUnitImperial::milePerMeter * CUnitImperial::milePerMeter)},
    {"ft²", 1.0 / (CUnitImperial::footPerMeter * CUnitImperial::footPerMeter)},
    {"м²", 1.0},
    {"км²", 1000.0 * 1000},
};

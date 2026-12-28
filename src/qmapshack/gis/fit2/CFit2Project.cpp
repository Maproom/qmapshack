/**********************************************************************************************
    Copyright (C) 2025 Oliver Eichler <oliver.eichler@gmx.de>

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

#include "gis/fit2/CFit2Project.h"

#include <fit_decode.hpp>
#include <fit_mesg_broadcaster.hpp>
#include <fstream>

#include "CMainWindow.h"
#include "gis/CGisListWks.h"
#include "gis/trk/CGisItemTrk.h"

const QSet<std::string> CFit2Project::knownMessages = {"file_id",  "session",     "lap",         "event",
                                                       "activity", "record",      "device_info", "file_creator",
                                                       "course",   "course_point"};

// Garmin devices store waypoints ("locations") in Garmin/Locations/*.fit. File type and message are not part of the
// public FIT profile. The numbers are reverse engineered. They are taken from the FIT reader QMapShack had up to
// V1.17.1 (gis/fit/defs/fit_enums.h), and so is the scale of the altitude (gis/fit/defs/CFitProfileLookup.cpp).
// ExifTool has the same file type and message number (Garmin.pm).
static constexpr FIT_FILE kFileTypeLocations = 8;
static constexpr FIT_MESG_NUM kMesgNumLocation = 29;

enum location_field_e {
  eLocationFieldName = 0,
  eLocationFieldLat = 1,
  eLocationFieldLon = 2,
  eLocationFieldAltitude = 4,
  eLocationFieldComment = 6,
  eLocationFieldTimestamp = 253
};

CFit2Project::CFit2Project(QFile& file, const QString& filename, IDevice* parent)
    : IGisProject(eTypeFit, filename, parent) {
  if (file.isOpen()) {
    file.close();
  }
  loadFitFromFile(file.fileName(), false);

  setupName(QFileInfo(filename).completeBaseName().replace("_", " "));
}

CFit2Project::CFit2Project(const QString& filename, IDevice* parent) : IGisProject(eTypeFit, filename, parent) {
  loadFitFromFile(filename, false);
  setupName(QFileInfo(filename).completeBaseName().replace("_", " "));
}

CFit2Project::CFit2Project(const QString& filename, CGisListWks* parent) : IGisProject(eTypeFit, filename, parent) {
  loadFitFromFile(filename, false);
  setupName(QFileInfo(filename).completeBaseName().replace("_", " "));
}

void CFit2Project::loadFitFromFile(const QString& filename, bool showErrorMsg) {
  qDebug() << "---------" << filename << "---------";
  icon = QIcon("://icons/FitProject.svgt");
  blockUpdateItems(true);
  try {
    decodeFile(filename);
    markAsSaved();
    valid = true;
  } catch (const std::exception& e) {
    if (showErrorMsg) {
      QMessageBox::critical(CMainWindow::getBestWidgetForParent(), tr("Failed to load file %1...").arg(filename),
                            e.what(), QMessageBox::Abort);
    } else {
      qWarning() << "Failed to load FIT file:" << e.what();
    }
    valid = false;
  }

  sortItems();
  blockUpdateItems(false);
}

void CFit2Project::decodeFile(const QString& filename) {
  // if the file does not exist, the filename is assumed to be a name for a new project
  if (!QFile::exists(filename)) {
    IGisProject::filename.clear();
    setupName(filename);
    valid = true;
    return;
  }

  std::fstream file;
  file.open(filename.toStdString(), std::ios::in | std::ios::binary);
  if (!file.is_open()) {
    throw std::runtime_error(("Error opening file " + filename).toStdString());
  }

  fit::Decode decode;

  if (!decode.CheckIntegrity(file)) {
    qWarning() << "FIT file integrity failed. Attempting to decode...";
  }

  // Geeee, call the 90th to collect their old fashioned c++ code!
  // This is depressing.....
  fit::MesgBroadcaster mesgBroadcaster;
  mesgBroadcaster.AddListener((fit::FileIdMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::DeviceInfoMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::RecordMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::MesgListener&)*this);
  mesgBroadcaster.AddListener((fit::ActivityMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::SessionMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::LapMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::EventMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::FileCreatorMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::CourseMesgListener&)*this);
  mesgBroadcaster.AddListener((fit::CoursePointMesgListener&)*this);

  try {
    decode.Read(&file, &mesgBroadcaster, &mesgBroadcaster, nullptr);
  } catch (const fit::RuntimeException& e) {
    throw std::runtime_error((QStringLiteral("Exception decoding file: ") + e.what()).toStdString());
  }

  if (isLocationsFile) {
    readLocations(filename);
  }

  if (!segment.isEmpty()) {
    track.segs.append(segment);
    segment.pts.clear();
  }

  if (track.isEmpty()) {
    return;
  }

  if (track.name.isEmpty()) {
    track.name = IUnit::datetime2string(track.segs.first().pts.first().time, IUnit::eTimeFormatShort);
  }

  // Only for debugging
  // It's visualize start and endpt for each segment as trackinfopoint
  // qint32 i = 0;
  // for (CTrackData::trkseg_t& segment : track.segs) {
  //   segment.pts.first().desc = QString("Seg=%1 #=%2 First").arg(i).arg(segment.pts.count());
  //   segment.pts.last().desc = QString("Seg=%1 #=%2 Last").arg(i).arg(segment.pts.count());
  // }

  new CGisItemTrk(track, this);

  track = CTrackData();
}

template <typename T>
static QVariant readFitValue(QDataStream& in, T invalid) {
  T value = invalid;
  in >> value;
  return value == invalid ? QVariant() : QVariant::fromValue(value);
}

// The structure of the records is defined by the public FIT protocol (https://developer.garmin.com/fit/protocol/).
// fit::Decode in the SDK (fit_decode.cpp) reads the same structure. Only the content of the location message is not
// public, see kMesgNumLocation.
void CFit2Project::readLocations(const QString& filename) {
  struct field_t {
    quint8 num = 0;
    quint8 size = 0;
    quint8 type = 0;
  };
  struct definition_t {
    quint16 mesgNum = 0;
    QDataStream::ByteOrder byteOrder = QDataStream::LittleEndian;
    QList<field_t> fields;
  };

  QFile file(filename);
  if (!file.open(QIODevice::ReadOnly)) {
    throw std::runtime_error(("Error opening file " + filename).toStdString());
  }
  QDataStream in(&file);
  in.setByteOrder(QDataStream::LittleEndian);

  // file header: its size, 3 bytes with versions, size of all records
  quint8 headerSize = 0;
  quint32 dataSize = 0;
  in >> headerSize;
  in.skipRawData(3);
  in >> dataSize;
  file.seek(headerSize);

  // A definition is valid for all following data messages with the same local number, until it is replaced.
  QHash<quint8, definition_t> definitions;
  const qint64 end = qint64(headerSize) + dataSize;
  while (file.pos() < end && in.status() == QDataStream::Ok) {
    quint8 header = 0;
    in >> header;
    const bool hasTimeOffset = header & FIT_HDR_TIME_REC_BIT;  // compressed header, for data messages only
    definition_t& def = definitions[hasTimeOffset ? (header & FIT_HDR_TIME_TYPE_MASK) >> FIT_HDR_TIME_TYPE_SHIFT
                                                  : header & FIT_HDR_TYPE_MASK];

    if (!hasTimeOffset && (header & FIT_HDR_TYPE_DEF_BIT)) {
      quint8 arch = 0;
      in.skipRawData(1);
      in >> arch;
      def.byteOrder = arch == FIT_ARCH_ENDIAN_BIG ? QDataStream::BigEndian : QDataStream::LittleEndian;
      in.setByteOrder(def.byteOrder);
      in >> def.mesgNum;

      def.fields.clear();
      for (const bool isDevField : {false, true}) {
        quint8 numFields = 0;
        if (!isDevField || (header & FIT_HDR_DEV_FIELD_BIT)) {
          in >> numFields;
        }
        for (qint32 i = 0; i < numFields; i++) {
          field_t field;
          in >> field.num >> field.size >> field.type;
          if (isDevField) {
            field.type = FIT_BASE_TYPE_BYTE;  // the third value is an index, not a type
          }
          def.fields << field;
        }
      }
      continue;
    }

    in.setByteOrder(def.byteOrder);
    QHash<quint8, QVariant> mesg;
    for (const field_t& field : std::as_const(def.fields)) {
      const qint64 next = file.pos() + field.size;
      QVariant value;
      switch (field.type) {
        case FIT_BASE_TYPE_STRING:
          value = QString::fromUtf8(file.read(field.size).constData());
          break;
        case FIT_BASE_TYPE_SINT32:
          value = readFitValue<qint32>(in, FIT_SINT32_INVALID);
          break;
        case FIT_BASE_TYPE_UINT32:
          value = readFitValue<quint32>(in, FIT_UINT32_INVALID);
          break;
        case FIT_BASE_TYPE_UINT16:
          value = readFitValue<quint16>(in, FIT_UINT16_INVALID);
          break;
        default:
          break;
      }
      if (value.isValid()) {
        mesg[field.num] = value;
      }
      file.seek(next);
    }

    if (def.mesgNum == kMesgNumLocation) {
      readLocation(mesg);
    }
  }
}

void CFit2Project::readLocation(const QHash<quint8, QVariant>& mesg) {
  if (!mesg.contains(eLocationFieldLat) || !mesg.contains(eLocationFieldLon)) {
    return;
  }

  CGisItemWpt::wpt_t wpt;
  wpt.lat = semicircleToDegree(mesg[eLocationFieldLat].toInt());
  wpt.lon = semicircleToDegree(mesg[eLocationFieldLon].toInt());
  if (qAbs(wpt.lat) > 90) {
    return;  // corrupt data, the longitude can't exceed 180 degrees in semicircles
  }
  wpt.name = mesg[eLocationFieldName].toString();
  wpt.desc = mesg[eLocationFieldComment].toString();
  wpt.sym = "Default";
  if (mesg.contains(eLocationFieldTimestamp)) {
    wpt.time = dateTimeFromFitToQt(mesg[eLocationFieldTimestamp].toUInt());
  }
  if (mesg.contains(eLocationFieldAltitude)) {
    wpt.ele = qRound(mesg[eLocationFieldAltitude].toUInt() / 5.0 - 500);  // altitudes in FIT have scale 5, offset 500
  }
  new CGisItemWpt(wpt, this);
}

void CFit2Project::OnMesg(fit::Mesg& mesg) {
  // Currently not supported, can be used for debugging

  // if (knownMessages.contains(mesg.GetName())) {
  //   return;
  // }
  // qDebug() << "Mesg" << mesg.GetNumFields() << mesg.GetName();
  // for (int i = 0; i < mesg.GetNumFields(); i++) {
  //   fit::Field* field = mesg.GetFieldByIndex(i);
  //   qDebug() << "  " << field->GetName();
  // }
}

void CFit2Project::OnMesg(fit::FileIdMesg& mesg) {
  isLocationsFile = mesg.IsTypeValid() && mesg.GetType() == kFileTypeLocations;
}

void CFit2Project::OnMesg(fit::DeviceInfoMesg& mesg) {
  // Currently not supported
}

void CFit2Project::OnMesg(fit::RecordMesg& mesg) {
  CTrackData::trkpt_t trkpt;
  if (mesg.IsTimestampValid()) {
    trkpt.time = dateTimeFromFitToQt(mesg.GetTimestamp());
  }
  if (mesg.IsPositionLatValid() && mesg.IsPositionLongValid()) {
    trkpt.lon = semicircleToDegree(mesg.GetPositionLong());
    trkpt.lat = semicircleToDegree(mesg.GetPositionLat());

    trkpt.valid |= (trkpt.lat < -90) || (trkpt.lat > 90) || (trkpt.lon < -180) || (trkpt.lon > 180)
                       ? quint32(CTrackData::trkpt_t::eInvalidPos)
                       : quint32(CTrackData::trkpt_t::eValidPos);
  }
  if (mesg.IsAltitudeValid()) {
    trkpt.ele = mesg.GetAltitude();
  }
  if (mesg.IsEnhancedAltitudeValid()) {
    trkpt.ele = mesg.GetEnhancedAltitude();
  }
  if (mesg.IsSpeedValid()) {
    trkpt.extensions["speed"] = mesg.GetSpeed();
  }
  if (mesg.IsEnhancedSpeedValid()) {
    trkpt.extensions["speed"] = mesg.GetEnhancedSpeed();
  }
  if (mesg.IsEnhancedRespirationRateValid()) {
    trkpt.extensions["fit:respiration_rate"] = QVariant(mesg.GetEnhancedRespirationRate()).toInt();
  }

  if (mesg.IsTemperatureValid()) {
    trkpt.extensions["gpxtpx:TrackPointExtension|gpxtpx:atemp"] = mesg.GetTemperature();
  }
  if (mesg.IsHeartRateValid()) {
    trkpt.extensions["gpxtpx:TrackPointExtension|gpxtpx:hr"] = mesg.GetHeartRate();
  }
  if (mesg.IsCadenceValid()) {
    trkpt.extensions["gpxtpx:TrackPointExtension|gpxtpx:cad"] = mesg.GetCadence();
  }
  if (mesg.IsPowerValid()) {
    trkpt.extensions["gpxtpx:TrackPointExtension|gpxtpx:power"] = mesg.GetPower();
  }

  if (trkpt.isValid(CTrackData::trkpt_t::eValidPos)) {
    segment.pts.append(trkpt);
  } else {
    // qWarning() << "invalid track point in FIT record" << trkpt.time << trkpt << trkpt.ele << trkpt.extensions
    //            << "- skip";
  }
}

void CFit2Project::OnMesg(fit::ActivityMesg& mesg) {
  // Currently not supported
}

void CFit2Project::OnMesg(fit::SessionMesg& mesg) {
  QString comment = "<div><b>Device Activity Statistics:</b><br/>";
  QString val, unit;
  if (mesg.IsTotalElapsedTimeValid()) {
    IUnit::self().seconds2time(mesg.GetTotalElapsedTime(), val, unit);
    comment += tr("total elapsed time: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsTotalTimerTimeValid()) {
    IUnit::self().seconds2time(mesg.GetTotalTimerTime(), val, unit);
    comment += tr("total timer time: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsTotalDistanceValid()) {
    IUnit::self().meter2distance(mesg.GetTotalDistance(), val, unit);
    comment += tr("total distance: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsEnhancedMaxSpeedValid()) {
    IUnit::self().meter2speed(mesg.GetEnhancedMaxSpeed(), val, unit);
    comment += tr("enhanced max speed: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsEnhancedMinAltitudeValid()) {
    IUnit::self().meter2elevation(mesg.GetEnhancedMinAltitude(), val, unit);
    comment += tr("enhanced min altitude: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsEnhancedMaxAltitudeValid()) {
    IUnit::self().meter2elevation(mesg.GetEnhancedMaxAltitude(), val, unit);
    comment += tr("enhanced max altitude: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsTotalCaloriesValid()) {
    comment += tr("total calories: %1kcal<br/>").arg(mesg.GetTotalCalories());
  }

  if (mesg.GetTotalAscent()) {
    IUnit::self().meter2elevation(mesg.GetTotalAscent(), val, unit);
    comment += tr("total ascent: %1%2<br/>").arg(val, unit);
  }

  if (mesg.GetTotalDescent()) {
    IUnit::self().meter2elevation(mesg.GetTotalDescent(), val, unit);
    comment += tr("total descent: %1%2<br/>").arg(val, unit);
  }

  if (mesg.IsNumLapsValid()) {
    comment += tr("number of laps: %1<br/>").arg(mesg.GetNumLaps());
  }
  comment += "</div>";

  track.cmt = comment;
}

void CFit2Project::OnMesg(fit::LapMesg& mesg) {
  // Currently not supported
}

void CFit2Project::OnMesg(fit::EventMesg& mesg) {
  if (mesg.IsEventValid() && mesg.IsEventTypeValid()) {
    if (mesg.GetEvent() == FIT_EVENT_TIMER) {
      switch (mesg.GetEventType()) {
        case FIT_EVENT_TYPE_STOP:
        case FIT_EVENT_TYPE_STOP_ALL:
          if (!segment.isEmpty()) {
            track.segs.append(segment);
            segment.pts.clear();
          }
          break;
      }
    }
  }
}

void CFit2Project::OnMesg(fit::FileCreatorMesg& mesg) {
  // Currently not supported
}

void CFit2Project::OnMesg(fit::CourseMesg& mesg) {
  if (mesg.IsNameValid()) {
    track.name = QString::fromStdWString(mesg.GetName());
  }
}

constexpr int kNumKnownSymbols = 26;
const QString wptIconNames[kNumKnownSymbols]{
    "Flag, Blue",   "Summit",     "Valley",   "Water",       "Food",        "Danger",      "Left",
    "Right",        "Straight",   "FirstAid", "4thCategory", "3rdCategory", "2ndCategory", "1stCategory",
    "HorsCategory", "Sprint",     "LeftFork", "RightFork",   "MiddleFork",  "SlightLeft",  "SharpLeft",
    "SlightRight",  "SharpRight", "UTurn",    "Start",       "End"};

void CFit2Project::OnMesg(fit::CoursePointMesg& mesg) {
  // qDebug() << mesg.GetName() << dateTimeFromFitToQt(mesg.GetTimestamp()) << mesg.GetType();
  CGisItemWpt::wpt_t wpt;
  if (mesg.IsNameValid()) {
    wpt.name = QString::fromStdWString(mesg.GetName());
  }
  if (mesg.IsTimestampValid()) {
    wpt.time = dateTimeFromFitToQt(mesg.GetTimestamp());
  }
  if (mesg.IsTypeValid() && mesg.GetType() < kNumKnownSymbols) {
    wpt.sym = wptIconNames[mesg.GetType()];
  } else {
    wpt.sym = "City (Small)";
  }
  if (mesg.IsPositionLatValid() && mesg.IsPositionLongValid()) {
    wpt.lon = semicircleToDegree(mesg.GetPositionLong());
    wpt.lat = semicircleToDegree(mesg.GetPositionLat());
  }
  if ((wpt.lat >= -90) || (wpt.lat <= 90) || (wpt.lon >= -180) || (wpt.lon <= 180)) {
    new CGisItemWpt(wpt, this);
  }
}

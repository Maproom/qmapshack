/**********************************************************************************************
    Copyright (C) 2006-2007 Oliver Eichler <oliver.eichler@gmx.de>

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

   Garmin and MapSource are registered trademarks or trademarks of Garmin Ltd.
   or one of its subsidiaries.

   This source is based on John Mechalas documentation "Garmin IMG File Format" found
   at sourceforge. The missing bits and error were rectified by the source code of
   Konstantin Galichsky (kg@geopainting.com), http://www.geopainting.com

**********************************************************************************************/
#include "CGarminPolygon.h"

#include <assert.h>

#include <algorithm>

#include "CGarminMarine.h"
#include "CGarminPoint.h"
#include "Garmin.h"
#include "IGarminStrTbl.h"
#include "helpers/Platform.h"
#include "units/IUnit.h"

#undef DEBUG_SHOW_POLY_DATA
#undef DEBUG_SHOW_POLY2_DATA
#undef DEBUG_SHOW_POLY_PTS

struct sign_info_t {
  quint32 sign_info_bits = 2;
  bool x_has_sign = true;
  bool nx = false;
  bool y_has_sign = true;
  bool ny = false;
};

quint32 CGarminPolygon::cnt = 0;
qint32 CGarminPolygon::maxVecSize = 0;

quint32 CGarminPolygon::decode(qint32 iCenterLon, qint32 iCenterLat, quint32 shift, bool line, const quint8* pData,
                               const quint8* pEnd) {
  quint32 bytes_total = 10;
  // bitstream has a two byte length
  bool two_byte_len;
  // coordinates use extra bit - ??? have never seen it
  bool extra_bit;
  // bitstream length
  quint16 bs_len = 0;
  // base bit size info for coordinates
  quint8 bs_info;
  // bits per x coord.
  quint32 bx;
  // bits per y coord.
  quint32 by;

  const quint8* const pStart = pData;

  labels.clear();
  coords.resize(0);
  coords.reserve(maxVecSize);

  /* poly_type

      for polylines:
      bit 0..5    type
      bit 6       direction
      for polygons:
      bit 0..6    type

      bit 7       bitstream_len is two bytes (true)
   */
  type = *pData++;

  two_byte_len = type & 0x80;
  if (line) {
    direction = (type & 0x40);
    type &= 0x3F;
  } else {
    type &= 0x7F;
  }

  /* label info
      bit 0..21   off set into LBL section
      bit 22      use extra bit for coordinates
      bit 23      use label data of NET section
   */
  lbl_info = gar_ptr_load(uint24_t, pData);
  lbl_in_NET = lbl_info & 0x800000;
  extra_bit = lbl_info & 0x400000;
  lbl_info = lbl_info & 0x3FFFFF;

  pData += 3;

  //     qDebug() << Qt::hex << lbl_in_NET << extra_bit << lbl_info;

  // delta longitude and latitude
  dLng = gar_ptr_load(uint16_t, pData);
  pData += 2;
  dLat = gar_ptr_load(uint16_t, pData);
  pData += 2;

  // bitstream length
  if (two_byte_len) {
    bs_len = gar_ptr_load(uint16_t, pData);
    pData += 2;
    bytes_total += bs_len + 1;
  } else {
#if (Q_BYTE_ORDER == Q_LITTLE_ENDIAN)
    (quint8&)bs_len = *pData++;
#else
    bs_len = *pData++;
#endif
    bytes_total += bs_len;
  }

  if (pEnd && ((pStart + bytes_total) > pEnd)) {
    return bytes_total;
  }

  /* bitstream info
      bit 0..3    base bits longitude
      bit 4..7    base bits latitude
   */
  bs_info = *pData++;

  // if(extra_bit) qWarning("extrabit");

#ifdef DEBUG_SHOW_POLY_DATA
  qDebug() << "type:      " << type << Qt::hex << tmpType;
  qDebug() << "two byte:  " << two_byte_len;
  qDebug() << "extra bit: " << extra_bit;
  qDebug() << "dLng:      " << dLng;
  qDebug() << "dLat:      " << dLat;
  qDebug() << "len:       " << bs_len;
  qDebug() << "info:      " << Qt::hex << bs_info;
  qDebug() << "1st byte:  " << Qt::hex << *pData;
  qDebug() << "bytes total" << bytes_total;
#endif  // DEBUG_SHOW_POLY_DATA

  sign_info_t signinfo;
  bits_per_coord(bs_info, *pData, bx, by, signinfo, false);

  CShiftReg sr(pData, bs_len, bx, by, extra_bit, signinfo);
  qint32 x1, y1, x = 0, y = 0;

  bool isNegative = (iCenterLon >= 0x800000);
  // first point
  x1 = ((qint32)dLng << shift) + iCenterLon;
  y1 = ((qint32)dLat << shift) + iCenterLat;

  if (x1 >= 0x800000 && !isNegative) {
    x1 = 0x7fffff;
  }

  coords << QPointF(GARMIN_RAD(x1), GARMIN_RAD(y1));

  // next points
  while (sr.get(x, y)) {
    x1 += (x << shift);
    y1 += (y << shift);

    if (x1 >= 0x800000 && !isNegative) {
      x1 = 0x7fffff;
    }

    coords << QPointF(GARMIN_RAD(x1), GARMIN_RAD(y1));
  }

  id = cnt++;
  //     qDebug() << "<<<" << id;

  if (maxVecSize < coords.size()) {
    maxVecSize = coords.size();
  }
  if (coords.size() * 1.2 < maxVecSize) {
    coords.squeeze();
  }

  pixel = coords;

  return bytes_total;
}

quint32 CGarminPolygon::decode2(qint32 iCenterLon, qint32 iCenterLat, quint32 shift, bool line, const quint8* pData,
                                const quint8* pEnd) {
  quint32 bytes_total = 6;
  // bitstream length
  quint16 bs_len = 0;
  // type and subtype
  quint32 subtype;
  // base bit size info for coordinates
  quint8 bs_info;
  // bits per x coord.
  quint32 bx;
  // bits per y coord.
  quint32 by;

  const quint8* const pStart = pData;

  labels.clear();
  coords.resize(0);
  coords.reserve(maxVecSize);
  // an extended line's label is never in NET
  lbl_in_NET = false;
  lbl_info = 0;
  pixel.clear();
  extra.clear();

  // a line cut off by the section's end keeps no points
  if (pEnd - pStart < 7 || (!(pStart[6] & 0x1) && pEnd - pStart < 8)) {
    return pEnd - pStart;
  }

  type = *pData++;
  subtype = *pData++;

  type = 0x10000 + (quint16(type) << 8) + (subtype & 0x1f);
  hasV2Label = subtype & 0x20;
  // delta longitude and latitude
  dLng = gar_ptr_load(uint16_t, pData);
  pData += 2;
  dLat = gar_ptr_load(uint16_t, pData);
  pData += 2;

  if ((*pData & 0x1) == 0) {
    bs_len = gar_ptr_load(uint16_t, pData);
    bs_len = (bs_len >> 2) - 1;
    pData += 2;
    bytes_total += 2;
  } else {
    bs_len = ((*pData) >> 1) - 1;
    pData += 1;
    bytes_total += 1;
  }

  bytes_total += bs_len + 1;
  if (subtype & 0x20) {
    bytes_total += 3;
  }
  if (((quint32)(pEnd - pStart)) < bytes_total) {
    return pEnd - pStart;
  }

  bs_info = *pData++;

#ifdef DEBUG_SHOW_POLY2_DATA
  qDebug() << "type:      " << type << Qt::hex << type;
  qDebug() << "dLng:      " << dLng;
  qDebug() << "dLat:      " << dLat;
  qDebug() << "len:       " << bs_len;
  qDebug() << "info:      " << Qt::hex << bs_info;
  qDebug() << "1st byte:  " << Qt::hex << *pData;
  qDebug() << "bytes total" << bytes_total;
#endif  // DEBUG_SHOW_POLY_DATA

  sign_info_t signinfo;
  bits_per_coord(bs_info, *pData, bx, by, signinfo, true);

  //     qDebug() << ">>" << bs_len << bytes_total << (pEnd - pStart);

  CShiftReg sr(pData, bs_len, bx, by, false, signinfo);
  qint32 x1, y1, x = 0, y = 0;

  bool isNegative = (iCenterLon >= 0x800000);
  // first point
  x1 = ((qint32)dLng << shift) + iCenterLon;
  y1 = ((qint32)dLat << shift) + iCenterLat;

  if (x1 >= 0x800000 && !isNegative) {
    x1 = 0x7fffff;
  }

  coords << QPointF(GARMIN_RAD(x1), GARMIN_RAD(y1));

  // next points
  while (sr.get(x, y)) {
    x1 += (x << shift);
    y1 += (y << shift);

    if (x1 >= 0x800000 && !isNegative) {
      x1 = 0x7fffff;
    }

    //        xy.u = GARMIN_RAD(x1);
    //        xy.v = GARMIN_RAD(y1);

    //        if(qAbs(xy.v) > 2*M_PI || qAbs(xy.u) > 2*M_PI)
    //        {
    //            qDebug() << "bam";
    //            qDebug() << xy.u << xy.v << pStart << pEnd << (pEnd - pStart) << (cnt + 1) << line;
    //            //assert(0);
    //        }
    // #ifdef DEBUG_SHOW_POLY_PTS
    //        qDebug() << xy.u << xy.v << (RAD_TO_DEG * xy.u) << (RAD_TO_DEG * xy.v);
    // #endif
    coords << QPointF(GARMIN_RAD(x1), GARMIN_RAD(y1));
  }

  if (hasV2Label) {
    quint32 offset = gar_ptr_load(uint24_t, pData + bs_len);
    lbl_info = offset & 0x3FFFFF;
  } else {
    lbl_info = 0;
  }

  if (subtype & 0x80) {
    const quint32 size = garminExtraDataSize(pStart + bytes_total, pEnd);
    if (size == 0) {
      // unknown form: the rest of the section cannot be read
      bytes_total = pEnd - pStart;
    } else {
      extra = QByteArray(reinterpret_cast<const char*>(pStart + bytes_total), size);
      bytes_total += size;
    }
  }

  id = cnt++;
  //     qDebug() << "<<<" << id;

  if (maxVecSize < coords.size()) {
    maxVecSize = coords.size();
  }
  if (coords.size() * 1.2 < maxVecSize) {
    coords.squeeze();
  }

  pixel = coords;

  return bytes_total;
}

void CGarminPolygon::bits_per_coord(quint8 base, quint8 bfirst, quint32& bx, quint32& by, sign_info_t& signinfo,
                                    bool isVer2) {
  bool x_sign_same, y_sign_same;

  quint8 mask = 0x1;

  //     x_sign_same = bfirst & 0x1;
  x_sign_same = bfirst & mask;
  mask <<= 1;

  if (x_sign_same) {
    signinfo.x_has_sign = false;
    //         signinfo.nx         = bfirst & 0x2;
    signinfo.nx = bfirst & mask;
    mask <<= 1;
    ++signinfo.sign_info_bits;
  } else {
    signinfo.x_has_sign = true;
  }
  bx = bits_per_coord(base & 0x0F, signinfo.x_has_sign);

  //     y_sign_same = x_sign_same ? (bfirst & 0x04) : (bfirst & 0x02);
  y_sign_same = bfirst & mask;
  mask <<= 1;

  if (y_sign_same) {
    signinfo.y_has_sign = false;
    //         signinfo.ny         = x_sign_same ? bfirst & 0x08 : bfirst & 0x04;
    signinfo.ny = bfirst & mask;
    mask <<= 1;
    ++signinfo.sign_info_bits;
  } else {
    signinfo.y_has_sign = true;
  }

  by = bits_per_coord((base >> 4) & 0x0F, signinfo.y_has_sign);

  // Determine extra bits.
  if (isVer2) {
    ++signinfo.sign_info_bits;
    if (bfirst & mask) {
      //             qDebug() << "V2";
      ++bx;
      ++by;
    }
  }
}

QString CGarminPolygon::getLabelText() const {
  QString str;

  switch (type) {
    case 0x23:  //< "Minor depth contour"
    case 0x20:  //< "Minor land contour"
    case 0x24:  //< "Intermediate depth contour"
    case 0x21:  //< "Intermediate land contour"
    case 0x25:  //< "Major depth contour"
    case 0x22:  //< "Major land contour"
    {
      // a contour's label is its height in feet as a plain number
      bool ok = false;
      const qreal feet = labels.isEmpty() ? 0 : IGarminStrTbl::displayText(labels.first()).toDouble(&ok);
      if (ok) {
        QString val, unit;
        IUnit::self().feet2elevation(feet, val, unit);
        str = val + " " + unit;
      } else if (!labels.isEmpty()) {
        str = IGarminStrTbl::displayText(labels.first()).simplified();
      }
    } break;

    default:
      str = labels.isEmpty() ? QString() : IGarminStrTbl::displayText(labels.first()).simplified();
  }

  return str;
}

QString CGarminPolygon::getShortText() const {
  if (labels.isEmpty()) {
    return QString();
  }
  switch (type) {
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
      // contours: their height
      return getLabelText();

    default:
      return IGarminStrTbl::shortText(labels.first()).simplified();
  }
}

QString CGarminPolygon::getInfoText() const {
  QStringList shown;
  return getInfoText(shown);
}

QString CGarminPolygon::getInfoText(QStringList& shown) const {
  QStringList texts;
  if (labels.size() < 2) {
    const QString t = getLabelText();
    if (!t.isEmpty()) {
      texts << t;
    }
  } else {
    for (const QString& label : labels) {
      const QString t = IGarminStrTbl::displayText(label).simplified();
      if (!t.isEmpty()) {
        texts << t;
      }
    }
  }
  texts = withoutRepeats(texts, shown);
  shown << texts;
  const QString text = texts.join(", ");

  const QString marine = getMarineText(true);
  if (marine.isEmpty()) {
    return text;
  }
  return text.isEmpty() ? marine : text + "\n" + marine;
}

/** True if @p part is in @p text with no letter or digit right before or after it. */
static bool containsWords(const QString& text, const QString& part) {
  for (qsizetype i = text.indexOf(part); i >= 0; i = text.indexOf(part, i + 1)) {
    const qsizetype end = i + part.size();
    if ((i == 0 || !text[i - 1].isLetterOrNumber()) && (end == text.size() || !text[end].isLetterOrNumber())) {
      return true;
    }
  }
  return false;
}

QStringList CGarminPolygon::withoutRepeats(const QStringList& texts, const QStringList& shown) {
  QStringList result;
  for (qsizetype i = 0; i < texts.size(); ++i) {
    const QString& text = texts[i];
    bool repeated = std::any_of(shown.begin(), shown.end(), [&](const QString& s) { return containsWords(s, text); });
    for (qsizetype j = 0; j < texts.size() && !repeated; ++j) {
      const QString& other = texts[j];
      repeated = (other == text) ? j < i : (j != i && containsWords(other, text));
    }
    if (!repeated) {
      result << text;
    }
  }
  return result;
}

QString CGarminPolygon::getMarineText(bool line) const {
  const CGarminMarine::Kind kind = line ? CGarminMarine::Kind::eLine : CGarminMarine::Kind::ePolygon;
  const CGarminMarine marine = CGarminMarine::decode(type, kind, extra);
  if (!marine.depth.valid) {
    return QString();
  }
  const QString value = CGarminPoint::distanceText(marine.depth);
  return CGarminMarine::isHeight(type, kind) ? tr("Height: %1").arg(value) : tr("Depth: %1").arg(value);
}

// extract bits per coordinate
int CGarminPolygon::bits_per_coord(quint8 base, bool is_signed) {
  int n = 2;

  if (base <= 9) {
    n += base;
  } else {
    n += (2 * base - 9);
  }

  if (is_signed) {
    ++n;
  }
  return n;
}

CShiftReg::CShiftReg(const quint8* pData, quint32 n, quint32 bx, quint32 by, bool extra_bit, sign_info_t& si)
    : reg(0),
      pData(pData),
      bytes(n),
      xmask(0xFFFFFFFF),
      ymask(0xFFFFFFFF),
      xsign(1),
      ysign(1),
      xsign2(2),
      ysign2(2),
      bits(0),
      bits_per_x(bx),
      bits_per_y(by),
      bits_per_coord(bx + by + (extra_bit ? 1 : 0)),
      sinfo(si),
      extraBit(extra_bit) {
  // create bit masks
  xmask = (xmask << (32 - bx)) >> (32 - bx);
  ymask = (ymask << (32 - by)) >> (32 - by);

  xsign <<= (bits_per_x - 1);
  ysign <<= (bits_per_y - 1);
  xsign2 = xsign << 1;
  ysign2 = ysign << 1;

  // add sufficient bytes for the first coord. pair
  fill(bits_per_coord + si.sign_info_bits);

  // get rid of sign setup bytes
  reg >>= si.sign_info_bits;
  bits -= si.sign_info_bits;
}

bool CShiftReg::get(qint32& x, qint32& y) {
  x = y = 0;
  if (bits < (bits_per_coord)) {
    return false;
  }

  // don't know what to do with it -> skip extra bit
  if (extraBit) {
    reg >>= 1;
    bits -= 1;
  }

  if (sinfo.x_has_sign) {
    qint32 tmp = 0;
    while (1) {
      tmp = reg & xmask;
      if (tmp != xsign) {
        break;
      }
      x += tmp - 1;
      reg >>= bits_per_x;
      bits -= bits_per_x;
      fill(bits_per_y + bits_per_x);
    }
    if (tmp < xsign) {
      x += tmp;
    } else {
      x = tmp - (xsign2)-x;
    }
  } else {
    x = reg & xmask;
    if (sinfo.nx) {
      x = -x;
    }
  }
  reg >>= bits_per_x;
  bits -= bits_per_x;

  // take y coord., add sign if necessary, shift register by bits per y coord.
  if (sinfo.y_has_sign) {
    qint32 tmp = 0;
    while (1) {
      tmp = reg & ymask;
      if (tmp != ysign) {
        break;
      }
      y += tmp - 1;
      reg >>= bits_per_y;
      bits -= bits_per_y;
      fill(bits_per_y);
    }
    if (tmp < ysign) {
      y += tmp;
    } else {
      y = tmp - (ysign2)-y;
    }
  } else {
    y = reg & ymask;
    if (sinfo.ny) {
      y = -y;
    }
  }
  reg >>= bits_per_y;
  bits -= bits_per_y;

  // fill register until it has enough bits for one coord. pair again
  fill(bits_per_coord);
  return true;
}

void CShiftReg::fill(quint32 b) {
  quint64 tmp = 0;
  while ((bits < b) && bytes) {
#if (Q_BYTE_ORDER == Q_LITTLE_ENDIAN)
    (quint8&)tmp = *pData++;
#else
    tmp = *pData++;
#endif
    --bytes;

    reg |= tmp << bits;
    bits += 8;
  }
}

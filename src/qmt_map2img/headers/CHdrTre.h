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

#include "headers/IHdrSubfile.h"

class CTre1;
class CTre2;
class CTre3;
class CTre7;
class CTre8;
class CSection;

class CHdrTre : public IHdrSubfile {
 public:
  CHdrTre();
  virtual ~CHdrTre() = default;

  void write(std::ostream& file) override;

  void setTr1(CTre1& section);
  void setTr2(CTre2& section);
  void setTr3(CTre3& section);
  void setTr4(CSection& section);
  void setTr5(CSection& section);
  void setTr6(CSection& section);
  void setTr7(CTre7& section);
  void setTr8(CTre8& section);
  void setTr9(CSection& section);
  void setTr10(CSection& section);

  uint8_t* key() { return data_.key; }

  void setBoundary(double northbound, double eastbound, double southbound, double westbound);
  void setMapId(const std::string& str);
  uint32_t mapId() const { return data_.map_id; }
  void setDrawPriority(uint8_t priority) { data_.render_prio[0] = priority; }
  void setNumExtPolygons(uint16_t n) { data_.polyg2_types_num = n; }

 protected:
#pragma pack(1)
  struct data_t {
    uint24_t northbound = {0};   ///< 0x00000015 .. 0x00000017
    uint24_t eastbound = {0};    ///< 0x00000018 .. 0x0000001A
    uint24_t southbound = {0};   ///< 0x0000001B .. 0x0000001D
    uint24_t westbound = {0};    ///< 0x0000001E .. 0x00000020
    uint32_t tre1_offset = 0;    ///< 0x00000021 .. 0x00000024
    uint32_t tre1_size = 0;      ///< 0x00000025 .. 0x00000028
    uint32_t tre2_offset = 0;    ///< 0x00000029 .. 0x0000002C
    uint32_t tre2_size = 0;      ///< 0x0000002D .. 0x00000030
    uint32_t tre3_offset = 0;    ///< 0x00000031 .. 0x00000034
    uint32_t tre3_size = 0;      ///< 0x00000035 .. 0x00000038
    uint16_t tre3_rec_size = 0;  ///< 0x00000039 .. 0x0000003A
    uint8_t byte0x0000003B_0x0000003E[4] = {0};
    uint8_t POI_flags = 0x01;                ///< 0x0000003F
    uint24_t render_prio = {0x14, 0, 0x10};  ///< 0x00000040 .. 0x00000042  // 0x0014
    uint8_t byte0x00000043_0x00000049[7] = {0x01, 0x08, 0x24, 0x00, 0x01, 0x00, 0x00};
    uint32_t tre4_offset = 0;    ///< 0x0000004A .. 0x0000004D
    uint32_t tre4_size = 0;      ///< 0x0000004E .. 0x00000051
    uint16_t tre4_rec_size = 0;  ///< 0x00000052 .. 0x00000053
    uint8_t byte0x00000054_0x00000057[4] = {0};
    uint32_t tre5_offset = 0;    ///< 0x00000058 .. 0x0000005B
    uint32_t tre5_size = 0;      ///< 0x0000005C .. 0x0000005F
    uint16_t tre5_rec_size = 0;  ///< 0x00000060 .. 0x00000061
    uint8_t byte0x00000062_0x00000065[4] = {0};
    uint32_t tre6_offset = 0;    ///< 0x00000066 .. 0x00000069
    uint32_t tre6_size = 0;      ///< 0x0000006A .. 0x0000006D
    uint16_t tre6_rec_size = 0;  ///< 0x0000006E .. 0x0000006F
    uint8_t byte0x00000070_0x00000073[4] = {0};
    /*-----------------------------------------------------*/
    uint32_t map_id = 0;  ///< 0x00000074 .. 0x00000077
    uint8_t byte0x00000078_0x0000007B[4] = {0};
    // Object groups V2 (CTreGroup2).
    uint32_t tre7_offset = 0;                                         ///< 0x0000007C .. 0x0000007F  //Groups2Offset
    uint32_t tre7_size = 0;                                           ///< 0x00000080 .. 0x00000083  //dwGroups2Length
    uint16_t tre7_rec_size = 0;                                       ///< 0x00000084 .. 0x00000085  //wGroup2RecSize
    uint8_t byte0x00000086_0x00000089[4] = {0x81, 0x04, 0x00, 0x00};  // TRE7 magic
    // Order: polyline, polygon, POI; each sorted by type (1 type 1 levels 1 subtype)
    uint32_t tre8_offset = 0;       ///< 0x0000008A .. 0x0000008D
    uint32_t tre8_size = 0;         ///< 0x0000008E .. 0x00000091
    uint16_t tre8_rec_size = 0;     ///< 0x00000092 .. 0x00000093
    uint16_t polyl2_types_num = 0;  ///< 0x00000094 .. 0x00000095
    uint16_t polyg2_types_num = 0;  ///< 0x00000096 .. 0x00000097
    uint16_t poi2_types_num = 0;    ///< 0x00000098 .. 0x00000099

    /*-----------------------------------------------------*/
    uint8_t key[16] = {0};  ///< 0x0000009A .. 0x000000A5
    uint8_t byte0x000000AA_0x000000AD[4] = {0};
    uint32_t tre9_offset;    ///< 0x000000AE .. 0x000000B1
    uint32_t tre9_size;      ///< 0x000000B2 .. 0x000000B5
    uint16_t tre9_rec_size;  ///< 0x000000B6 .. 0x000000B7
    uint8_t byte0x000000B8_0x000000BB[4] = {0};
    uint32_t tre10_offset;    ///< 0x000000BC .. 0x000000BF
    uint32_t tre10_size;      ///< 0x000000C0 .. 0x000000C3
    uint16_t tre10_rec_size;  ///< 0x000000C4 .. 0x000000C5
    uint8_t byte0x000000C6_0x000000CE[9] = {0};
    uint32_t map_number;  ///< 0x00000CF .. 0x000000D2  // map number as hex
  };
#ifdef WIN32
#pragma pack()
#else
#pragma pack(0)
#endif
  data_t data_;
};

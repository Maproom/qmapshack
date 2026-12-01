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

#include <cstdint>
#include <ostream>
#include <string>

class CHdrGmapsupp {
 public:
  CHdrGmapsupp();
  virtual ~CHdrGmapsupp() = default;

  uint32_t blocksize() const;
  uint32_t offsetFAT() const { return data_.offsetFAT * 0x200; }
  void setDescription(const std::string& str);
  void setBlockcount(uint32_t count);

  void write(std::ostream& file);

  uint32_t hash() const;

 protected:
  void writeSizeValues(int blockSize);
#pragma pack(1)
  struct data_t {
    uint8_t xorByte = 0;  ///< 0x00000000
    uint8_t byte0x00000001_0x00000007[7] = {0};
    uint16_t version = 2;  ///< 0x00000008
    uint8_t upMonth = 0;   ///< 0x0000000A
    uint8_t upYear = 0;    ///< 0x0000000B
    uint8_t byte0x0000000C_0x0000000D[2] = {0};
    uint8_t supp = 0;                                                ///< 0x0000000E
    uint8_t checksum = 0;                                            ///< 0x0000000F
    char signature[7] = {0x44, 0x53, 0x4B, 0x49, 0x4D, 0x47, 0x00};  ///< 0x00000010 .. 0x00000016
    uint8_t byte0x00000017 = 0x2;
    uint16_t sectors1 = 0;   ///< 0x00000018 .. 0x00000019
    uint16_t heads1 = 0;     ///< 0x0000001A .. 0x0000001B
    uint16_t cylinders = 0;  ///< 0x0000001C .. 0x0000001D
    uint8_t byte0x0000001E_0x000000038[27] = {0};
    int16_t year = 0;      ///< 0x00000039 .. 0x0000003A
    int8_t month = 0;      ///< 0x0000003B
    int8_t day = 0;        ///< 0x0000003C
    int8_t hour = 0;       ///< 0x0000003D
    int8_t minute = 0;     ///< 0x0000003E
    int8_t second = 0;     ///< 0x0000003F
    int8_t offsetFAT = 2;  ///< 0x00000040 offset of the FAT in multiple of 0x200
    char identifier[7] = {0x47, 0x41, 0x52, 0x4D, 0x49, 0x4E, 0x00};  ///< 0x00000041 .. 0x00000047
    uint8_t byte0x00000048 = 0;
    char desc1[20] = {0x20};  ///< 0x00000049 .. 0x0000005C
    uint16_t heads2 = 0;      ///< 0x0000005D .. 0x0000005E
    uint16_t sectors2 = 0;    ///< 0x0000005F .. 0x00000060
    uint8_t e1 = 9;           ///< 0x00000061
    uint8_t e2 = 7;           ///< 0x00000062
    uint16_t nBlocks1 = 0;    ///< 0x00000063 .. 0x00000064
    char desc2[30] = {0x20};  ///< 0x00000065 .. 0x00000082
    uint8_t byte0x00000083_0x000001BE[0x13C] = {0};
    uint8_t startHead = 0;      ///< 0x000001BF
    uint8_t startSector = 1;    ///< 0x000001C0
    uint8_t startCylinder = 0;  ///< 0x000001C1
    uint8_t systemType = 0;     ///< 0x000001C2
    uint8_t endHead = 0;        ///< 0x000001C3
    uint8_t endSector = 0;      ///< 0x000001C4
    uint8_t endCylinder = 0;    ///< 0x000001C5
    uint32_t relSectors = 0;    ///< 0x000001C6..0x000001C9
    uint32_t nSectors = 0;      ///< 0x000001CA .. 0x000001CD
    uint8_t byte0x0000001CE_0x000001FD[0x30] = {0};
    uint16_t terminator = 0xAA55;  ///< 0x000001FE .. 0x000001FF
    uint8_t byte0x000000200_0x00000FFF[0xE00] = {0};

    uint32_t blocksize() const { return 1 << (e1 + e2); }
  };
#ifdef WIN32
#pragma pack()
#else
#pragma pack(0)
#endif

  data_t data_;
  int numBlocks = 0;
};

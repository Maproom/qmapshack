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
#include <filesystem>
#include <ostream>
#include <vector>

class CFatBlock {
 public:
  CFatBlock();
  CFatBlock(const std::filesystem::path& path);
  virtual ~CFatBlock() = default;

  static uint32_t size() { return sizeof(data_t); }
  /** @brief Start a new IMG: set its block size and number its blocks from 0. */
  static void setBlocksize(uint32_t size) {
    blocksize_ = size;
    blockcount_ = 0;
  }
  static uint32_t blockcount() { return blockcount_; }
  /** @brief Number of FAT entries the file needs: one per 240 blocks, at least one. */
  uint32_t parts() const;
  void enumerate();
  void writeBlock(std::ostream& file);
  void writeData(std::ostream& file);

 private:
  friend class CFileImg;
  static constexpr uint32_t BLOCKS_PER_PART = 240;
  static constexpr uint32_t MAX_BLOCKS = 0xFFFE;  ///< block numbers are 16 bit, 0xFFFF marks an unused slot
  static uint32_t blocksize_;
  static uint32_t blockcount_;
#pragma pack(1)
  struct data_t {
    uint8_t flag = 1;       ///< 0x00000000
    char name[8] = {0x20};  ///< 0x00000001 .. 0x00000008
    char type[3] = {0x20};  ///< 0x00000009 .. 0x0000000B
    uint32_t size = 0;      ///< 0x0000000C .. 0x0000000F  only in part 0
    uint8_t special = 0;    ///< 0x00000010  3 for the header entry
    uint16_t part = 0;      ///< 0x00000011 .. 0x00000012
    uint8_t byte0x00000013_0x0000001F[13] = {0x00};
    uint16_t blocks[BLOCKS_PER_PART] = {0xFF};  ///< 0x00000020 .. 0x000001FF
  };
#ifdef WIN32
#pragma pack()
#else
#pragma pack(0)
#endif
  data_t data_;
  std::vector<uint16_t> blocks_;
  std::filesystem::path path_;
};

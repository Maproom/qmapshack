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

#include "types/CFatBlock.h"

#include <cstring>
#include <fstream>
#include <iterator>

#include "CException.h"
#include "helpers/bytes.h"
#include "helpers/strings.h"

uint32_t CFatBlock::blocksize_ = 0;
uint32_t CFatBlock::blockcount_ = 0;

CFatBlock::CFatBlock() {
  memset(data_.name, 0x20, sizeof(data_.name));
  memset(data_.type, 0x20, sizeof(data_.type));
  memset(data_.blocks, 0xFF, sizeof(data_.blocks));
  data_.special = 3;
}

CFatBlock::CFatBlock(const std::filesystem::path& path) : path_(path) {
  // name left padded with '0', extension right padded with blanks
  // name up to the first dot, extension after the last one
  const std::string& filename = path_.filename().string();
  const size_t firstDot = filename.find('.');
  const size_t lastDot = filename.rfind('.');
  const std::string& name = toUpper(filename.substr(0, firstDot));
  const std::string& type = toUpper(lastDot == std::string::npos ? "" : filename.substr(lastDot + 1));
  if (name.size() > sizeof(data_.name) || type.size() > sizeof(data_.type)) {
    throw CException("File name " + filename + " does not fit into 8.3 characters.");
  }
  memset(data_.name, '0', sizeof(data_.name));
  memcpy(data_.name + sizeof(data_.name) - name.size(), name.data(), name.size());
  memset(data_.type, 0x20, sizeof(data_.type));
  memcpy(data_.type, type.data(), type.size());
  memset(data_.blocks, 0xFF, sizeof(data_.blocks));
  const uintmax_t size = std::filesystem::file_size(path_);
  if (size > 0xFFFFFFFF) {
    throw CException("File " + filename + " is larger than the 4 GB an IMG entry can hold.");
  }
  data_.size = uint32_t(size);
}

uint32_t CFatBlock::parts() const {
  const uint32_t N = (uint64_t(data_.size) + blocksize_ - 1) / blocksize_;
  return std::max(uint32_t(1), (N + BLOCKS_PER_PART - 1) / BLOCKS_PER_PART);
}

void CFatBlock::enumerate() {
  const uint32_t N = (uint64_t(data_.size) + blocksize_ - 1) / blocksize_;
  if (blockcount_ + N > MAX_BLOCKS) {
    throw CException("The map needs more than " + std::to_string(MAX_BLOCKS) + " blocks of " +
                     std::to_string(blocksize_) + " bytes. Split it into smaller maps.");
  }

  blocks_.clear();
  for (uint32_t n = 0; n < N; n++) {
    blocks_.push_back(blockcount_++);
  }
}

void CFatBlock::writeBlock(std::ostream& file) {
  const uint32_t nParts = parts();
  for (uint32_t part = 0; part < nParts; part++) {
    data_t entry = data_;
    entry.size = part == 0 ? data_.size : 0;
    entry.part = part;
    memset(entry.blocks, 0xFF, sizeof(entry.blocks));
    for (uint32_t n = 0; n < BLOCKS_PER_PART; n++) {
      const size_t i = part * BLOCKS_PER_PART + n;
      if (i >= blocks_.size()) {
        break;
      }
      entry.blocks[n] = blocks_[i];
    }
    file.write((const char*)&entry, sizeof(entry));
  }
}

void CFatBlock::writeData(std::ostream& file) {
  if (blocks_.empty()) {
    return;
  }
  file.seekp(uint64_t(blocks_[0]) * blocksize_);

  if (path_.empty() || !std::filesystem::is_regular_file(path_)) {
    return;
  }

  std::ifstream source(path_, std::ios::binary);
  if (!source) {
    throw CException("Failed to open file " + path_.string());
  }

  const bytes_t data{std::istreambuf_iterator<char>(source), std::istreambuf_iterator<char>()};
  ::write(file, data);
}

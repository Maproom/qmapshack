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

#include "CFileImg.h"

#include <fstream>

#include "CException.h"

CFileImg::CFileImg() {
  CFatBlock::setBlocksize(hdr.blocksize());
  blocks.push_back(CFatBlock());
}

CFileImg& CFileImg::operator<<(const std::filesystem::path& path) {
  blocks.push_back(CFatBlock(path));
  return *this;
}

void CFileImg::finalize() {
  uint32_t entries = 0;
  for (const CFatBlock& block : blocks) {
    entries += block.parts();
  }
  CFatBlock& first = blocks.front();
  first.data_.size = entries * CFatBlock::size() + hdr.offsetFAT();
  if (first.parts() > 1) {
    throw CException("The FAT does not fit into 240 blocks.");
  }

  for (CFatBlock& block : blocks) {
    block.enumerate();
  }

  hdr.setBlockcount(CFatBlock::blockcount());
}

void CFileImg::write(const std::filesystem::path& filename) {
  std::ofstream file(filename, std::ios::binary | std::ios::trunc);
  if (!file) {
    throw CException("Failed to open file " + filename.string());
  }

  hdr.write(file);

  for (CFatBlock& block : blocks) {
    block.writeBlock(file);
  }

  for (CFatBlock& block : blocks) {
    block.writeData(file);
  }

  file.close();
  if (!file) {
    throw CException("Failed to write file " + filename.string());
  }
  // the IMG spans all its blocks, the last one padded with zeros
  std::filesystem::resize_file(filename, uint64_t(CFatBlock::blockcount()) * hdr.blocksize());
}

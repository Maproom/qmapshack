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

class CSection;
class CLbl1;
class CLbl12;
class CLbl28;
class CLbl29;

class CHdrLbl : public IHdrSubfile {
 public:
  CHdrLbl();
  virtual ~CHdrLbl() = default;

  void write(std::ostream& file) override;
  void setLbl1(CLbl1& section);
  void setLbl2(CSection& section);
  void setLbl3(CSection& section);
  void setLbl4(CSection& section);
  void setLbl5(CSection& section);
  void setLbl6(CSection& section);
  void setLbl7(CSection& section);
  void setLbl8(CSection& section);
  void setLbl9(CSection& section);
  void setLbl10(CSection& section);

  void setLbl11(CSection& section);
  void setLbl12(CLbl12& section);
  void setLbl13(CSection& section);
  void setLbl14(CSection& section);
  void setLbl15(CSection& section);
  void setLbl16(CSection& section);
  void setLbl17(CSection& section);
  void setLbl18(CSection& section);
  void setLbl19(CSection& section);
  void setLbl20(CSection& section);

  void setLbl21(CSection& section);
  void setLbl22(CSection& section);
  void setLbl23(CSection& section);
  void setLbl24(CSection& section);
  void setLbl25(CSection& section);
  void setLbl26(CSection& section);
  void setLbl27(CSection& section);
  void setLbl28(CLbl28& section);
  void setLbl29(CLbl29& section);
  void setLbl30(CSection& section);

  void setLbl31(CSection& section);
  void setLbl32(CSection& section);
  void setLbl33(CSection& section);
  void setLbl34(CSection& section);
  void setLbl35(CSection& section);
  void setLbl36(CSection& section);
  void setLbl37(CSection& section);

 protected:
#pragma pack(1)
  struct data_t {
    uint32_t lbl1_offset = 0;    ///< 0x00000015 .. 0x00000018
    uint32_t lbl1_length = 0;    ///< 0x00000019 .. 0x0000001C
    uint8_t addr_shift = 0;      ///< 0x0000001D always 0
    uint8_t coding = 0x09;       ///< 0x0000001E
    uint32_t lbl2_offset = 0;    ///< 0x0000001F .. 0x00000022   // not used
    uint32_t lbl2_length = 0;    ///< 0x00000023 .. 0x00000026
    uint16_t lbl2_rec_size = 0;  ///< 0x00000027 .. 0x00000028
    uint8_t byte0x00000029_0x0000002C[4] = {0};
    uint32_t lbl3_offset = 0;    ///< 0x0000002D .. 0x00000030   // not used
    uint32_t lbl3_length = 0;    ///< 0x00000031 .. 0x00000034
    uint16_t lbl3_rec_size = 0;  ///< 0x00000035 .. 0x00000036
    uint8_t byte0x00000037_0x0000003A[4] = {0};
    uint32_t lbl4_offset = 0;    ///< 0x0000003B .. 0x0000003E   // not used
    uint32_t lbl4_length = 0;    ///< 0x0000003F .. 0x00000042
    uint16_t lbl4_rec_size = 0;  ///< 0x00000043 .. 0x00000044
    uint8_t byte0x00000045_0x00000048[4] = {0};
    uint32_t lbl5_offset = 0;    ///< 0x00000049 .. 0x0000004C   // not used
    uint32_t lbl5_length = 0;    ///< 0x0000004D .. 0x00000050
    uint16_t lbl5_rec_size = 0;  ///< 0x00000051 .. 0x00000052
    uint8_t byte0x00000053_0x00000056[4] = {0};
    uint32_t lbl6_offset = 0;     ///< 0x00000057 .. 0x0000005A   // not used
    uint32_t lbl6_length = 0;     ///< 0x0000005B .. 0x0000005E
    uint8_t lbl6_addr_shift = 0;  ///< 0x0000005F
    uint8_t lbl6_glob_mask = 0;   ///< 0x00000060
    uint8_t byte0x00000061_0x00000063[3] = {0};
    uint32_t lbl7_offset = 0;    ///< 0x00000064 .. 0x00000067   // not used
    uint32_t lbl7_length = 0;    ///< 0x00000068 .. 0x0000006B
    uint16_t lbl7_rec_size = 0;  ///< 0x0000006C .. 0x0000006D
    uint8_t byte0x0000006E_0x00000071[4] = {0};
    uint32_t lbl8_offset = 0;    ///< 0x00000072 .. 0x00000075   // not used
    uint32_t lbl8_length = 0;    ///< 0x00000076 .. 0x00000079
    uint16_t lbl8_rec_size = 0;  ///< 0x0000007A .. 0x0000007B
    uint8_t byte0x0000007C_0x0000007F[4] = {0};
    uint32_t lbl9_offset = 0;    ///< 0x00000080 .. 0x00000083   // not used
    uint32_t lbl9_length = 0;    ///< 0x00000084 .. 0x00000087
    uint16_t lbl9_rec_size = 0;  ///< 0x00000088 .. 0x00000089
    uint8_t byte0x0000008A_0x0000008D[4] = {0};
    uint32_t lbl10_offset = 0;    ///< 0x0000008E .. 0x00000091   // not used
    uint32_t lbl10_length = 0;    ///< 0x00000092 .. 0x00000095
    uint16_t lbl10_rec_size = 0;  ///< 0x00000096 .. 0x00000097
    uint8_t byte0x00000098_0x0000009B[4] = {0};
    uint32_t lbl11_offset = 0;    ///< 0x0000009C .. 0x0000009F   // not used
    uint32_t lbl11_length = 0;    ///< 0x000000A0 .. 0x000000A3
    uint16_t lbl11_rec_size = 0;  ///< 0x000000A4 .. 0x000000A5
    uint8_t byte0x000000A6_0x000000A9[4] = {0};
    uint16_t codepage = 1252;                                         ///< 0x000000AA .. 0x000000AB
    uint8_t byte0x000000AC_0x000000AF[4] = {0x07, 0x00, 0x02, 0x80};  // sort id of codepage 1252
    uint32_t lbl12_offset = 0;                                        ///< 0x000000B0 .. 0x000000B3
    uint32_t lbl12_length = 0;                                        ///< 0x000000B4 .. 0x000000B7
    uint32_t lbl13_offset = 0;                                        ///< 0x000000B8 .. 0x000000BB
    uint32_t lbl13_length = 0;                                        ///< 0x000000BC .. 0x000000BF
    uint16_t lbl13_rec_size = 0;                                      ///< 0x000000C0 .. 0x000000C1
    uint8_t byte0x000000C2_0x000000C3[2] = {0};
    uint32_t lbl14_offset = 0;    ///< 0x000000C4 .. 0x000000C7
    uint32_t lbl14_length = 0;    ///< 0x000000C8 .. 0x000000CB
    uint16_t lbl14_rec_size = 0;  ///< 0x000000CC .. 0x000000CD
    uint8_t byte0x000000CE_0x000000CF[2] = {0};
    uint32_t lbl15_offset = 0;    ///< 0x000000D0 .. 0x000000D3
    uint32_t lbl15_length = 0;    ///< 0x000000D4 .. 0x000000D7
    uint16_t lbl15_rec_size = 0;  ///< 0x000000D8 .. 0x000000D9
    uint8_t byte0x000000DA_0x000000DD[4] = {0};
    uint32_t lbl16_offset = 0;    ///< 0x000000DE .. 0x000000E1
    uint32_t lbl16_length = 0;    ///< 0x000000E2 .. 0x000000E5
    uint16_t lbl16_rec_size = 0;  ///< 0x000000E6 .. 0x000000E7
    uint8_t byte0x000000E8_0x000000EB[4] = {0};
    uint32_t lbl17_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl17_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl17_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000000F6_0x000000F9[4] = {0};
    uint32_t lbl18_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl18_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl18_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000104_0x00000107[4] = {0};
    uint32_t lbl19_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl19_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl19_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000112_0x00000115[4] = {0};
    uint32_t lbl20_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl20_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl20_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000120_0x00000123[4] = {0};
    uint32_t lbl21_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl21_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl21_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x0000012E_0x00000131[4] = {0};
    uint32_t lbl22_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl22_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl22_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x0000013C_0x0000013F[4] = {0};
    uint32_t lbl23_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl23_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl23_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x0000014A_0x0000014D[4] = {0};
    uint32_t lbl24_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl24_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl24_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x0000015A_0x0000015B[2] = {0};
    uint32_t lbl25_offset;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl25_length;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl25_rec_size;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000165_0x00000168[4] = {0};
    uint32_t lbl26_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl26_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl26_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000172_0x00000175[4] = {0};
    uint32_t lbl27_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl27_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl27_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x00000180_0x00000183[4] = {0};
    uint32_t lbl28_offset = 0;    ///< 0x000000EC .. 0x000000EF   // list of JPG offsets into LBL29
    uint32_t lbl28_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl28_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x0000018E_0x00000191[4] = {0};
    uint32_t lbl29_offset = 0;    ///< 0x000000EC .. 0x000000EF   // all JPGs
    uint32_t lbl29_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint32_t lbl30_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl30_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl30_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001A4_0x000001A5[2] = {0};
    uint32_t lbl31_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl31_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl31_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001B0_0x000001B1[2] = {0};
    uint32_t lbl32_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl32_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl32_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001BC_0x000001BD[2] = {0};
    uint32_t lbl33_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl33_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl33_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001C8_0x000001C9[2] = {0};
    uint32_t lbl34_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl34_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl34_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001D4_0x000001D7[4] = {0};
    uint32_t lbl35_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl35_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl35_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001E2_0x000001E5[4] = {0};
    uint32_t lbl36_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl36_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl36_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001F0_0x000001F1[2] = {0};
    uint32_t lbl37_offset = 0;    ///< 0x000000EC .. 0x000000EF
    uint32_t lbl37_length = 0;    ///< 0x000000F0 .. 0x000000F3
    uint16_t lbl37_rec_size = 0;  ///< 0x000000F4 .. 0x000000F5
    uint8_t byte0x000001FC_0x000001FF[4] = {0};
  };
#ifdef WIN32
#pragma pack()
#else
#pragma pack(0)
#endif
  data_t data;
};

# Raster maps in Garmin IMG files

How a raster map (JPEG tiles) is stored in a Garmin IMG file.

All integers are little endian. "Map units" are 360°/2^24 (`round(deg * 2^24 / 360)`); the corners in a raster
record use 360°/2^32 (map units << 8).

---

## 1. Container (IMG)

| Offset | Size | Content |
|---|---|---|
| 0x000 | 0x200 | IMG header |
| 0x040 | 1 | FAT start in 512-byte sectors |
| 0x049 | 20 | description, characters 1–20 |
| 0x061, 0x062 | 1 + 1 | block size = 2^(e1 + e2), e.g. e1 = 9, e2 = 7 for 64 KiB |
| 0x065 | 30 | description, characters 21–50 |
| FAT start | n × 0x200 | FAT entries |

### IMG header geometry

The header describes the IMG as a disk partition. With N the number of blocks in the IMG and B the block size,
the end sector is `E = ⌈(N + 1) · B / 512⌉`. Heads h, sectors s and cylinders c are the first combination, in the
order below, whose product `h · s · c` exceeds E:

```
for h in 16, 32, 64, 128, 256:
  for s in 4, 8, 16, 32:
    for c in 0x20, 0x40, 0x80, 0x100, 0x200, 0x3FF:
```

If none does, h = 128, s = 32, c = 0x400. With `l = E − 1`, the end position is head `(l / s) mod h`, sector
`(l mod s) + 1`, cylinder `l / (s · h)` (integer division).

| Offset | Size | Content |
|---|---|---|
| 0x18 | 2 | s |
| 0x1A | 2 | h |
| 0x1C | 2 | c |
| 0x5D | 2 | h |
| 0x5F | 2 | s |
| 0x63 | 2 | `E · 512 / B`, at most 0xFFFF |
| 0x1BF | 1 + 1 + 1 | start head 0, start sector 1, start cylinder 0 |
| 0x1C2 | 1 | 0 |
| 0x1C3 | 1 | end head |
| 0x1C4 | 1 | end sector, with bits 8 and 9 of the end cylinder in its top two bits |
| 0x1C5 | 1 | end cylinder, low 8 bits |
| 0x1C6 | 4 | 0 |
| 0x1CA | 4 | E |

### FAT entry (0x200 bytes)

| Offset | Size | Content |
|---|---|---|
| 0x00 | 1 | 0x01 = entry used |
| 0x01 | 8 | name, left padded with `0` |
| 0x09 | 3 | extension, right padded with blanks |
| 0x0C | 4 | file size, in part 0 only; 0 in later parts |
| 0x10 | 1 | 0x03 for the header entry, else 0x00 |
| 0x11 | 2 | part number |
| 0x13 | 13 | zero |
| 0x20 | 240 × 2 | block numbers, 0xFFFF = unused |

- A file takes one entry per 240 blocks; each part repeats name and extension.
- The first entry covers the IMG header and the FAT itself (blank name, 0x10 = 3); its size is
  `FAT start + number of entries × 0x200`.
- Block numbers are 16 bit: at most 0xFFFE blocks in one IMG. A file's size field is 32 bit: at most 4 GB.

### Files

| File | Content |
|---|---|
| `nnnnnnnn.GMP` | one map tile (subfile); the name is the map ID, 8 digits, decimal or hexadecimal |
| `xxxxxxxx.MPS` | map product list |

### MPS

Blocks of `type u8, length u16, body`: one map block per GMP, then an optional product block, then the mapset
block.

| Block | Type | Body |
|---|---|---|
| map | 0x4C | product ID u16, family ID u16, map number u32 (= map ID), series name\0, map description\0, area name\0, hex number u32 (= map ID), 0 u32 |
| product | 0x46 | product ID u16, family ID u16, family name\0 |
| mapset | 0x56 | name\0, 0x00 |

---

## 2. GMP subfile

A GMP holds the TRE, RGN and LBL subfiles in one file. All offsets inside are relative to the GMP's start.

### Common header (every subfile header starts with it)

| Offset | Size | Content |
|---|---|---|
| 0x00 | 2 | header length |
| 0x02 | 10 | `GARMIN GMP`, `GARMIN TRE`, … |
| 0x0C | 1 | 0x01 |
| 0x0D | 1 | 0x00 (not locked) |
| 0x0E | 7 | year u16, month (1–12), day, hour, minute, second |

### GMP header (length 0x35)

| Offset | Size | Content |
|---|---|---|
| 0x15 | 4 | 0 |
| 0x19 | 4 | TRE header offset |
| 0x1D | 4 | RGN header offset |
| 0x21 | 4 | LBL header offset |
| 0x25 | 4 | NET header offset, 0 = none |
| 0x29, 0x2D, 0x31 | 4 each | NOD, DEM, MAR, 0 = none |

Copyright strings (`\0` terminated) follow the GMP header and the TRE header. A raster map needs no NET subfile.

---

## 3. Levels and subdivisions

The raster is cut into subfiles and each subfile into JPEG tiles of at most 256 × 256 px. A subfile has two to four
levels, c being the bits of the coarsest level with tiles:

| Zoom | Bits | Content |
|---|---|---|
| top | c − 1 | empty, inherited flag set |
| … | c … min(c + 2, 24) | all tiles, one level per bit |
| 0 | min(c + 2, 24) | all tiles |

`c = 22 − round(log2(R / 1.8345 m))`, clamped to 4 … 24, R being the ground distance of one pixel along a row at the
raster's centre latitude (sphere of radius 6371010 m). This is the coarsest level of Garmin's raster maps for that
resolution; they add finer levels up to 24 bits, which BaseCamp draws no differently. Level 0 has at most the bits at
which half a subfile's width or height still fits 0x7fff map units (a polar raster in EPSG:4326).

Each level holds one subdivision covering the whole subfile. A level's shift is `24 - bits`.

### Subdivision geometry

```
centre = roundUp((min + max) / 2, shift)                         # to a multiple of 2^shift
width  = ((2 * (centreLon - minLon) + 1) / 2 + mask) >> shift   # mask = 2^shift - 1
height = ((2 * (centreLat - minLat) + 1) / 2 + mask) >> shift
```

Width is at most 0x7FFF, height at most 0xFFFF. Points inside are deltas from the centre, rounded and shifted:
`(value - centre + 2^shift / 2) >> shift`.

---

## 4. TRE

### TRE header (length 0xD3 or 0x111)

| Offset | Size | Content |
|---|---|---|
| 0x15 | 4 × 3 | bounds north, east, south, west, 24-bit map units |
| 0x21 | 4 + 4 | TRE1 levels: offset, size |
| 0x29 | 4 + 4 | TRE2 subdivisions: offset, size |
| 0x31 | 4 + 4 + 2 | TRE3 copyrights: offset, size, record size 3 |
| 0x3B | 4 | 0 |
| 0x3F | 1 | 0x01 |
| 0x40 | 1 | draw priority, e.g. 0x14 or 0x18 |
| 0x41 | 9 | flags, e.g. `00 10 01 08 24 00 01 00 00` or `00 00 01 04 24 00 01 00 00` |
| 0x4A, 0x58, 0x66 | 4 + 4 + 2 (+4) | TRE4, TRE5, TRE6, empty |
| 0x74 | 4 | map ID |
| 0x78 | 4 | 0 |
| 0x7C | 4 + 4 + 2 | TRE7 extended type offsets: offset, size, record size 5 |
| 0x86 | 4 | TRE7 magic 0x00000481 |
| 0x8A | 4 + 4 + 2 | TRE8 extended type overview: offset, size, record size 3 |
| 0x94 | 2 + 2 + 2 | number of extended line, area, point types: 0, 1, 0 |
| 0x9A | 16 | key derived from map ID and header length |
| 0xAE, 0xBC | 4 + 4 + … | TRE9, TRE10, empty |
| 0xCF | 4 | map ID |
| 0xD3 | 0x3E | only in the 0x111 header: two more empty sections at 0xD5 and 0xE3 (offset = TRE9's offset, size 0), all other bytes 0 |

**Key** (0x9A): four u32 words K0 … K3, each made of eight 4-bit values, the first value in the word's top nibble
(`K = Σ (v[i] & 0xF) << 4·(7 − i)`). With the map ID's eight hex digits d0 (top) … d7 (bottom) and the header
length H:

```
P   = 0 1 F 5 D 4 7 6 B 9 E 8 2 A C 3        # hex digit permutation
c[i ^ 1] = P[d[i]]                            # i = 0 … 7: c swaps neighbouring positions
K2 = K3 = c
K1 = c0, c1 + (H >> 8), c2 + (H >> 4), c3 + H, c4 + d0, c5 + d1, c6 + d2, c7 + d3
K0 = c0 + d4, c1 + d5, c2 + d6, c3 + d7, c4, c5, c6, c7 + 1
Q   = 6 7 5 B 3 A D C 1 F 4 E 8 0 2 9
q   = Q[(d1 + d3 + d5 + d7) & 0xF]            # added to every value of K0 … K3
```

Every value is taken modulo 16. The key is stored as K0, K1, K2, K3, each u32 little endian.

### TRE1 levels

4 bytes per level, coarsest level first: `zoom | 0x80 on the top level` u8, bits u8, subdivision count u16.

### TRE2 subdivisions

One record per subdivision, coarsest level first:

| Offset | Size | Content |
|---|---|---|
| 0x00 | 3 | RGN1 offset of this subdivision's data |
| 0x03 | 1 | content flags (0 when RGN1 is empty) |
| 0x04 | 3 + 3 | centre longitude, latitude, 24-bit map units |
| 0x0A | 2 | width, bit 15 = last subdivision of its group |
| 0x0C | 2 | height |
| 0x0E | 2 | first subdivision of the next level (not on the lowest level) |

Records are 16 bytes, 14 on the lowest level. A final u32 holds the end of RGN1 (0 when RGN1 is empty); it gives
the last subdivision its size.

### TRE3 copyrights

3-byte LBL1 offsets of the copyright labels.

### TRE7 extended type offsets

One 5-byte record per subdivision, in TRE2 order:

| Offset | Size | Content |
|---|---|---|
| 0x00 | 4 | offset of the subdivision's records in RGN2, relative to RGN2's start |
| 0x04 | 1 | kinds: 1 (also for the empty top level) |

A final record holds RGN2's size and kinds 0; it gives the last subdivision its size.

### TRE8 extended type overview

3 bytes per type: type 0x06, highest zoom level holding it (here 2), subtype 0x13.

---

## 5. RGN

### RGN header (length 0x7D)

| Offset | Size | Content |
|---|---|---|
| 0x15 | 4 + 4 | RGN1 standard objects: offset, size |
| 0x1D | 4 + 4 | RGN2 extended areas: offset, size |
| 0x25 | 20 | `02 00 00 00 00 00 00 00 00 ff 00 00 20 fd fc 03 00 00 00 00` |
| 0x39 | 4 + 4 | RGN3 extended lines (empty) |
| 0x41 | 20 | `00 00 00 00 00 00 00 00 00 3f 00 00 20 fd 0f 00 00 00 00 00` |
| 0x55 | 4 + 4 | RGN4 extended points (empty) |
| 0x5D | 20 | e.g. `00 00 00 00 00 00 00 00 ff 07 00 20 3f f7 3f 00 00 00 00 00` or `… ff 3f 00 20 3f f7 ff 0f …` |
| 0x71 | 4 + 4 | unused: offset, size 0 |
| 0x79 | 4 | 0 or 1 |

RGN1 may stay empty, or hold one 0x4B polygon (data bounds) per subdivision with the
subdivision's content flag 0x80 set.

### RGN2 raster record

Each tile is an extended area of type 0x10613 and appears once in each of the levels 2, 1 and 0.

| Size | Content |
|---|---|
| 1 | type 0x06 |
| 1 | subtype 0x13, \| 0x20 when a label follows, \| 0x80 for the extra bytes |
| 2 + 2 | first corner: longitude, latitude delta to the subdivision centre, shifted (s16) |
| 1 or 2 | bitstream length L (base byte included): `L << 1 \| 1` when that fits in a byte, else `L << 2 \| 2` as u16 |
| L | base byte and bitstream of the outline |
| 3 | label: LBL1 offset (when 0x20 is set) |
| 1 | 0xE0 |
| 1 + 1, or 1 + 2 | 0x2B + tile index u8, or 0x2D + tile index u16 |
| 4 × 4 | tile corners north, east, south, west, s32 in 360°/2^32 |
| 4 | JPEG size in bytes |

**Tile index width**: 1 byte (0x2B) when the subfile holds at most 256 tiles, else 2 bytes (0x2D). With the wrong
width the map shows one misplaced, enlarged image instead of the tiles: 256 tiles need the 1-byte index, 257 tiles
the 2-byte index.

**Edge slivers** (optional): where a tile's edge falls between the subdivision's edge and the level's grid, a
second record for the same tile may cover the gap, e.g. a 2 map units high strip below the bottom tile row. A
level then holds more records than tiles.

**Outline**: the four tile corners south-west, south-east, north-east, north-west, as an extended polygon. The
outline covers the same area as the corners in the 0xE0 block.

Each corner is converted to map units and to the subdivision's shifted delta (section 3). The first corner goes
into the record's 2 + 2 bytes; the bitstream holds the three steps from corner to corner, dx and dy, the polygon
is not closed explicitly.

Bits are written least significant first, from bit 0 of the first byte on; a field of n bits holds its value's
low n bits. The stream:

| Bits | Content |
|---|---|
| 4 | x base |
| 4 | y base |
| 1 | x same sign: 1 when no step has dx < 0 together with another dx > 0 |
| 1 | only with x same sign: 1 when the steps' dx are negative |
| 1 | y same sign, as for x |
| 1 | only with y same sign: 1 when the steps' dy are negative |
| 1 | 0: no extra bits (extended types only) |
| per step | dx, then dy, each in its field width |

**Field widths**: b = the number of bits of the largest magnitude among the steps (0 for 0). The base is
`max(0, b − 2)`; a base above 10 is rounded up to odd and becomes `9 + (base − 9) / 2`. The width is `base + 2`
for a base below 10, else `2 · base − 7`; one more bit when the sign varies.

**Values**: with same sign the field holds the magnitude. With varying sign a field of n bits holds a value v:
with top = 2^(n−1) and m = top − 1, while |v| > m it writes top and reduces |v| by m; then it writes |v| for
v ≥ 0, else `(top − |v|) | top`.

**Length L**: `⌊B / 8⌋ + 1` bytes for B written bits, so a stream ending on a byte boundary is followed by one zero
byte. Unwritten bits are 0.

**Reading**: the stream holds no step count; a reader takes steps while at least the x and y field widths
together remain in the L bytes. A same-sign field gives the magnitude, negated by the negative flag. A varying-sign
field of n bits read as top adds m and continues with the next field; the last field r gives `r + sum` when its
top bit is clear, else `−((top − (r & m)) + sum)`.

---

## 6. LBL

### LBL header (length 0x200 or 0x254)

| Offset | Size | Content |
|---|---|---|
| 0x15 | 4 + 4 | LBL1 labels: offset, size |
| 0x1D | 1 | offset multiplier 0 |
| 0x1E | 1 | label coding 9 (8-bit, codepage) |
| 0xAA | 2 | codepage 1252 |
| 0xAC | 4 | sort ID `07 00 02 80` (codepage 1252) |
| 0xB0 | 4 + 4 | LBL12 sort description: offset, size (`Western European\0`) |
| 0x184 | 4 + 4 + 2 | LBL28 tile offsets: offset, size, record size 4 |
| 0x192 | 4 + 4 | LBL29 JPEG data: offset, size |

All other LBL sections are empty: offset = end of the preceding data, size 0.

### LBL1 labels

Starts with an empty label at offset 0, then `\0`-terminated strings in codepage 1252: `Raster Map`, the
copyrights, one name per tile. The tile names are free text.

### LBL28 and LBL29

- LBL28: one u32 per tile, the JPEG's offset relative to LBL29's start. The tile index of the raster record counts
  in this table.
- LBL29: the JPEG files, concatenated.

The tiles are baseline JPEG, at most 256 × 256 px, with any JFIF density; their size need not be square.

---

## 7. What is certain

Required (a map without it does not display correctly):

- the tile index width matching the tile count.

Displays both ways:

- TRE header 0xD3 or 0x111 bytes, LBL header 0x200 or 0x254 bytes
- the alternative values given for TRE 0x40–0x49, RGN 0x5D and RGN 0x79
- RGN1 empty or with data-bounds polygons; with or without a NET subfile
- with or without edge slivers
- any JFIF density

Matches working files but not shown to be required:

- the TRE2 and TRE7 final records, the TRE7 kinds byte and magic, the subdivision geometry, the empty top level,
  the outline's corner order.

Open:

- the tile index code 0x25, seen with a 2-byte index (896 tiles).

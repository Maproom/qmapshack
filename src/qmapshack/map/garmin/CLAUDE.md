## Garmin maps against BaseCamp

- BaseCamp draws no one-way arrows from the direction flag (a map's arrows come from its TYP), ignores the TRE draw
  priority (the later tile is on top), TYP icon sets (`[_icons]`) and the line flag `UseOrientation`: so does QMapShack.
- A point's label starts 1 px right of its symbol, the bottom of the text box on the point (`CGarminPoint::labelBox()`).
- A TYP line bitmap's first row lies left of the line's direction.
- A TYP name: the user's language, else 0x00, else the TYP's first; no English fallback (`CGarminTyp::name()`).
- A gmapsupp's tiles take their family's TYP (MPS map list); areas keep the first TYP's draw order, 0x01-0x03 stay on
  top of all lines. BaseCamp shows one product at a time, so overlapping families have no reference.

## Garmin marine data — `CGarminMarine`, `CMarineSymbol`

- `CGarminMarine` decodes the extra data of 0x1xxxx objects as mkgmap's `ExtTypeAttributes` writes it; BaseCamp reads
  the two light heights the other way round from mkgmap's names. Chart notation follows INT 1 and stays untranslated.
- Symbols, line styles and light sectors apply only without a TYP style, and only to 0x1xxxx types
  (`isMarineLine()`, `hasSymbol()`): standard types share the low bytes.
- **Blend2D ignores stroke dash arrays**: `CMapIMG::dashedPath()` cuts dashes by hand. The Qt dash styles in
  `applyPen()` are drawn solid as well (not fixed).

---

## Garmin label cache — `IGarminStrTbl`

`get()` is a non-virtual wrapper over a bounded LRU `QCache` (key `(type << 32) | offset`); a miss
calls the pure-virtual `decode()` of `CGarminStrTbl6/8/Utf8`. Keep the split so the cache lives in one
place. The map's copyright labels are read while the map opens, before any draw; after that only the draw
thread touches it, so no lock.

**A decoded label keeps the separators 0x1b-0x1f and a leading highway shield code 0x01-0x06**; display text goes through `IGarminStrTbl::displayText()`, never
`labels.join()`. The decoder cannot tell a point from a line (both pass `norm`, one cache entry per offset). As in
BaseCamp, a number after 0x1f is a height in feet only on points 0x6200, 0x6300 and 0x6400-0x66FF; other points hide
it, and on a line 0x1f is a suffix separator.

**`test_CGarminImg` compiles `CGarminTyp`** with `test/stub/CMainWindow.h` ahead of `src/qmapshack` on the include
path: the application's header needs the generated main window UI. A test source using more of `CMainWindow` needs
more stub.

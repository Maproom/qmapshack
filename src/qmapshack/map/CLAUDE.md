## Tile cache

`CDiskCache::cleanupRemovedMaps()` (from `CMapDraw::loadMapList()`) **deletes the cache directory of
every map the configuration does not know**, and `defaultCachePath()` ignores `--config`. A scripted
run must call `CMapDraw::setCacheRoot()` and `CGisListWks::setDatabasePath()` before `CMainWindow`,
or it prunes the user's tiles and empties their workspace.

`setCacheRoot()` pins the root: `Canvas/cachePath` in the configuration is then ignored. A doc run
takes `CShotFiles::tileCache()`: `doc/shots/_cache`, or `_cache/pages/<page>` when the page's fixture
has maps of its own, since each run deletes the caches of maps it does not load.

**A failed tile is a hole until the `CDiskCache` is replaced.** A failed or undecodable reply, or a
cache file that does not load, stays in `cache` as the 256 px transparent dummy. Keep it there:
without it `contains()` is false and a failing server redraws forever; a null image would set
`tileSizePx` to 0. `restore()` returns false for a hole, `CMapTMS`/`CMapWMTS::draw()` count holes
per draw (`failedTiles()`), and learn `tileSizePx`/`tileScale` only from real tiles — learned from a
hole, a 512 px source flips it every draw.

### The map list outlives its `CMapDraw`

`mapList` is parented to the canvas but deleted via `CCanvas::destroyed` → `deleteLater`, while
`CMapDraw` dies with the canvas, so until the next event loop turn every `CMapItem` holds a dangling
`CMapDraw* map`. Anything a `CMapItem` queues must watch its owner — `loadConfig()`'s 100 ms deferred
activation carries a `QPointer<CMapDraw>`. `CPrintDialog`'s short-lived canvas hits it.

---

## GDAL

### `QImage::Format_Indexed8` + `RasterIO`/`ReadRaster` — row padding

**Never pass `img.bits()` of a 1-byte-per-pixel `QImage` to `RasterIO`/`ReadRaster`**: GDAL assumes
`bytesPerLine == width`, Qt pads rows to 4. Read into a `QVector<quint8>` and use
`QImage(buf.constData(), w, h, w, QImage::Format_Indexed8)`, as `CDemVRT` and `CMapVRT::draw()` do.

### Warped VRT — transparency outside the source footprint

`GDALAutoCreateWarpedVRT` warps onto an axis-aligned box, so a source not aligned with the target
SRS has uncovered corners:

- **Palette/gray (`CMapVRT`):** a source nodata value becomes src and dst nodata, and the
  constructor zeroes its alpha in the colortable. Without source nodata there is no transparency.
- **RGB(A) without alpha (`CMapVRT`):** a synthetic destination alpha band (`nDstAlphaBand`, as
  `gdalwarp -dstalpha`); `rasterBandCount` is re-read afterwards. Without it the corners are black.
- **`CDemVRT`:** not handled; uncovered samples read back zero-initialised, not `NOFLOAT`. **Open.**

### Blank hillshade when zoomed out

Symptom: hillshading renders at close zoom but is blank far out. `CDemVRT::draw()` reads via
`ReadRaster()` with automatic overview selection, so at high `buf_scale` GDAL can pick a corrupt or
all-NoData overview level and return an all-NoData buffer.

Check overview integrity *before* suspecting `CDemVRT.cpp`/`IDem.cpp`:
`gdallocationinfo -valonly -overview <N> <vrt> <x> <y>` at several sample points. Fix by rebuilding
the `.ovr` — delete the old one, then `gdaladdo -ro -r average <vrt> <factors>`.

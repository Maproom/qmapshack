# QMS-1397 — views and items across the antimeridian

Ticket: Maproom/qmapshack#1397 (parent). Branch `QMS-1413`. Paths below `src/qmapshack/` unless they start with `common/`.
Line numbers are those of the branch's working tree when the survey was made.

Evidence marks: **run** = seen in the app or with `cs2cs`; **read** = code read and the path followed by hand;
**agent** = reported by a survey agent, not yet checked line by line.

## Reproduction

Xephyr, OpenStreetMap TMS plus a VRT over 174–176°E, a GPX track 177°E→177°W at Fiji with a waypoint on each
side. Ticket steps: focus 174.9°E/42.4°S, zoom out step by step.

`dev` (run): once the view reaches past 180° the scale bar disappears, the tile map is empty east of 180°,
tracks and waypoints near 180° are not drawn. The canvas never went completely blank here.

## Done on the branch

- `IDrawContext` converts in projected metres: `setWorldWidth()` takes the width after which a geographic CRS or
  a cylindrical projection (PROJ's method name) repeats from two points 359° apart; 0 for any other, `nearX()`
  shifts by whole widths. A point lies nearest the focus. A line (`convertRad2Px(QPolygonF&)`): longitudes chained within
  ±180°, then converted as a shape. A shape (`convertRad2PxShape()`: item, viewport and realtime viewport rectangles,
  tiles, VRT/JNX outlines, Garmin polygons and lines): given longitude distances kept, then the whole shape near the
  focus; points PROJ cannot project are skipped. The ±180° `fixWest/fixEast` code is gone (R1).
  `setProjection()` holds the mutex.
- Buffer corners within ±180° of the focus (`nearLongitude()`, every projection); zoom-out stops at one world width (not in a geographic view, whose x is in rad); the old buffer placed nearest the
  focus while panning; `zoom(QRectF)` takes east at its longitude distance from west, not against the previous focus.
- `IGisItem::isVisible` converts item rectangle and viewport as shapes (R2 for culling; corner-by-corner culled a
  track across 180° when zoomed in away from 180°, run).
- Track, route and area bounding boxes by the smallest longitude range (`IGisItem::lonRange()`, design 4 taken from
  #1403); `CCanvas::zoomTo()` and `IUnit::pos2timezone()` wrap the longitude. Routes are converted as one line.
  An area 178°E–178°W was culled when zoomed in inside it (min/max box −178…178°, run); fixed (run).
- `CMapTMS` unchanged apart from the TODO: its tiles land on the right side through the draw context.

Tested in Xephyr (screenshots in the session's scratch folder):
- ticket's zoom-out sequence at New Zealand in EPSG:3857;
- Fiji with the focus at 179.6°E and at 179.6°W;
- `+proj=merc +lon_0=150` at Fiji and at its seam (30°W);
- `+proj=eqc +lon_0=180` at Fiji;
- a track from 100°W to 100°E, viewed at 2°E and 90°E;
- wheel zoom on a track across 180° at 178°E, six steps;
- EPSG:3995, same images as `dev` (empty at zoom index 29 in both: expected, a TMS map cannot be drawn in a
  polar projection; a test needs a map in that projection).

Known limits (second review): `zoom(QRectF)` in a polar view measures a box across 180° along a different diagonal than `dev`.

Not tested: routes (a GPX test route is not drawn even with the original route code: cause unknown); zoom-to
and the time zone with a box past 180°; sinusoidal in the app (probe check only with `cs2cs`); the z=0 world tile (not reached at the coarsest
zoom); waypoint labels drawn up to four times around the symbol, not compared with `dev`; the panning glitch (old buffer one world width off) by eye; `zoom(QRectF)` with a correct box (needs
#1403).

## Regressions of the branch

- **R1 View projection with `lon_0≠0`** (fixed) (run with `cs2cs`, not in the app). `convertRad2M()` adds `2·x(±180°)`
  for `|lon| > 180°` (`canvas/IDrawContext.cpp:243-263`, polygon `:335-363`). With `+proj=merc +lon_0=150`
  PROJ already places 181° correctly (x = 3 450 904 m); the correction moves it to 10 130 074 m, 60° too far east.
  Since 2 this correction runs for every point near 180°. Polar and conic projections have no seam at 180°.
- **R2 Chaining folds edges longer than 180°** (culling fixed; the rest stays with the map tickets) (read). The polygon overload is used for rectangles and outlines too:
  a box −100…100° becomes its complement (`IGisItem::isVisible`, fixed by 4); a world outline or a 360° tile collapses
  to a line (`CMapVRT::drawOutline` `map/CMapVRT.cpp:440-447`; `IDrawObject::drawTileLQ` for TMS/GEMF z=0,
  one-column WMTS matrices) (agent); a Garmin world background polygon (`CMapIMG.cpp:1194/1256/1357/1422`) (agent).

## Design proposal

1. **Draw context in metres, not degrees.** Project with PROJ, then shift x by multiples of the projection's world
   width `W` to lie nearest the focus (points) or the previous point (lines). `W` = `x(lon_0+180°) − x(lon_0−180°)`
   for a projection that wraps, none otherwise. Replaces `nearLongitude()` and the ±180° `fixWest/fixEast`.
2. **Two conversions, chosen by the caller**: a line (chained) and a set of points (each near the focus).
   Rectangles, outlines and tiles use the second.
3. **Viewport as an unwrapped longitude range** `west < east` (may pass ±180°), from the buffer corners, with a helper
   that splits it into at most two ranges within ±180°. Every map, DEM and POI type selects data per range. Comes
   with its first user, #1399: QMS-1397 needs none.
4. **Item bounding boxes by the smallest arc** holding all longitudes, east unwrapped (may exceed 180°).
5. Independent fixes below.

## Findings

### Draw context, canvas
- `IDrawContext::draw()` `:397-411` corner adjustment: `qAbs(ref1)==qAbs(ref2)` leaves `ref1 > ref2`; assumes the seam
  at ±180°; wrong for a buffer wider than 360° (read).
- `IDrawContext::draw()` `:419-425` old buffer placed without unwrapping: while panning across 180° the old image
  is one world width off until the redraw (read).
- `IDrawContext::zoom(const QRectF&)` `:192-201` converts corners against the previous focus (agent).
- `CCanvas::zoomTo()` `:1092` takes `rect.center()`: zoom to a track across 180° goes to ~0° (run).
- `convertRad2M` corrects one wrap only: a line round the world is off after the second crossing (agent).
- `IDrawObject::drawTileHQ()` `:126-133` subdivides in the map projection; a tile shifted past ±180° wraps there
  (read; path only at `zoomFactor > 70` with a rotated tile).

### Maps, DEM, POI
- `CMapGEMF.cpp:151-162`, `CMapWMTS.cpp:371-384`, `CPoiFilePOI.cpp:143-153` clamp the viewport to ±180°: one side only
  (read). WMTS also picks the tile matrix from the clamped width (agent).
- `CMapJNX.cpp:264-273, 282, 338` raw corners against bounding boxes within ±180° (read).
- `CMapIMG.cpp:967-972` viewport from raw corners; `garmin/CGarminImg.cpp:864` subfiles, `:896` subdivisions,
  `:1075/1094/1212` points, `isCompletelyOutside()` `:43-78` lines and polygons (read for `:864`, agent for the rest).
- `CMapVRT.cpp:277-301` and `dem/CDemVRT.cpp:309-332` send the corners through the map's projection, which wraps:
  wrong window, a world raster read 350° wide and drawn mirrored (read for the code, agent for the effect).
  `CDemVRT.cpp:475-481` two corners converted separately (agent).
- `CMapRMAP.cpp:349-371` tile indices from corners in metres: longlat and merc RMAPs not drawn across 180° (read).
- Data that itself crosses 180° (agent, unchecked): WMTS `WGS84BoundingBox`, JNX file bbox, RMAP references,
  POI file bounds, Garmin `CGarminPolygon.cpp:163-177` clamps vertices at 0x7fffff, `CGarminImg.cpp:525-530`
  subdivision east wraps.
- Pattern anchor `CMapIMG.cpp:1135` jumps one world width when the focus crosses 180° (agent, cosmetic).

### GIS items
- Bounding rect from min/max lon: `gis/trk/CGisItemTrk.cpp:966-1065`, `gis/rte/CGisItemRte.cpp:183-230`,
  `gis/ovl/CGisItemOvlArea.cpp:183-203` (agent; the zoom-to effect run).
- Its users: zoom-to (run), viewport culling `IGisItem::isVisible` (read), time zone from the rect centre
  `CGisItemTrk.cpp:466, 474`, `CGisItemRte.cpp:352` (agent), `CTwoNavProject.cpp:168-194` export bounds (agent).
- `common/gis/GeoMath.cpp:414-417` `GPS_Math_Wpt_Projection`: `Lambda2 > π` mirrored (`-Lambda2 + π`) instead of
  `− 2π`; `< −π` not wrapped (read). Used by waypoint proximity (`CGisItemWpt.cpp:730-735, 899-902`),
  `CProjWpt.cpp:82`, `CMouseRadiusWpt.cpp:38`, `CMouseRuler.cpp:250`, scale bar `CCanvas.cpp:865` (agent).
- `SGisLine::updatePixel()` `gis/IGisLine.cpp:54-67` converts edit points one by one: a segment across 180° drawn
  the long way while editing with the focus far away (read).
- `filter.cpp:534, 549` `filterLoopsCut` intersects lines in degrees: false cuts at the 180° segment (agent).
- `CSurfaceAnalyzer.cpp:78-88` interpolates lon linearly: samples the 180° segment at ~0° (agent).
  `CSurfaceDb.cpp:354-375` nearest lookup does not look across 180° (agent).
- `CGisItemRte.cpp:995-998` BRouter shape matching by planar degrees (agent; BRouter likely never crosses).

### Mouse, grid, print, plot
- Selection rectangle `mouse/IMouseSelect.cpp:150-158` left/right by longitude; `:235-245` dropped as negative
  width (read). Items and POIs in the complementary band selected meanwhile (agent).
- `grid/CGrid.cpp:196-230` extent from normalised corners: spacing from a 340° span, lines on one side only (read);
  projected grids with a seam in view draw nothing (agent).
- `print/CPrintDialog.cpp:174-181, 243` centre from normalised corners (agent).
- `plot/ITrack.cpp:55, 93-99` mini map in fixed EPSG:3857: a track across 180° squashed to the edges (agent).

### Checked, not affected (agent)
`GPS_Math_Distance`, `GPS_Math_DistanceQuick`, track statistics; database (no spatial SQL); search; router
requests; `CGisDraw::drawt`; waypoint without proximity; realtime except a record round the world.

## Split

#1413: design 1–2 (draw context, line/point conversion) with TMS, tracks, waypoints, scale bar and panning;
R1 fixed, R2 for culling. #1397 is the parent only; it is done with its last development ticket. The helper of design 3 comes with #1399.

Development tickets, each building on the viewport ranges:

| Ticket | Scope |
|---|---|
| #1413 | Draw context, TMS, tracks, waypoints, scale bar, panning (PR #1414) |
| #1399 | Online and tile maps (WMTS, GEMF, JNX, RMAP) |
| #1400 | GDAL raster maps and elevation data (VRT) |
| #1401 | Garmin maps |
| #1402 | POI files |
| #1403 | Bounding boxes of tracks, routes, areas and waypoints (design 4) |
| #1404 | Projecting a point across 180° (`GPS_Math_Wpt_Projection`) |
| #1405 | Selection rectangle and printing |
| #1406 | Grid |
| #1407 | Editing and analysing tracks (line editing, cut loops, surface, mini map) |
| #1411 | Items wider than 180° drawn only once |

## Next session

State: #1413, #1399-#1405 done (PRs #1414-#1420; #1403 needed no code; TwoNav export bounds stay min/max, decided;
#1405 printing not run: the test setup's PDF printer fails at `QPainter::begin()`, the default printer is a real one,
never click Print with it; dropped, decided).
#1406 done (PR #1421): grid repeat width (`IDrawContext::worldWidthOf()`), one lattice per side of its seam, pole in
view covers all longitudes.
#1407 on branch `QMS-1407`: edit points converted as one line (`SGisLine::updatePixel`), "cut loops" with continuous
longitudes, surface interpolation the short way and nearest-road search across 180°, mini map chained across the
Mercator seam. Run: cut loops on the Tonga track gives 1 part (dev: 2), mini map whole, edit line across 180°. Not
run: surface (no database across 180°), edit line with the focus far away. `lookupCell` left as is (half a cell).

Open after #1407: #1411. Changelog line only when #1397 is done (decided).
Routes/areas with all points at one latitude: no ticket, too artificial (decided).

Test kit: `.notes/QMS-1397-test/` (untracked). Scripts and `conf.nz` hold the old scratch path
`/tmp/claude-1000/s/816121678945/scratchpad`: copy the scripts to the new scratch folder, GPX, `conf.nz`,
`maps/` and `poi/` to `<scratch>/am/`, then `sed` the old path. Xephyr `:7`, own HOME under `<scratch>/am/home`; `zoomin.sh
<name> <lon> <lat> <zoomIndex> <steps> [file]` wheel-zooms at the centre, `view.sh <name> <lon> <lat> <zoomIndex>
<proj> [file]` takes one shot, `zoomseq.sh <prefix> <steps>` is the ticket's NZ zoom-out. A route needs points at
different latitudes to be drawn (`rte2.gpx`). `poi/fiji.poi` is
`tannheimer_tal.poi` moved to 180°/17.8°S with `sqlite3` (`poi_index` lon +169.452 wrapped past 180°, lat −65.318,
`bounds` from MIN/MAX as Mapsforge writes it); `conf.nz` activates it. Categories are not stored: tick one in the POI
dock.
`drive.sh <lon> <lat> <zoomIndex> [gpx...] < steps` is one check in one call: starts Xephyr if needed, fresh workspace,
the steps (`x <xdotool args>`, `w <s>`, `shot <name>`, `tz <mode>`), stops the app and waits for it to end.


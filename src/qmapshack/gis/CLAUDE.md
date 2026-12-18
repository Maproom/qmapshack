## GIS item keys

`key.item` is the database identity (`items.keyqms`, unique): an import links an item whose key
exists instead of storing it again. It is the MD5 of the item's data, a geocache's id for a
waypoint with geocache data and no key yet. A clone takes a random key (`genCloneKey()`), since
every clone of one item has the same data.

---

## Read-only mode — `IGisItem`

- **A way to show an item, no guard**: `changed()` (adds a history entry) makes it editable, `updateHistory()` leaves
  the mode alone. User code selects a history entry with `selectHistory()`, which keeps the mode.
- **Items on devices are never changed**: workspace functions that change an item get it from
  `CGisWorkspace::getItemToChangeByKey()`. No device check in `changed()`: sending a track calls `filterDelete()` on
  the device copy.
- Flag bit `0x4` (the former "tainted") stays reserved: stored items carry it.

## Project details — `CDetailsPrj`, `diary/`

- `CDiaryData` collects the project as JSON, `CDiaryView` hands it to `qrc:/diary/diary.html` and reports clicked links
  (`qms:` asks to edit), `CDiaryTiles` draws the maps by a hidden copy of the visible map view.
- **Texts come from untrusted files**: `rich()` in `diary.js` filters them and `draw()` inserts them as nodes. As HTML
  inside a table they could end it. CSS for the page's own tables and headings needs child selectors.
- The page shows the parts whose ids `CDiaryView::setParts()` gets; a setup is a named list of them. Own and
  changed built-in setups are in the settings, the project stores the setup's id in the field of the old roadbook mode
  (`IGisProject::detailsSetup`): QMapShack up to V1.22 reads it, so 0 stays Diary and 1 Roadbook.
- The profile's activities are the parts `tracks.profile.none` and `tracks.profile.line`; neither is Fill, which setups
  saved by V1.23 keep.
- **The page reports by console message** (`expanded:<0|1|2>`, `margins:<left>,<right>`): a script's `qms:` navigation
  does not reach `acceptNavigationRequest()`.
- **Paper is the class `.paper`**, set by `setPrinting()`, not `@media print`: `layoutPageless()` measures the paper
  layout on screen for the PDF without page breaks.
- **Before anything waits for a draw thread** (`delete` of a canvas), `CMapItem::mutexActiveMaps` must be free.

---

## Architecture: tree item delegates

- `gis/CWksItemDelegate.{h,cpp}` — workspace tree
- `gis/CDBItemDelegate.{h,cpp}` — database tree
- `map/CMapItemDelegate.{h,cpp}` — map-item tree

Every `getRectangles*()` carves its row with `CRowBuilder` (`helpers/CRowBuilder.h`); padding is
`kCellPad`/`kInnerGap` there. `CWksItemDelegate` and `CDBItemDelegate` take
name-height buttons (`takeButton(fmName.height())`) with `fullStatusSlice()`, so the status line runs
under them; `CMapItemDelegate` takes full-height ones (`takeRight(row.height())`) with `statusSlice()`.

`CMapItemDelegate`'s `struct animations_t;` forward declaration is required: the type is defined
after `getAnimations()`.

---

## Tree icons are `QIcon`

`IWksItem::icon` and `IDBItem::icon` are `QIcon`, and `getIcon()` returns `const QIcon&`, so
delegates render at device resolution and non-GIS tree icons stay crisp on HiDPI. GIS items
(wpt/trk/rte/area) stay raster — `paintItem` pulls the pixmap out of the `QIcon` and stretches it.

**Two delegate paths cannot assume the icon fills the cell:** `paintDevice` (MTP raster read off the device) and
`paintGeoSearch` (`CGeoSearch::setIcon()` composes a raster) paint the `QIcon` when `actualSize(rect) == rect`, else
stretch its pixmap; `QIcon` does not upscale a raster. `paintProject`/`paintGeoSearchError` paint the SVG direct.

**`IDBItem::icon` holds folder icons only.** The DB blob raster lives on `CDBItem` as its own
`QPixmap displayIcon` (`getDisplayIcon()`), which `CDBItemDelegate::paintItem` stretches directly.
Do not re-add a `setIcon(const QPixmap&)` overload on `IDBItem`.

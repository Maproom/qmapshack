# Track details redesign — plan

Branch `QMS-1459`, the feature branch of the parent ticket QMS-1459.

## State (2026-12-17)

Tickets 1 to 8 are on `dev`, the rest is planned. Decided: inventory, plot review and work list, plot rework, main
widget, arrange mode, limits, readout, overview map, track point info list, point table, filter window, track info,
activities in graphs, style window. Training data (goal 3) deferred. Ticket split decided (Tickets). Plot bug fix:
QMS-1436, PR #1437 merged. Limits: QMS-1439, PR #1440 merged. Style tab: QMS-1441, PR #1442
merged. Point table model: QMS-1443, PR #1445 merged. Point table columns: QMS-1446, PR #1448 merged. Point
table rows: QMS-1447, PR #1449 merged. Changelog line of ticket 5: QMS-1444, PR #1450 merged. Ticket 6 (Track point info
list): QMS-1453, PR #1454 merged. Ticket 7 (Overview map): QMS-1455, PR #1456 merged. Ticket 8 (Filter list): QMS-1457, PR #1458 merged.
Parent ticket of the feature branch: QMS-1459, development tickets QMS-1460 to QMS-1469 written; a split into a1 to a5
(QMS-1460, QMS-1466 to QMS-1469; Tickets, "Feature branch"). a1 merged (PR #1470), a2 (PR #1471), a3 (PR #1472),
a4 (PR #1474), a5 (PR #1475). b split into b1 to b3 (Tickets, "Feature branch"). b1 (QMS-1461) merged
(PR #1478), b2 (QMS-1476) merged (PR #1479). b3 (QMS-1477) merged
(PR #1480). c (QMS-1462) merged (PR #1483). d (QMS-1463) merged (PR #1485).
e (QMS-1464) merged (PR #1487). f (QMS-1465) merged (PR #1488). All development tickets merged; fixes from use on `QMS-1459`
(grid, tooltip, summary, point table, map zoom, help button); documentation page `track-details` in en, de, es, it.
`QMS-1459` checked for its PR to `dev`; changelog line written.

## Goals

1. Any number of graphs, placed freely in a grid; a graph may show more than one value.
2. Layouts ("scenarios") the user saves; each track remembers its own. Project details has the same idea in its setups
   (`CDiaryView::setParts()`, setup id stored in the project).
3. Training data and analysis: deferred (see "Training data (goal 3) — deferred").
4. Tabs, and the parts of "Info" above all, configurable: the user shows and hides information easily.

## Constraints

- Plain, idiomatic Qt/C++ widgets that contributors can read and patch. No HTML/CSS/JS (project details is HTML because
  it must print; this dialog need not).
- Nothing is removed: every function is kept or gets a new concept (inventory).
- New versions read old data; old versions need not read new data, but do not break that on purpose when avoidable
  (user).

## Open questions

- Training data: deferred, see "Training data (goal 3) — deferred".
- "All tracks" gradient limit changed in one track: another open track's legend and map line keep the old range
  until its next update; only the edited track calls `updateHistory()` (`CGisItemTrk.cpp:2082-2085`), the others'
  `sigChanged` sets the spin boxes only (`CDetailsTrk.cpp:531-534`). Seen in a run; same path before a5.

### Check when implementing

- The widget behind the modal arrange dialog repaints during the dialog's event loop (assumed).
- What History allows on read-only tracks.
- Overlay scroll bars that show only while scrolling (`SH_ScrollBar_Transient`, `qstyle.h:681`): worth a try; which
  styles honour it is unknown.
- Activity bands: light activity colours readable under several curves, light and dark scheme (render).
- Doc shot framework: `CShotHandlers`, `CShotSynth` use plot classes (reviewer, not checked).

## Tickets (split decided, not yet written)

Each ticket small enough to review and to test on its own. One ticket at a time: write it, implement it, then revise
the remaining list and its content here. The feature branch's parent ticket is written when its first development
ticket starts. First: the plot bug fix.

### On `dev`, each its own ticket and PR, one changelog line each

1. Plot bug fix (done): QMS-1436, PR #1437: B1–B6, B16, B17, B18, B19, B21. B20 is by design.
2. Limits (done): QMS-1439, PR #1440: mode combo for graphs, gradient, line width and arrows, limits per value, `.qms`
   track version 8 (Limits).
3. Style tab (done): QMS-1441, PR #1442: "Color by", gradient fields at the legend ends, gradient limits per value
   (`CLimitSet`), `.qms` track version 9 (Style window, Limits).
4. Point table, model (done): QMS-1443, PR #1445: own model, selection, scroll position and column widths stay (Point
   table).
5. Point table, columns and rows (done): QMS-1444 (Point table), changelog line PR #1450. Development tickets: QMS-1446
   columns, PR #1448; QMS-1447 row filter, following the focus and range sync, PR #1449.
6. Track point info list (I3) (done): QMS-1453, PR #1454.
7. Overview map (I1) (done): QMS-1455, PR #1456.
8. Filter list with one parameter area (F1–F4) (done): QMS-1457, PR #1458.

4–8 replace today's widget in its tab and are built as self-contained widgets, so the redesign places them as parts
unchanged. The Style tab is no such widget: it was changed in place to keep the PR small. Each PR stays small; its size
is checked before the work starts.

### Feature branch

Parent ticket QMS-1459 (mockups of the main view, arrange and graph dialog in it), branch `QMS-1459`. a to f are its
`development` tickets (user); they merge into `QMS-1459` by PR, no changelog line; the parent gets one when it goes to
`dev`. `dev` keeps today's dialog until then. `QMS-1459` is on `Maproom` and in the fork: a development branch
(`QMS-1460`, …) starts from it in the fork, its PR goes from `kiozen:<branch>` to `Maproom` `QMS-1459`; after each merge
the fork's `QMS-1459` is updated from `upstream`. `QMS-1459` goes to `dev` by PR when all are done.

a. New plot classes (Plot rework); map profile, range tool, screenshot moved to them. Too large for one PR (old
   `plot/` 3380 lines, 8 user files); split into one development ticket each, merged in order:
   1. QMS-1460: `CPlotData`, `CPlotStyle`, `CPlotRenderer`, no widget; unit tests for B8–B14, axis label function, tics
      list. No user yet.
   2. QMS-1466: `CPlotWidget`, `CPlotController`; range tool (`CScrOptRangeTool`) and `CScreenshotDialog` moved to them.
      No range selection, no zoom shared by graphs (a2 interfaces).
   3. QMS-1467: Canvas profile: window/icon behaviour into `CCanvas` (B7); two-click range, range bubble and range state
      in widget and controller; context menu in the controller (B15); `CShotSelfTest`, `CShotHandlers`, `CShotReplay`,
      `shoot/CLAUDE.md`; image of `quickstart-load-file.md`.
   4. QMS-1468: `CDetailsTrk`: graphs in a loop, no `sender()`; x zoom shared by graphs of one x dimension;
      `CPropertyTrk::setupPlot` gone; the controller's context menu (a3) on the details graphs; `IPlot`, `CPlot`,
      `CPlotProfile` and the `*Old` classes deleted, dead with it.
   5. QMS-1469: `ITrack` merged into `CPlotTrack`; `CLimit` without `QSettings` per call and global registry.
b. Graphs and readout; split into one development ticket each, merged in order:
   1. QMS-1461: Graph settings (values, y axis side, x axis, activities); the controller builds any graph from them;
      limits and tic marks of the right axis. The dialog keeps today's three graphs.
   2. QMS-1476: graph dialog and "Limits…" dialog in the graph's context menu, in place of the "Graphs" tab's
      value and limit fields; "No data for this track".
   3. QMS-1477: box with the values at the focus line; a table and a tooltip in place of the three columns (L2).
c. QMS-1462: Main widget: parts in a grid, header buttons, filter window.
d. QMS-1463: Arrange dialog. The scenario as an object in memory with layout and graph values, any number of graphs;
   every opened tab starts with the default; `CGisItemTrk::getGraphSetup()` and its storage go.
e. QMS-1464: Scenarios stored and selected in the header, "*" and the question before changes are lost, graph limits per
   scenario, the track stores its scenario, the built-in scenarios; settings migration.
f. QMS-1465: Track info as four parts: summary, comment, activities, surfaces.

Documentation: each development ticket checks the pages and images that show what it changes. No page shows the track
details dialog yet; a's map profile is in `quickstart-load-file.md` (summary box and profile on the map) and its image.
The page `track-details` describes the dialog; the dialog's help button opens it.

## Inventory

Code: `src/qmapshack/gis/trk/CDetailsTrk.{h,cpp}`, `IDetailsTrk.ui`; plots `src/qmapshack/plot/`; limits
`helpers/CLimit.{h,cpp}`. The widget opens as a canvas tab (`CGisItemTrk::edit()` → `CMainWindow::addWidgetToTab()`).

Decision: **K** keep, **C** change concept, with the section holding the new concept.

### Layout

`splitter1` (vertical): plots on top, then `splitter2` (horizontal): header frame left, tab widget right; `splitter3`
in the Info tab (`CDetailsTrk.cpp:133`). Splitter states, graph checkboxes and the visible tab (by name) are global
settings in `TrackDetails`, not per track.

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| L1 | Plot strip | `framePlot` | Up to 3 plots stacked, always across the full width | C: graphs in a grid, any number (Main widget) |
| L2 | Point/progress/range readout | `labelInfoTrkPt`, `labelInfoProgress`, `labelInfoRange` | Under the plots: hovered point (index, ele, slope, speed, surface, extension tags), progress to it (ascent, descent, distance, moving), selected range (ascent, descent, distance, time) | C: content kept (Readout) |

### Header (left of the tabs, always visible)

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| H1 | Name | `lineName` | Edit the name; tab title follows while typing | K |
| H2 | NoGo marker | `labelNogo` | Icon if the track is a NoGo line | K |
| H3 | Read-only toggle | `toolReadOnly` | Lock/unlock; disabled on device | K |
| H4 | Summary | `labelInfo` ← `getInfo(eFeatureNone)` | Length, ascent/descent, time+speed, moving time+speed, start, end, point count, energy use cycling, invalid data warnings | K: Summary part (Track info) |
| H5 | Energy use cycling | `toolSetEnergyCycling` → `CEnergyCyclingDialog` | Physical model (weights, wind, rolling resistance, cadence, …) giving kcal; enabled only with time, elevation, slope | K: header button (Main widget) |

### Tab Info

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| I1 | Overview map | `CPlotTrack plotTrack` | Track outline with hover marker | C: Overview map |
| I2 | Comment, description, links | `textCmtDesc` | Shows them; links `comment`/`description`/`links` open editors | K: Comment part (Track info) |
| I3 | Track point info list | `CTableTrkInfo treeTrackPointInfo` | Numbered point descriptions; edit, delete, hover sync. Help block instead when empty. Hidden with the main window's "show track info points" | C: Track point info list |

### Tab Style

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| S1 | Colour source | `comboColorSource` | Solid colour, activity, or any data source (incl. categorical surface/way type) | K: Style window |
| S2 | Solid colour | `comboColor` | Fixed colour map | K: Style window |
| S3 | Activity colours | `CSelectActivityColor` | Colour per activity | K: Style window |
| S4 | Gradient legend + min/max | `CColorLegend`, `spinLimitLow/High` | Range of the gradient | K: Style window |
| S5 | Limit mode for the gradient | `toolLimitUsr/Auto/SysStyle` | Track's own / automatic (data min/max) / global | C: Limits |
| S6 | Line width | `spinLineWidth`, `toolUserLineWith`/`toolDefLineWidth` | Width; per track or global | C: Limits |
| S7 | Arrows | `checkWithArrows`, `toolUserArrow`/`toolDefArrow` | Direction arrows; per track or global; off for NoGo | C: Limits |

### Tab Graphs

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| G1 | Show graph 1–3 | `checkGraph1..3` | Hide/show each plot (global setting) | C: Arrange mode |
| G2 | Graph 1 = elevation profile | `CPlotProfile` | Fixed: GPS elevation, DEM elevation, interpolated elevation if enabled | C: one elevation plot, three series (Plot rework) |
| G3 | Graph 2/3 source | `comboGraph2/3` | Any non-categorical data source except elevation; one value per graph; choice is global | C: graph dialog (Arrange mode) |
| G4 | Y range per graph | `spinMin/MaxGraph1..3`, `toolLimit*Graph1..3` | Min/max with three modes each | C: Limits |

### Plots (each of the 3, `IPlot`)

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| P1 | Hover sync | `IPlot::mouseMoveEvent` | Marker follows map, tables, other plots | K |
| P2 | Range selection | `mouseReleaseEventNormal` | Click 1st point, click 2nd → on-plot options (`CScrOptRangeTrk`): hide, show, copy, activity; 3rd click resets | K |
| P3 | Zoom and pan | `wheelEvent`; left drag (`IPlot.cpp:286-293`) | Wheel both axes; Ctrl vertical only, Alt horizontal only; reset; left drag pans | K: functions; the way may change with the plot implementation |
| P4 | Context menu | `IPlot` ctor | Reset zoom, reset range, save PNG, add waypoint, add track point info, cut track | K: functions; how they are offered may change with the plot implementation |
| P5 | Waypoint/info tags | `drawTags`, `drawTagLabels`; `CPlotProfile` | Icons of attached waypoints and numbered track point infos; "Show Labels" toggle (profile only, global) | K |
| P6 | Activity bar | `drawActivities` | Activity icons and colours along the x axis | C: Activities in the graphs |
| P7 | Legend | `drawLegend` | When a plot has 2+ lines (profile: GPS/DEM/Interp.) | K |

### Tab Activity

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| A1 | Set activity | `pushSetActivities` → `CActivityTrk::getMenu` | Whole track (range: via P2) | K: header button (Main widget) |
| A2 | Activity summary | `labelActivityInfo` ← `printSummary` | Per activity: distance, ascent, descent, time/speed total and moving | K: Activities part (Track info) |

### Tab Surface

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| U1 | Surface/way type bars | `CSurfaceWidget` | Share bars per class, "Surfaces in detail"; hints when no database, too short, not in a project | K: Surfaces part (Track info) |

### Tab Points

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| T1 | Point table | `CTableTrk` | Fixed columns: no., time, ele, delta, dist, speed, slope, ascent, descent, position; invalid marking; hover sync one way only (sets the focus, does not follow it: `CTableTrk::setMouseFocus` is empty, `CTableTrk.h:37`); double-click elevation to edit. No extension columns | C: Point table |

### Tab Filter (disabled read-only and during a range selection)

| # | Group | Filters | Decision |
|---|---|---|---|
| F1 | Reduce visible points | Douglas-Peucker, zero speed drift, invalid points, reset hidden, delete hidden | K: filter window (Main widget) |
| F2 | Elevation | Median, interpolate, replace from DEM, offset | K: filter window (Main widget) |
| F3 | Timestamp | New start time, obscure, speed (const / cycle / hike) | K: filter window (Main widget) |
| F4 | Miscellaneous | Remove extension, split segments, subpoints→points, terrain slope, change start point, cut loops, split track | K: filter window (Main widget) |

### Tab Hist.

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| Y1 | History | `CHistoryListWidget` | Select an entry; cut history before/after | K: header button (Main widget) |

### Outside the dialog: other users of the plot classes

| # | Function | Where | What it does | Decision |
|---|---|---|---|---|
| M1 | Map profile | `CCanvas.cpp:981-982` | `CPlotProfile` (elevation) of the selected track, small on the map (icon mode) or as its own window (window mode, `profileIsWindow()`); limits `limitsGraph1` | C: new plot classes, own controller, window/icon behaviour in `CCanvas` (Plot rework 2, 8, 9); shows elevation only, as today |
| M2 | Screenshot | `print/CScreenshotDialog.cpp:113-117`, `144-149` | Builds a full `CPlotProfile` (normal mode) to render the elevation profile under the map image, for print and image; limits `limitsGraph1` | C: renderer without widget (Plot rework 1, 9); shows elevation only, as today |
| M3 | Range tool | `mouse/range/CScrOptRangeTool.cpp:54-58` | `CPlot` (simple mode) with elevation (`ql:ele`); limits `limitsGraphRange` | C: the one elevation plot (Plot rework 9) |

## Main widget

### Parts

Everything the dialog shows becomes a part:

- **Information** (read, hover sync): graphs (any number), readout (L2), overview map (I1), summary (H4), comment (I2),
  activities (A2), surfaces (U1), track point info list (I3), point table (T1). Other parts than graphs once each.
- **Tools** (change the track): style and colour (S1–S7), set activity (A1), filters (F1–F4), energy use (H5), history
  (Y1).
- **Always there** (header): name (H1), NoGo marker (H2), read-only (H3), scenario selector (goal 2).

### Structure

- Information parts are panels in a `QGridLayout` (`addWidget(w, row, col, rowSpan, colSpan)`). Arrange mode defines
  the panels, their spans and the column/row proportions (stretch factors); the widget scales to the available size.
- Normal view is static: no resize handles, no ×, no Parts button. Showing, hiding and placing parts happens only in
  arrange mode.
- No scroll area: the user sets up the scenario to fit the screen. Cells and parts have no minimum size (user), so a dense
  scenario shrinks instead of enlarging the main window.
- Content that does not fit (size varies per track): content adapts first, then a scroll bar only when needed. Text
  wraps, so no horizontal scrolling. Graphs and the overview map draw to the cell's size; the point table and the
  info list scroll their rows.
- Tools:
  - Filters: a tool window as Style (user): the grouped filter names on top, the selected filter's parameters and
    Apply below them (one filter's parameters on screen at a time); as high as the selected filter needs. Closed by
    default, its state is not part of a scenario; disabled read-only and during a range selection.
  - Style: a small tool window from its header button; stays open until closed.
  - History: its icon + text list in a tool window as Style; set activity (menu), energy (dialog): header buttons.
  - On read-only tracks Style, Activity, Energy and Filter are disabled; History as today.
- Rejected: docks (`QMainWindow` in the tab, every part a `QDockWidget` with `saveState()`/`restoreState()` as the
  main window's, `CMainWindow.cpp:170`, `598`: a second dock system, a grid of N graphs is awkward); tabs kept with
  configurable content.

To build on: project details setups (`gis/prj/CDetailsPrj.cpp:398-419`, `CDetailsPrj.h:55-98`).

### Scenarios

As project details setups (`CDetailsPrj.cpp:41-43`, `458-474`, `CDetailsPrj.h:77`):

- Fixed scenarios in the resources, user scenarios in files (e); fixed ones changeable, with reset.
  Save / save as / rename / delete in the header (`CDetailsPrj.h:55-60`); a changed scenario is marked (*).
- Ids are fixed: renaming keeps the id and tracks keep their scenario (project details makes a new id from the name,
  `CDetailsPrj.cpp:587`).
- The track stores the scenario id in the `.qms`; unknown id → default, as for a new track. Switching is always allowed,
  also on read-only and device tracks, and never adds a history entry; the id is saved with normal tracks, not on
  devices (as projects, `gis/prj/IGisProject.cpp:271-279`).
- What a graph shows belongs to the scenario only (user), a track has no values of its own: a track that needs others gets
  a scenario by "Save as". Values the track lacks: "No data for this track" or missing lines (user).
- Where a setting belongs:
  - Scenario: the grid (parts, cells, spans, proportions); per graph its values, sides, x axis and activities; graph
    limits per value; point table columns; "Show Labels"; readout shown.
  - Track: scenario id, its own graph limits, colour and gradient, its own line width and arrows, energy parameters.
  - All tracks: default line width and arrows, "All tracks" limits of the gradient,
    surface details (`TrackDetails/surfaceDetails`), filter parameters, activity colours.
  - Not stored: filter window, point table row filter, overview zoom toggle. Graph colours come from the theme.
- Graph limits: part of the scenario, without modes (user). An empty field is automatic, a number applies to all tracks
  with the scenario once it is saved. "Only this track" gives a track its own limits or automatic ones. The profile on the map uses them too (`CCanvas.cpp:990`). The gradient
  keeps its modes: it colours the line on the map.
- A change never alters the stored scenario, only "Save" and "Save as" do (user). Closing the tab or switching the
  scenario with unsaved changes asks "Save / Discard / Cancel", Cancel is the default (user); no question if the track
  itself goes away or QMapShack quits, the changes are lost then (user).
- One built-in scenario, "Standard": the layout of d (user).
- Several tabs with one scenario: the "*" mark is per tab; saving in one tab updates the other open tabs with that
  scenario unless they have unsaved changes of their own.

### Old settings

`showGraph1..3`, `splitterSizes1..3`, `visibleTabName`, `propGraph2/3` and `Limits` are read no more and stay in the
configuration (user): `saveConfig()` does not clear it, and an older version still finds them. `CTableTrk` takes the
columns of `trackPointListState` over. `lineScale`, `showArrows` stay as the "All tracks" values for line width and
arrows.

## Arrange mode

- **Dialog:** modal, with a grid editor built from `QTableWidget`; the widget behind it follows each change. The dialog
  copies the scenario when it opens; OK keeps the changes and marks the scenario (*), Cancel restores the copy.
- **Grid:** rows and columns set by two spin boxes (user); proportions by dragging the column and row headers
  (`QHeaderView::sectionResized`, `qheaderview.h:157`). The dialog rebuilds the table from the scenario data after
  each change, so the rules are ours:
  - adding a column/row: no span grows, the new cells are empty;
  - removing the last column/row: only if it is empty, a part in it or reaching into it blocks it (user). The spin box
    stops there and the dialog names the parts in the way.
- **Dragging** (user; merge and split buttons dropped for it):
  - an edge or corner changes the span, it stops at the next part; Shift + arrow keys move the right and lower edge;
  - the middle moves the part to empty cells; onto another part the two swap their cells, and so their sizes; Ctrl +
    arrow keys move it by one cell.
- **Placing a part:** per cell, right-click, double-click or the Menu key opens a menu of the free parts plus "New
  graph"; a "Set part" button does the same for the selected cells, the part fills them. A read-only list of unused
  parts beside the table.
- **Readout:** not in the grid but above it across the full width, its height is fixed (user); a check box in the dialog
  shows or hides it, the scenario stores that.
- **New graph:** placed without data, the user opens its graph dialog and selects the values (user).
- **Graph dialog:** values, left/right axis (at most two units), one x axis (distance or time); offers only values that
  work over that x axis. Opened from the arrange dialog ("Edit graph…") and from the graph's context menu
  in normal view; a change belongs to the scenario. A graph whose value the track lacks keeps its place and shows "No
  data for this track".
- Rejected: arranging in place on the live widget (handles, "+" cells, draggable borders); a grid grown by drops; a
  split tree; dragging from a parts list; a minimum size of the cells.

## Plot rework

### Plotting: own classes, not Qt

- Qt Charts: deprecated since Qt 6.10 (doc.qt.io/qt-6/qtcharts-index.html).
- Qt Graphs 2D: QML only. The 2D container `GraphsView` is a QML type; `QGraphsView` is a private header; the
  GraphsWidgets module of 6.10.0 holds only 3D items (`/opt/Qt/6.10.0/gcc_64/include/QtGraphsWidgets`). From widgets
  only through `QQuickWidget` and QML, against the constraint of plain Qt/C++ widgets.
- Range selection and per-axis zoom: not mentioned in the Qt Graphs 2D docs; would stay own code.
- Hardware-accelerated rendering (Metal, DirectX, OpenGL/Vulkan); a software renderer is not mentioned.
- Both GPLv3 or commercial, no LGPL; QMapShack is GPLv3 or later.
- Not installed with the system Qt 6.10.2 used by the build; `qt6-graphs-dev` 6.10.2 is in the package sources.

Must keep: points along the track (waypoint and track point info tags), range selection with its on-plot options,
activity bar, hover sync with map and tables.

### Layers

Users today (grep): `CDetailsTrk.cpp:107-109` (3 interactive plots), `CCanvas.cpp:981` (profile, icon/window),
`CScrOptRangeTool.cpp:54` (simple), `CScreenshotDialog.cpp:115`, `147` (image), `shoot/CShotSelfTest.cpp:468`.

| Layer | Class | Knows | Does |
|-------|-------------------|-------|------|
| Data | `CPlotData` with a list of series | nothing of Qt widgets or tracks | series (label, unit, colour, points in x space, y axis id), y axes, x markers (waypoints, info points), x ranges (any labelled, coloured range: activities, selection; later laps, climbs), y bands per y axis (later zones), focus x |
| Style | `CPlotStyle` | — | a value instead of `eModeNormal/Icon/Window/Simple`: scales, labels, legend, line width, interaction on/off |
| Render | `CPlotRenderer` | data + style | layout (margins, axes, legend) and painting into any `QPainter`/`QRect`; used by widget, screenshot, print, export |
| Widget | `CPlotWidget : QWidget` | renderer, data | buffer (DPR-aware), shows the zoom range, reports wheel and drag; mouse → signals in x values (hover, click, range by two clicks, context menu); no track, no singletons |
| Track | `CPlotController : QObject, INotifyTrk` | track, properties, limits | builds series from the track (elevation, DEM, interpolated, any property), maps x ↔ track point, range state, context menu actions |

### Decisions

1. Renderer separate from the widget.
2. One controller per graph, in the dialog as for the canvas profile and the range tool. A range is started and ended
   in one graph.
3. Horizontal zoom/pan shared among graphs with the same x dimension (distance or time), linked by the dialog;
   vertical zoom per graph.
4. Up to two y axes per graph (left and right).
5. Selection and activities placed by the x value (distance/time) of their begin and end track points, not by point
   index.
6. Limits per value instead of per graph slot (see Limits).
7. Gestures as today: left drag pans, two clicks make a range.
8. Window/icon behaviour (flags, Esc, geometry, click opens the editor) moves into `CCanvas`.
9. Canvas profile, range tool, screenshot, self test and the doc shot framework (`shoot/CShotReplay.cpp:231-235` calls
   `IPlot::slotStopRange` by name) move to the new classes on the branch. `CCombineTrk` keeps its preview
   (`CPlotTrack`, `gis/trk/ICombineTrk.ui:207`). Old classes deleted before merge.
10. Names: `CPlotData` (new content), `CPlotStyle`, `CPlotRenderer`, `CPlotWidget` (replaces `IPlot`, `CPlot`,
    `CPlotProfile`), `CPlotController`; `CPlotAxis` (new content: one value class for linear and time axes,
    replaces `CPlotAxisTime`); `ITrack` merged into `CPlotTrack`.
11. An x dimension may have no track mapping (e.g. duration for a best-effort curve): no hover sync, no range.
12. One range statistics function feeds the summary, the readout line, the range bubble and later a lap table.

### a1 (QMS-1460): interfaces

None of the three knows `CMainWindow`, `IUnit`, `CGisItemTrk` or a widget: the controller (a2) resolves units, time
zone, map font and track data and hands over plain values. That keeps them linkable into a unit test (`IUnit.cpp`
includes `CMainWindow.h`). `NOFLOAT` comes from `units/IUnit.h`, macro only.

- `CPlotData`, a copyable value, no `QObject`:
  - `CPlotAxis::Kind { eLinear, eTime }` is the x type; replaces `CPlotData::axistype_e`, later `property_t::axistype_e`.
  - `axis_t { label, unit, scale }` for x and for each y side (`enum class YSide { eLeft, eRight }`); `scale` turns the
    stored value into the shown one (m → km).
  - `series_t { label, side, points, idxTotal, color }`: y `NOFLOAT` is a gap; an invalid colour takes the renderer's
    series colour by index. `addSeries()` drops points with x `NOFLOAT` (B11).
  - `marker_t { x, y, icon (QIcon), label }`: y `NOFLOAT` draws no stem (B10).
  - `xrange_t { x1, x2, color, label }` for activities (invalid colour: no activity); selection and focus as x values of their own.
  - `xExtent()`, `yExtent(side)` ignore `NOFLOAT`; `valueAt(series, x)` interpolates (selection ends, later readout).
- `CPlotStyle`, a plain value: font, line width, which parts show (axis labels, scales, legend, markers, marker
  labels, activities), frame (none, rounded for the icon). `normal()`, `icon()` and `simple()` give today's modes;
  the window mode is the same as `normal()`. No colour: colours are resolved at render time (README_CODING rule 3).
- Colours (decided): the renderer resolves them from the `QPalette` passed to `render()` (background `Base`, text and
  axes `Text`, grid `Mid`); series, selection, focus and zoom bar colours are light/dark pairs in `CPlotRenderer`, chosen
  by the passed palette's lightness. Plots follow a dark scheme from a2 on.
- `CPlotRenderer(const CPlotData&, const CPlotStyle&)`:
  - view: visible x range and y range per side; default the data extent.
  - `layout(QRect)` gives the graph area and the margins it needs; `setMinMargins()` lets graphs in a column align.
  - `render(QPainter&, QRect, QPalette)`; `xAt(px)`, `pxOf(x)` for the widget.
  - clipping and interpolation in `qreal`, not `int` (B8, B9); "No or bad data" draws nothing else.
  - series colour by index from a list long enough to repeat without reading past it (B14).
- `CPlotAxis`, a value class for both x kinds (decided): range, tics as a list from a const function, label by a
  function, no printf formats, `std::log10`; time with a `QTimeZone` (B13) and day/date steps past 60 h (B12).

Tests `src/qmapshack/plot/test/` (`QT_QPA_PLATFORM=offscreen`, the renderer draws text): B8–B14 as above, tic lists
and labels of both axis kinds, empty/flat/one-point data.

Steps, each stopped for a build and test before the next:

1. [x] Rename the old classes (Names).
2. [x] `CPlotAxis` with its tests (tics, labels, B12, B13).
3. [x] `CPlotData` with its tests (B11, extents, `valueAt`).
4. [x] `CPlotStyle` and `CPlotRenderer` with their tests (B8, B9, B10, B14, empty data).

Names (decided): the old `CPlotData`, `CPlotAxis`, `CPlotAxisTime` become `CPlotDataOld`, `CPlotAxisOld`,
`CPlotAxisTimeOld` (files renamed alike, a mechanical rename in their users; `CPropertyTrk.h` drops its unused
include); the new classes take `CPlotData` and `CPlotAxis`. a5 deletes the `*Old` classes.

### a2 (QMS-1466): interfaces

Users: the range tool and the screenshot dialog. Decided: no two-click range, range bubble or range state (a3, first
user the canvas profile window); no zoom shared by graphs (a4, `CDetailsTrk`); the screenshot gets no widget and no track
registration, and paints with a light palette (white paper, today's white background); the range tool passes the app's
palette.

- `CPlotWidget : QWidget`, no track, no singletons:
  - `setData(const CPlotData&)`, `setStyle(const CPlotStyle&)`; owns a `CPlotRenderer`; buffer in device pixels
    (`devicePixelRatioF()`), redrawn on a data, view, size or palette change.
  - hover: `sigHover(qreal x)`, `NOFLOAT` outside the graph area and on leave; a left click without move:
    `sigClicked(qreal x, QPoint pos)`.
  - pan and zoom as the old plot (decided): left drag pans x and y, wheel zooms around the cursor (no modifier both,
    Ctrl y, Alt x), one step per event by the delta's sign, `QApplication::keyboardModifiers()`, Alt reads the wheel's
    x; both kept inside the data's extent (`CPlotAxisOld::zoom()`, `move()`); `setFlipWheel(bool)`; the tooltip as today.
  - context menu: "Reset Zoom", enabled while zoomed. Today's simple mode lists the other actions disabled.
- `CPlotController : QObject, INotifyTrk(eVisualPlot)`, one widget in a2:
  - `CPlotController(CGisItemTrk&, CPlotWidget*, const QString& ownerTag, QObject* parent)`, `setProperty(key)`.
  - `static CPlotData profileData(const CGisItemTrk&)`: GPS, DEM, interpolated, waypoints, info points, as
    `CPlotProfile::updateData()` in normal mode; a3's canvas profile uses it too.
  - `static CPlotData propertyData(const CGisItemTrk&, const CPropertyTrk::property_t&)`, as `CPlot::updateData()`.
  - `updateData()` rebuilds; `setMouseFocus()` sets `focusX`; `setMouseRangeFocus()` sets `selectionX1/X2` through
    `getVisibleRange()`.
  - hover: `setMouseFocusByDistance/Time(…, eFocusMouseMove, ownerTag)` behind the range state test of
    `IPlot.cpp:324-332`; click: `eFocusMouseClick`, refused: `CFadingIcon` "NotPossible" on the widget; the visible
    canvas is updated after both, as today.
  - resolves map font, units, `IUnit` time zone, `flipMouseWheel()`, the arrow cursor on enter and leave.
- Screenshot: `CPlotRenderer(CPlotController::profileData(*trk), CPlotStyle::normal(mapFont))` into the image, a
  light `QPalette` built there (`CUiTheme` has none, `common/theme/CUiTheme.h`).
- Range tool: widget and controller, `CPlotStyle::simple()`, property `"ql:ele"`, minimum height 50.
- Tests: `plot/test/test_CPlotWidget.cpp` (offscreen): hover and click in x values, pan, wheel by modifier and delta,
  reset, buffer size by DPR. The controller reads a `CGisItemTrk` (`CGisItemTrk.cpp:25` includes `CMainWindow.h`):
  no unit test, checked by a run of the range tool and the screenshot.
- Size (estimate): about 1000 lines added (widget 350, controller 350, widget test 250, users 80); a1 added 2529.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] `CPlotController::profileData()`, `propertyData()`; the screenshot moved to them.
3. [x] `CPlotWidget` with its tests.
4. [x] `CPlotController` track wiring; the range tool moved to widget and controller.

### a3 (QMS-1467): interfaces

Users: the canvas profile (icon and window) and the shot framework's probe plot. `CDetailsTrk` keeps `CPlotProfile`
and `CPlot` until a4: its graphs stay `IPlot`, and so do the self test case on the details tab's profile
(`CShotSelfTest.cpp:2437`), the `IPlot` loop of `CShotReplay::clear()` and the `IPlot` handler in `CShotHandlers`.

Today (read): `CCanvas::slotCheckTrkOnFocus()` builds `CPlotProfile` as `eModeWindow` or `eModeIcon`
(`CCanvas.cpp:981`); `IPlot`'s constructor sets `Qt::Tool` and `WA_DeleteOnClose` for a window, its destructor resets
the track's range mode by owner tag and, for a window, drops the track's user focus, saves the geometry through the
parent canvas and redraws it (`IPlot.cpp:98-120`); Esc deletes the plot in every mode (B7, `IPlot.cpp:244`). The icon
opens the track details on a left press (`IPlot.cpp:348`) and is highlighted while under the mouse or focused
(`IPlot.cpp:689-697`). The range: first click takes the track's range mode and focuses, second click shows
`CScrOptRangeTrk` as a child of the plot, third click ends it (`IPlot.cpp:410-494`); the bubble's pointer is painted by
the plot (`drawDecoration()` calls `scrOptRange->draw(p)`); a drag closes it. The window's context menu: Reset Zoom,
Reset Range, Save..., Add Waypoint, Add Trackpoint Info, Cut Track..., Show Labels (`IPlot.cpp:79-93`,
`CPlotProfile.cpp:41-57`, setting `Plot/showWptLabels`). With labels off, the label of a waypoint within 10 px of the
focus is drawn above the graph (`IPlot.cpp:1093-1117`). The elevation limit `internalEle` applies, and follows its
`sigChanged` (`CPlotProfile.cpp:32-34`, `169-177`). Not in the new classes yet: range state, bubble, the context
menu's track actions, the hover label, a limit in the controller, the icon's highlight.

Settled from the code (open points were Decisions 1 to 4):

- `CCanvas` holds `QPointer<CPlotWidget> plotTrackProfile` (`objectName` `plotTrackProfile`) and a `CPlotController`
  child of it, owner tag from the canvas' `objectName`: a generated unique key (`CCanvas.cpp:125`), and every canvas
  builds its own profile of the focused track (`CCanvas.cpp:981`). A shot address uses `plotTrackProfile` where it is
  unique, else the canvas' path (`CShotAddress.cpp:110-134`; `key_` names are never used, `:54-56`).
  - Window: `Qt::Tool`, `WA_DeleteOnClose`, `CPlotStyle::normal()`, the track name as window title. Icon: as today,
    `CPlotStyle::icon()` with the track name as `title`.
  - An event filter on the widget: Esc closes a window only (B7); `QEvent::Close` drops the track's user focus and
    redraws. Every delete goes through one `CCanvas` function that saves a window's geometry first (today the
    destructor does that on every delete, including a focus change and `showProfileAsWindow()`).
  - Icon: click (`sigClicked`, no drag) opens the track details unless the track is on a device.
- `CPlotWidget`: `pxOf(x)` public (shot handler); `setHighlight(bool)` for the frame, set by the widget itself while
  under the mouse, by the controller while focused; an overlay painted after the graph for the bubble's pointer.
- `CPlotController`:
  - `setProfile()`: `profileData()` plus the `internalEle` limit (`limitRange()`, rebuilt on `sigChanged`), as an
    alternative to `setProperty()`.
  - Click mode as `IPlot`: range (window, probe; `IPlot.cpp:410-494`), focus (range tool, as a2; `388-408`), none
    (icon; `364`).
  - Range state `eIdle`, `e1st`, `e2nd` as `IPlot`, `isSelectingRange()`, slot `slotStopRange()`; the bubble
    `CScrOptRangeTrk` a child of the widget, closed on a drag and on stop; the destructor resets the track's range mode
    by owner tag.
- Renderer: the hover label of a marker near `focusX` while `showMarkerLabels` is off.
- Shot framework: a `CPlotWidget` handler (x value through `xAt()`/`pxOf()`); `CShotReplay::clear()` stops ranges and
  resets zoom of `CPlotController`s too; the probe plot becomes a widget and controller in click mode range;
  `shoot/CLAUDE.md` names both surfaces.
- Documentation: `quickstart-load-file` (text line 55 and its image) checked against a replay of the branch.

Decisions:

1. The window's context menu moves to the controller in a3, B15 fixed on the way; a4 reuses it for the details graphs.
2. Hover label and Show Labels in a3: Show Labels switches `showMarkerLabels`, setting `Plot/showWptLabels` kept; the
   renderer draws the label of the marker nearest `focusX` within 10 px while `showMarkerLabels` is off, in palette
   colours; renderer tests for both.
3. The bubble's pointer: `CPlotWidget::setOverlay(std::function<void(QPainter&)>)`, called in `paintEvent()` after the
   buffer; the controller sets it to the bubble's `draw()` and clears it when the bubble closes; a widget test. The
   bubble's placement inside the widget (`IPlot.cpp:456-478`) moves to the controller.
4. The icon opens the track details on `sigClicked` (release without drag), not on the press; a drag only pans.
5. Window and icon follow the app's palette (a1: dark scheme from a2 on); today's window is white.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] `CPlotWidget`: `pxOf()` public, highlight, overlay; renderer hover label; their tests.
3. [x] `CPlotController`: `setProfile()` with the limit, click modes, range state and bubble, context menu (B15).
4. [x] `CCanvas`: profile as widget and controller, window and icon behaviour (B7), one delete function.
5. [x] Shot framework: handler, `CShotReplay::clear()`, probe plot, `shoot/CLAUDE.md`; `selftest` run.
6. [x] `quickstart-load-file`: replay of the branch against text and image; the zoomed image retaken in all four
   languages (new icon look).
7. [x] Translations of the controller's menu entries; Clang-Tidy and Clazy.

Run by hand: the bubble's four options, Save, Add Waypoint, Add Trackpoint Info, Cut Track, and the profile when
its track is deleted (`profileGone`).

### a4 (QMS-1468): interfaces

User: `CDetailsTrk`'s three graphs. After it nothing builds `IPlot`, `CPlot` or `CPlotProfile`, so a4 deletes them, the
`*Old` classes only they use, and the shot framework's `IPlot` loop (`CShotReplay::clear()`) and handler
(`CShotHandlers`), which fails `selftest` once no case can replay it (`shots.py:767-768`).

Today (read): `plot1` `CPlotProfile`, `plot2`/`plot3` `CPlot`, each its own owner tag (`CDetailsTrk.cpp:130-143`);
`slotSetupGraph()` tells the combos apart by `sender()` and calls `CPropertyTrk::setupPlot()` (`:772-785`); `CPlot`
applies the property's graph limit and follows its `sigChanged` (`CPlot.cpp:44-50`, `99-108`), the range tool's plot
none; `slotMouseClickState()` clears the range label and the other plots when a range ends (`:659-667`), which
`CGisItemTrk::resetMouseRange()` already does through every visual (`CGisItemTrk.cpp:2631`).

Decided:

1. One controller per graph, as a2/a3 (Plot rework Decision 2 moves to b): `CPlotWidget::setXView(extent_t)`; in its
   loop `CDetailsTrk` hands a graph's `sigViewChanged` to the other graphs of the same x kind (`CPlotAxis::Kind`).
   `setXView()` keeps the view inside the data's extent and emits `sigViewChanged` only on a change, so a linked graph's
   bubble closes; a guard in `CDetailsTrk` keeps the link from feeding back, as graphs whose extents differ clamp
   differently. Reset Zoom resets the x view of all linked graphs; a data update resets each (`setData()`), as today.
   A range is started and ended in one graph, as today.
2. Dead code goes in a4 (`CLAUDE.md`), not a5.

Settled from the code:

- `CDetailsTrk`: `struct graph_t { CPlotWidget*, CPlotController*, QCheckBox*, QComboBox*, limit_widgets_t }`, three
  in an array; graph 1 `setProfile()`, graphs 2 and 3 `setProperty(key, true)`; click mode range;
  `addTrackActions()`, Show Labels on graph 1 only (as `CPlotProfile`); combos connected by lambdas with the index, no
  `sender()`; `objectName` `plotGraph1` to `plotGraph3`. `slotMouseClickState()` gone; settings keys unchanged.
- `CPlotController::setProperty(key, bool withLimit)`: with the limit, the graph limit of `key` (`limitRange()` with
  the property's factor), rebuilt on its `sigChanged`; the range tool passes false. Data is built while hidden too
  (`CPlotProfile` did; `propertyData()` is one loop).
- `CPropertyTrk::setupPlot()` and its `plot/CPlot.h` include gone.
- Shot framework: the self test case "a range started in a plot…" (`CShotSelfTest.cpp:2440`) uses `plotGraph1` and
  its controller; `shoot/CLAUDE.md:309-313` names the details graphs' address. A case after it checks the x link:
  a wheel on graph 1 zooms graph 2 (distance) alike, not graph 3 (time); Reset Zoom on graph 2 resets graph 1's x.
  Further cases: graphs 2 and 3 within their graph limit, a graph hidden and shown by its check box, Show Labels on
  graph 1 only. No scenario addresses them
  (`grep -rl 'CPlotProfile\|framePlot' doc/`).
- Tests: `test_CPlotWidget.cpp`: `setXView()` clamps, emits once on a change, none when equal.
- Documentation: no page shows the track details dialog.
- Size (estimate): about 250 lines changed.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] `CPlotWidget::setXView()` with its test; `CPlotController::setProperty(key, withLimit)`.
3. [x] `CDetailsTrk`: graphs in a loop, x zoom link; `CPropertyTrk::setupPlot()` gone.
4. [x] Shot framework: self test case, `shoot/CLAUDE.md`; old plot classes and their shot handler deleted; `selftest` run.
5. [x] Translations: no new strings, the contexts of the deleted classes removed; Clang-Tidy and Clazy.

### a5 (QMS-1469): interfaces

Today (read and run):

- `ITrack` has one subclass, `CPlotTrack`; users are `CDetailsTrk` (a track) and `CCombineTrk.cpp:197` (a point list,
  drawn as outline through `ITrack::draw()` and its buffer).
- `CLimit::getMin()`/`getMax()` create a `CSettings`, so a `QSettings`, on every call in every mode
  (`CLimit.cpp:79`, `:102`; `CSettings.h:27-33`). `CGisItemTrk::drawColorized()` calls them per point
  (`CGisItemTrk.cpp:1990`), on each redraw of the GIS layer, not on a paint: run, one pan of a 605 point track coloured
  in "Automatic" gave one `drawItem()` and 1208 `getMin()` (gdb), a hover none.
- "All tracks" reads `<cfgPath>/<source>/min|max` with the track's `getMin`/`getMax(source)` as default: until
  someone sets a value, every track in that mode shows its own data range. `setMin`/`setMax` write the key (on disk
  at once, run) and walk `allLimits`; `updateSys(src)` compares mode and source, not `cfgPath`, so a Style change also
  signals the graph limits of that value.
- Groups: `TrackDetails/Limits` (graphs), `TrackDetails/Style` (gradient), `CGisItemTrk.h:778-779`. The tests give a
  path and a temporary config file (`qlOpts`, `test_CLimit.cpp:60-63`); `test_CLimitSet` builds its set as a member,
  before `initTestCase()` sets `qlOpts`.

Decided:

1. `CLimitShared` (`helpers/CLimitShared.{h,cpp}`, `QObject`): the "All tracks" values of one settings group.
   `CLimitShared(const QString& cfgPath)`; `qreal getMin(const QString& source) const`, `getMax` alike: the stored
   value, else `NOFLOAT` (`CLimit` then takes the track's range, computed only then); `setMin(source, val)`,
   `setMax(source, val)`: cache, write the key outside the lock, `emit sigChanged(source)`. `drawColorized()` reads
   the two limits once per draw, not per point. A source is read from the settings on its first lookup (mutable cache, "not stored"
   kept apart from a value), not in the constructor: `test_CLimitSet`'s member is built before `qlOpts`. A mutex
   guards the cache: `drawColorized()` runs in `CGisDraw` (a `QThread`), the setters hold no `mutexItems`.
2. `CLimit` and `CLimitSet` take a `CLimitShared&` instead of `cfgPath`. `CLimit` connects to the store's
   `sigChanged` and emits its own when in `eModeSys` for that source; in `eModeSys` `setMin`/`setMax` leave the emit to
   the store, so each limit emits once. `allLimits`, `updateSys()` and the `CSettings.h` include gone.
3. `CGisItemTrk`: two stores, `static CLimitShared& sharedGraphLimits()` and `sharedColorLimits()`, function-local
   statics in `CGisItemTrk.cpp` with the two paths of today. Settings keys unchanged.
4. `ITrack` into `CPlotTrack`: its members and functions private there, `draw(QPainter&)`/`draw()` as
   `drawOutline(QPainter&)`/`renderOutline()`; `plot/ITrack.{h,cpp}` and their two `CMakeLists.txt` lines gone.
   Behaviour unchanged.

Settled from the code:

- Tests: `test_CLimitShared.cpp`: fallback when not stored, stored value read from the config file, set writes and
  emits once with the source, two stores of different paths apart. `test_CLimit`, `test_CLimitSet`: a store per test
  instead of the path; `sysLimitIsShared` unchanged in what it checks, plus one emit for the limit that was set.
- Shot framework: `CShotSelfTest.cpp:2461-2477` uses `CLimit` only through the track; no change. The overview map
  and the combine dialog are checked with `selftest`.
- Translations: no new strings; `ITrack` has no `tr()`.
- Documentation: no page shows the track details dialog or the colour limits' settings.
- Size (estimate): about 200 lines changed.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] `CLimitShared` with its test; `CLimit`, `CLimitSet`, `CGisItemTrk` use it; `test_CLimit`, `test_CLimitSet`.
3. [x] `ITrack` merged into `CPlotTrack`.
4. [x] Clang-Tidy and Clazy; `selftest`; plan State and work list.

### b1 (QMS-1461): interfaces

Today (read):

- `CPlotController` shows the profile or one property (`setProfile()`, `setProperty()`), on the left axis only:
  `updateData()` and `limitRange()` never use the right one. The renderer draws both axes, `CPlotWidget` pans, zooms
  and limits both.
- The x axis belongs to the property: time for `internalProgress` and `internalSpeedTime`, else distance
  (`CPropertyTrk.cpp:54-60`). `internalSpeedDist` and `internalSpeedTime` both return `p.speed`
  (`CKnownExtension.cpp:188-194`); each has its own limits, as `CLimitSet` goes by key.
- `drawGrid()` puts the tic marks at the right edge at the left axis' tics (`CPlotRenderer.cpp:579-583`).
- A property's y label carries its unit (`yLabel`), the profile's axis has label and unit apart.
- Markers stand on the axis of the first series; only `profileData()` adds markers, DEM and interpolated elevation.
- Activities: fill and legend are drawn; `CPlotStyle::showActivities` is on in all three graphs, the default scenario
  wants one (Activities in the graphs).
- `setMouseFocusByTime()` ends its search at the first point farther away than the best one
  (`CGisItemTrk.cpp:2494-2500`): with any value over time, check a track with points without time.

Decided:

1. The graph decides the x axis: distance or time. Every value works over both, but "Progress" over time only. The
   graph dialog (b2) lists speed once, with one set of limits (Limits decision 3); a track with limits for both speeds:
   the one in user mode wins, else the one over distance (as Limits decision 5). b1 changes the graph setting and the
   controller only: the "Graphs" tab keeps both entries and their limits until b2 merges them.
2. An axis covers the ranges of all its values: from the lowest lower to the highest upper bound, each value's bound
   from its limit, else from its data. Left and right on their own. A tight limit shows no effect while another value
   on the axis needs more room.
3. One controller per graph, as since a4 (Plot rework Decision 2, changed).
4. "Elevation (DEM)" is a value of its own, with the limits of elevation. Elevation brings the interpolated line while
   the filter's preview is on (no value to choose) and the markers, their stems on the elevation line. Graph 1, the map
   profile and the screenshot show elevation and DEM, as today.
5. Grid lines and the dotted lines at the data's minimum and maximum: left axis only (right, if there is no left). The
   right edge has the tic marks of the right axis, else those of the left.
6. The scale labels regular tics only: all, or every 2nd, 5th or 10th where they would overlap, the two ends in a very
   low graph. The data's minimum and maximum are numbers inside the graph, beside their axis, one digit finer than the
   tics.
7. "Progress" is a distance: its axis changes the unit with the track's length, as the distance axis does. Its limits
   stay in the unit of the "Graphs" tab. Elevation has one unit.

Settled from the code:

- `plot/CPlotSetup.h`, a value class: `struct value_t { QString key; CPlotData::YSide side; }`, `QList<value_t> values`,
  `CPlotAxis::Kind xKind`; `static CPlotSetup profile()` (elevation and DEM over distance); the
  DEM's key is a constant there, not in `CKnownExtension`, as it is no data source of the track.
- `CPlotController::setSetup(setup, withLimit)` replaces `setProperty()` and `setProfile()`; `static plotData(trk,
  setup)` replaces `profileData()` and `propertyData()`; `limitRange()` takes track, data, setup and side. A value the
  track lacks is left out. A side takes label, unit and factor from its first value, its label names all its values but
  the DEM; a value of another unit on that side is left out (the dialog of b2 does not offer it).
- Labels as today: the elevation line is "GPS" if the graph also has the DEM or the interpolated line, else it has its
  short name.
- Activities off: `CPlotStyle::showActivities` of the graph's widget.
- `CPlotData::marker_t` gets its `side`, as elevation need not be the first value.
- `CPropertyTrk::property_t`: `getX` and `yLabel` gone; `axisType` stays until b2, for the "Graphs" tab's entries.
- `setMouseFocusByTime()` skips points without time.
- Users: `CDetailsTrk`, `CCanvas`, `CScreenshotDialog`, `CScrOptRangeTool`, the probe plot of `CShotSelfTest`.
- Tests: `test_CPlotRenderer`: tic marks at the right edge with one and with two axes, a marker's stem on the right
  axis. `selftest`: the probe plot with elevation left and speed right, over distance and over time; the limits of both
  sides; hover over time on a track with points without time.
- Same look as before: images of the three graphs, the map profile (icon, window), the range tool and the screenshot,
  made with the build before b1 and after it, compared.
- Translations: no new strings expected. Documentation: no page shows the dialog; `quickstart-load-file` shows the map
  profile, checked by `replay`.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] Images of today's graphs, for the comparison.
3. [x] `CPlotRenderer`, `CPlotData`: tic marks of the right axis, a marker's side; tests.
4. [x] `CPlotSetup`; `CPlotController` builds from it; its users; `CPropertyTrk`, `setMouseFocusByTime()`.
5. [x] `selftest` cases; images compared.
6. [x] Clang-Tidy and Clazy; `selftest`; plan State.

### b2 (QMS-1476): interfaces

Today (read):

- `CDetailsTrk` holds the settings of a graph in the "Graphs" tab: `comboGraph2/3` (one value each, stored as
  `propGraph2/3`), mode and min/max per graph. Graph 1 is fixed to `CPlotSetup::profile()`.
- `CPlotSetup` holds values, sides and the x axis, not the activities.
- A value the track lacks, or of another unit than its side, is left out by `plotData()`; with none left the renderer
  writes "No or bad data.".
- Without x ranges the first series has the plain fill (`CPlotRenderer::drawSeries()`).
- Speed is two sources with limits of their own; `nameLongText` is "Speed over Distance*" / "Speed over Time*". The
  "Style" tab offers both for the gradient.
- `CLimit::takeStored()` already lets user limits win over others.
- "Show Labels" is in the menu of graph 1 only; the setting `Plot/showWptLabels` is shared with the map profile and the
  screenshot.

Decided:

1. Graph dialog as in the parent ticket's mockup: x axis, a row per value (check box, name, side, line colour, unit),
   "Show activities", OK and Cancel. The graph follows each change; Cancel restores it, as in the arrange dialog.
2. Sides: a value checked goes to the side with its unit, else to the empty one; if both hold another unit, its row is
   disabled. Changing the side of a value with the other side in use swaps the two sides.
3. Rows: elevation, elevation (DEM), then the track's numeric values. A value the track lacks is not listed and
   takes no axis (since c). "Progress" only over time. OK needs at least one value.
4. Speed is one row, "Speed*". Its limits: those over distance, unless only those over time are in user mode; merged
   when the track is read. The "Style" tab keeps both entries.
5. "Limits…": a row per value of the graph (elevation and DEM share one), mode, min, max. Works at once, as the fields
   today; only a Close button. Progress stays in m.
6. "Show Labels" in every graph's menu, enabled while the graph shows elevation.
7. The "Graphs" tab keeps the three check boxes to show a graph, named by the graph's values, until c.
8. The graphs' setups are stored as text; since c in the track, from d on in the scenario, see "Scenarios".
   Defaults: today's three graphs.

Settled from the code:

- `CPlotSetup`: `bool showActivities`, `toStringList()`, `fromStringList()`, `operator==`, the rules of 2 and 3; it knows
  no track, so `profileSetup()` and the key of a value's limits are in `CPlotController`.
  `plotData()` adds no x ranges without `showActivities`; `CPlotStyle::showActivities` stays for the icon.
- `plot/CPlotSetupDialog.{h,cpp}`, `IPlotSetupDialog.ui`: takes track and setup, `sigChanged(setup)`, `getSetup()`; no
  widget, so the arrange dialog (d) can open it.
- `plot/CPlotLimitsDialog.{h,cpp}`: takes track and the keys of the limits; the limit code of `CDetailsTrk` moves there.
- `CPlotController::choices()`: the values to choose from with name, unit and factor, from the `valueInfo()` it draws
  with.
- `CPlotRenderer`: "No data for this track" in place of "No or bad data.".
- `CDetailsTrk`: "Graph…" and "Limits…" in the menu of each graph; the source and limit widgets go.
- Dead with it: `CPropertyTrk::fillComboBox()`, `property_t::axisType`, `nameLongText`, `icon`.
- Tests: `test_CPlotSetup` (text form, sides, units); `test_CLimitSet` (speed limits merged); `selftest`: both dialogs,
  Cancel, "No data for this track"; its cases that use `comboGraph2/3` go through the setup.
- Translations: new strings in all `.ts`. Documentation: no page shows the dialog.
- "Progress" shares no axis: its unit depends on the track's length, the setup is for all tracks.
- Left open: values that share an axis can have different units after a change of the unit system; the graph leaves one
  out, the dialog shows it as drawn.

Steps, each stopped for a build and test before the next:

1. [x] Interfaces (this section).
2. [x] `CPlotSetup`, `CPlotController`, renderer text; limits of speed merged; unit tests.
3. [x] Graph dialog, stored setups, `CDetailsTrk`.
4. [x] Limits dialog; "Graphs" tab reduced; dead code out.
5. [x] `selftest` cases; images of both dialogs, light and dark.
6. [x] Translations; Clang-Tidy and Clazy; plan State.

### b3 (QMS-1477): interfaces

Today (read):

- Three labels of `IDetailsTrk.ui`, filled by `getInfoTrkPt()`, `getInfoProgress()` and `getInfoRange(pt1, pt2)`; only
  `CDetailsTrk` uses the last two. `getInfoTrkPt()` is also the map's info box.
- `getInfoRange()` (range bubble, point list) computes the same differences of two points again.
- The focus line is painted over the buffered graph (`CPlotRenderer::renderFocus()`).
- `CPlotData::valueAt()` returns the first point with the x: the wrong one where several points share a distance.

Decided:

1. Box at the focus line as in the parent ticket's mockup: a line per series in its colour, value and unit, and a dot on
   each line; right of the focus line, left where there is no room. A series without a value at the point has none.
   Not in the map icon and the range tool.
2. Readout: a table above the graphs, names in the header, a row for the point and one for the range; three text lines
   high, columns never get narrower. A single line of values was built and rejected (user): numbers without names.
   Too narrow, these go in this order: percentages, rates, surface, sensors one by one from the end, clock time, time
   and time moving, slope, speed. Distance, elevation, ascent and descent stay. Only columns the track has values for.
3. Tooltip of the graph when the mouse rests over it (user): every value with its long name, point and range. Closed by
   the next move, not started by a click.
4. The range has today's values and the average speed. Ascent and descent per hour only from 50 m on: the sums count in
   steps of 5 m (user).

Settled from the code:

- `CPlotData::series_t`: `ids`, the track index of each point, and `digits`; `CPlotData::focusId`,
  `focusValue(idxSeries)`. `CPlotStyle::showFocusValues`. `CPlotRenderer::drawFocusValues()`.
- `CGisItemTrk::getRangeStats(pt1, pt2)` for the readout and `getInfoRange()`, whose text stays; the summary stays as it
  is.
- `CTrkReadout`, a widget of its own, so c can put it into the grid.
- Dead with it: `getInfoProgress()`, `getInfoRange(pt1, pt2)`.

Steps, each stopped for a build, test and review before the next:

1. [x] Box; unit tests.
2. [x] Range statistics.
3. [x] Readout table and the graphs' tooltip; the three columns out.
4. [x] `selftest` cases; images, light and dark.
5. [x] Translations; Clang-Tidy and Clazy; plan State.

### c (QMS-1462): main widget

Decided (user), default layout, fixed until the arrange dialog (d):

- Header: name, NoGo, read-only, then Style, Activity, Energy, History, Filter.
- Readout table across the full width on top.
- Left, wide: the three graphs, the point table below them. Right: overview map (two rows high), track info, the list
  along the track. Columns about 2.3 : 1.
- Rejected: two graphs and a large map as in the parent ticket's mockup (the point table is cut off); three graphs
  across the full width (little room for map and texts).
- Until d a single graph cannot be hidden (G1).

Steps, each stopped for a build, test and review before the next:

1. [x] Header: Style window, Activity menu, Energy, History.
   - [x] Crash in the delayed DEM activation: `CDemItem::loadConfig()` watches `CDemDraw` as `CMapItem` does;
     `selftest` case in `track-details`.
   - [x] Style window: `CTrkStyleWindow`, `ITrkStyleWindow.ui`; header row above the graphs; `CDetailsTrk::updateTools()` enables the
     tools for read-only and range.
   - [x] Activity menu, Energy, History; the history is a tool window as Style (user).
2. [x] Filter window: `CTrkFilterWindow`, `ITrkFilterWindow.ui`; `updateData()` refreshes the filters that show data of the track.
3. [x] Track info part: `CTrkInfoPanel`, `ITrkInfoPanel.ui`.
4. [x] Grid; tabs, splitters, graph check boxes and their settings out.
   - [x] `CPlotTrack` draws to its size, not to a square.
   - [x] `layoutParts` in `IDetailsTrk.ui`: four rows of equal height, every part at least `kSizePartMin`.
5. [x] `selftest` cases; translations; Clang-Tidy and Clazy; plan State. No documentation page shows the track details.

### d (QMS-1463): arrange dialog

- `CTrkScenario` (`gis/trk/`), no widgets: rows and columns with their proportions, parts with their cells, per graph its
  id and `CPlotSetup`, readout shown. Parts are addressed by their index in `parts()`; the order stays when one is moved,
  resized or swapped. Rows and columns up to 50, only to bound the spin boxes. No text form before e.
- `defaultScenario()`: the layout of c on 8 rows and 10 columns of equal size: the left parts take 7 columns, the right
  ones 3, each row of c two.
- `CDetailsTrk::setScenario()` builds the grid: graphs created and deleted as needed, in a `std::map` by their id, as
  connections hold references to its elements; a new `QGridLayout` each time, as one never drops rows and columns. A
  graph leaves the map before its widget is deleted: its controller may reset the track's range, which calls back.
- `CTrkArrangeDialog` changes its own copy and reports it with `sigChanged()`; the caller restores the scenario and the x
  views after Cancel. Opened by "Arrange…" in the header, also on read-only tracks, not while a range is selected: the
  range would be lost with its graph. The zoom in y of a graph edited or taken out is lost after Cancel.
- Enter does not close the dialog, it ends the input of a number. Esc during a drag ends the drag only.
- A graph without values shows how to select them, not "No data for this track" (`CPlotData::hint`).
- `CPlotSetup::toStringList()`, `fromStringList()` are used by tests only; kept for e.
- Track version back to 9. e takes version 11: tracks saved on this branch have version 10 with the graphs' values.
- Not checked: the dialog in German and in the dark theme; Spanish and Italian texts not proofread.

Steps, each stopped for a build, test and review before the next:

1. [x] `CTrkScenario`; unit tests.
2. [x] `CDetailsTrk` builds the grid from the default scenario, any number of graphs; storage in the track and
   `kSizePartMin` out. Looks as before.
3. [x] Graph without values: hint.
4. [x] Arrange dialog and its header button.
5. [x] `selftest` cases; translations; independent review; Clang-Tidy and Clazy; plan State.

### e (QMS-1464): scenarios

Decided (user):

- "Standard" is the only built-in scenario; it can be changed and reset.
- Header: a combo box with the scenarios, "*" at a changed one, and one menu button "Scenario": Arrange..., Save,
  Save as..., Rename... and Delete... (user scenarios), Reset... (Standard). Rejected: separate buttons, too wide.
- The question before changes are lost: see "Scenarios".
- Built-in scenarios are files in the resources, all others are files on disk, not in the settings. Their folder is
  `<main path>/Scenarios`, created as the other folders of the main path. Without a main path the first save asks for the
  folder for scenarios only, not for the main path.

Interfaces (proposed):

- `CTrkScenario::toJson()`, `fromJson()`: the form in the files. Reading places the parts by `setRows()`, `setColumns()` and
  `place()`, so an invalid layout is refused; an unknown part is left out. `CPlotSetup::fromStringList()` refuses a
  graph without values today, a scenario can have one: it has to accept it.
- `CTrkScenarioStore` (`gis/trk/`), one object for all tabs: id, name and scenario of each; save, save as, rename, delete,
  reset; a signal with the id of a changed one. Id `standard`, the others a random UUID. A name exists once. A file that
  cannot be read is left out with a log message, a track with it shows Standard.
- Files: `<name>.json` (user), safe for Windows, with id, name and scenario, so renaming keeps the id; written by `QSaveFile`. Standard is a JSON file in
  `resources.qrc`, in place of `CTrkScenario::defaultScenario()`; a changed one is `standard.json` in the folder, "Reset"
  deletes it.
- Folder: the setting `Paths/scenarios` if the user was asked, it stays when a main path is set later; else
  `<main path>/Scenarios`. Today `CMainWindow::setupHomePath()` alone creates the folders, when the user selects the main
  path: for a main path set before, the first save creates it. Cancel when asked: nothing is saved, the "*" stays.
- Documentation: the folders in `quickstart-main-window.md` and its image of the welcome page. The welcome page's list of
  folders is one text: the new line goes into the `.ts` of every language, or the whole paragraph is English there.
- Track: `scenarioId`, appended after `colorLimits` in the `.qms`, version 11; version 10 has other data there and is
  not read. Empty or unknown: Standard, the id stays until the user selects another one.
- The current history entry holds the track's data, so a new id goes there by `IGisItem::updateHistory()`: no new
  entry, the track is marked as changed. Not on devices. `IGisItem::loadHistory()` would bring back the id of an old
  entry: `selectHistory()` keeps the present one, as it does for `eFlagWriteAllowed`.
- `CDetailsTrk`: the stored scenario beside the shown one, "*" if they differ. While a range is
  selected, selector, "Arrange...", "Delete..." and "Reset..." are disabled: the range would be lost with its graph.
- `CMainWindow::slotTabCloseRequest()` and `slotCloseTab()` delete the tab without asking: both ask `CDetailsTrk` first.
- A scenario deleted in one tab: the others with it show Standard; one with unsaved changes keeps them as "Standard *",
  and "Save" asks for a name, so that "Standard" is not replaced.
- "Save as..." asks before it replaces a scenario, upper and lower case are the same name (user). "Save" asks only if
  the folder was just selected and has a file of the scenario.
- Setting the main path drops a folder selected for the scenarios.
- Limits: `CLimitShared` is one store for all tracks. In the mode "Scenario" a limit reads the scenario of its track,
  also for the profile on the map without open track details.
- Table columns: `CTableTrk::columns` is shared by all open tables and becomes one per table. The columns of
  older versions are not taken over (user). "Show Labels" is `Plot/showWptLabels`, shared with the map profile,
  which keeps it.

One ticket, not split (user). Steps, each stopped for a build, test and review before the next:

1. [x] `CTrkScenario` and `CPlotSetup` as text; unit tests.
2. [x] `CTrkScenarioStore`: files, folder, Standard from the resources; unit tests.
3. [x] Header: combo box, menu, "*", several tabs, the question for the folder; `selftest` cases.
4. [x] Track: id, version 11, history; `selftest` cases.
5. [x] The question on closing and switching; `selftest` cases.
6. [x] Graph limits of the scenario and "Only this track" in place of the modes, also in the map profile; unit tests.
7. [x] Table columns and "Show Labels" of the scenario; the width of a column always fits (user).
8. [x] Old settings: nothing to do, they stay (user).
9. [x] `selftest` cases; translations; independent review; Clang-Tidy and Clazy; plan State.

### f (QMS-1465): track info parts

Decided: "Track info" section. Interfaces (proposed):

- `CTrkScenario::Part`: `eInfo` replaced by `eSummary`, `eActivities`, `eComment`, `eSurface`; in the files `"summary"`,
  `"activities"`, `"comment"`, `"surface"`. `unusedParts()` lists them where `eInfo` was. No user has `"info"`: the
  scenario files exist only on the feature branch.
- `CTrkInfoPanel` keeps its name and its jobs (update, links, edit dialogs) but is no widget: a `QObject` child of
  `CDetailsTrk` that makes the four part widgets, `widget(Part)` returns one. `ITrkInfoPanel.ui` goes; four widgets
  without a form are less code than one.
- Summary, activities, surface: a `QScrollArea` around the label or `CSurfaceWidget`, scroll bars as needed; the
  details give every part the size policy `Ignored` (`CDetailsTrk.cpp:675`), so the content needs the scroll area.
  Activities: the label without `wordWrap`, the note in place of the table. Comment: the `QTextBrowser` itself, it
  scrolls; `slotFitComment()` goes.
- `CGisItemTrk::getInfoSummary()`: the summary table; `getInfo()` and it share `getInfoWarnings()`.
- The comment's text built in `CTrkInfoPanel`; `IGisItem::createText()` unchanged.
- `CActivityTrk::printTable()`: the activities table, also in the tooltip; `printSummary()` removed.
- `CTrkArrangeDialog::partName()`: the four names.

Steps, each stopped for a build, test and review before the next:

1. [x] Parts: `Part` values, file names, `standard.json`, `partName()`; `CTrkInfoPanel` makes four widgets; unit
   tests; the `selftest` cases that use `eInfo` or the blocks.
2. [x] Activities note; the summary table; the compact comment; the
   activities table; `selftest` cases.
3. [x] Translations; independent review; Clang-Tidy and Clazy; plan State.

## Limits

### How they worked before ticket 2

`CLimit` (`helpers/CLimit.{h,cpp}`) modes: `eModeUser` (values stored with the track, in `.qms`), `eModeAuto`,
`eModeSys` (settings `TrackDetails/<Graph1|2|3|Style>/<source>/min|max`, shared by every track in that mode; changing
one updates all). Default `eModeAuto`.

"Auto" is not the same on both tabs (`CGisItemTrk.h:765-770`): on Graphs it is the property's fixed min/max
(`getMinProp()`, e.g. 0 for speed, else none → plot fits the data); on Style it is the track's data min/max
(`getMin()`).

The behaviour (three modes, two meanings of "Automatic") is intentional and stays; only its presentation changes
(user). "This track" limits one track for its own reasons; "All tracks" gives every track without its own limits the
same scale, so tracks can be compared.

### Decisions

From e on graphs have "Scenario" in place of "All tracks", see "Scenarios".

1. Mode as a combo box ("Automatic", "This track", "All tracks") instead of three tool buttons; min/max editable only
   for the last two. Line width and arrows (S6, S7) get the same combo with "This track" and "All tracks".
2. Both meanings of "Automatic" stay, labelled: graphs "Automatic", style gradient "Automatic (track's range)".
3. Limits per value and track. The "All tracks" scale is per value: every graph showing that value uses it. The style
   gradient has its own set of limits, also per value (`colorLimits`, `CGisItemTrk.h:777`).
4. Ticket 2 keeps min/max in the "Graphs" tab, with the mode combo instead of the three buttons. On the feature branch
   graph limits are edited by "Limits…" in the graph's context menu: a small dialog "for this track", one row per value
   of the graph, mode combo plus min/max.
5. Migration: old `.qms` limits are taken by their stored `source`; a value stored twice: the one in user mode wins,
   else the lower graph number. Old global limits (`TrackDetails/Graph<N>`) are dropped, users set them again; tracks
   in old sys mode fall back to the data range (`helpers/CLimit.cpp:78`).
6. `.qms`: limits are read before the segments (`gis/qms/serialization.cpp:593-605`). Keep writing the three old limit
   records and append the new data after `trk.segs`; track version 8. Older readers ignore what follows `trk.segs`
   (each track is its own compressed buffer); a track they edit and save loses the limits per value.
7. Ticket 3: the gradient limits follow the same way as a second list, track version 9. The old record keeps the
   colorize source and its limits for older readers.

## Track info (H4, I2, A2, U1)

- Four parts (user): Summary (H4), Comment (I2, with description and links), Activities (A2), Surfaces (U1); placed
  and sized in the arrange dialog as any other part. Rejected: one part with blocks chosen in a dialog, as it shares
  one cell among four blocks.
- No collapsing (user): `setupBlock()`, the tool buttons and `TrackDetails/Info/*Open` go, with the `selftest` case of
  them.
- Each part scrolls vertically on its own when its content does not fit (user). Activities also horizontally, when
  its table is wider than the cell (user). Scroll bars only when needed (user).
- No title line (user), as the other parts.
- Names in the arrange dialog (user): "Summary", "Activities", "Comment", "Surface".
- Standard (user): 12 columns, 11 rows; the three graphs on the left, nine columns wide, below them the point table
  `[0, 9, 5, 2]` and activities `[5, 9, 4, 2]`; on the right the map, summary `[9, 4, 3, 2]`, comment `[9, 6, 3, 3]` and
  the point info list; surfaces are not in it. The `track-details` selftest cases set their own layout (`CTrkScenarioStore::setBuiltInStandard()`).
- Summary (user): a table, a label column and one row each for length with ascent and descent, time and speed,
  moving time and speed, start, end (only the time on the same day), points ("1234 of 1300"), energy; the warnings
  below it as today; a single activity's icon in front of "Length". The first and the last point are never hidden (`CActivityTrk::updateFlags()`), so
  a track always has values. Its own function:
  `getInfo()` stays as it is for map hover (`CCanvas.cpp:1051`) and `CScrOptTrk.cpp:33`.
- Comment (user): one line "Edit: description · comment · links" on top (not on a read-only track), then the
  description, the comment and the links on one line, without labels; nothing for an empty one. Its own function:
  `IGisItem::createText()` stays as it is for the waypoint, route and area details.
- Activities (user): a table with a row per activity and a total row (Σ); columns distance, ascent, descent, moving
  (time, speed) and total (time, speed). `CActivityTrk::printTable()` also serves the
  track's tooltip (`getInfo()`); `printSummary()` is gone.
- Surfaces: as today.
- Activities: for a track with no activity or one a short note in place of the summary, which it would repeat
  (user: the only part that can be empty): "Activities are listed when the track has more than one." (user). Rejected
  (user): the empty part giving its space to another, too complex.

## Style window (S1–S7)

On `dev` since ticket 3 as a tab, a window of its own (`CTrkStyleWindow`) since c. The gradient is right of the controls: on the left
the radio buttons jump when it is hidden.

- "Colour by" as three choices: Solid, Activity, Value. Value adds a combo of the track's data sources (gradient or
  categorical). Below, only the controls of the chosen kind.
- Gradient limits, line width and arrows: the mode combo (Limits decision 1).
- Solid: the fixed colour list as today (`IGisItem.cpp:129-144`; stored as a colour name, `gpxx:DisplayColor`).
- Activity: the track's activities, each with its colour from the fixed list, as `CSelectActivityColor` today.
- Gradient: the vertical legend (red = max at the top, blue = min at the bottom, `CColorLegend.cpp:219-222`) with the
  max field at its top end and the min field at its bottom end. In "Automatic" the fields are read-only and show the
  range in use; in "This track" / "All tracks" they are editable and the legend follows.
- Categorical: the categories with their fixed colours as a list (`CSurface::classColor()`), no limits.
- Switching "Colour by" keeps the settings of the other kinds, and every value keeps its limits.

## Activities in the graphs (P6)

Today every plot draws an activity bar at the bottom of its graph area (`plot/IPlot.cpp:1198-1269`): translucent
green, 26 px high; per range a 3 px line in the activity colour, a start line, the icon if the range is ≥ 20 px wide.

- Per graph, chosen in the graph dialog ("Show activities"), stored in the scenario with the graph; the default shows them in
  one graph only.
- As in project details (`diary/diary.js:178-182`): the fill below the first series takes each activity's hue and
  saturation at a fixed HSL lightness (175 light, 95 dark scheme), opaque; a part without activity takes the text colour at 14 % opacity.
  No icons in the graph; the legend (one row above the graph) lists each activity once, the readout names the activity
  at the cursor. Replaces the bar and its hard-coded greens.
- Open: the fixed lightness merges Black/LightGray/DarkGray and DarkRed/Red; a legend row wider than the graph is cut
  off.

## Readout (L2)

Today three fixed columns under the graphs take much space; the range column is used only with a range (user).

- Each graph shows the values of its lines in a small box at the focus line.
- Point and progress as one thin line part, with surface and extension tags; when the cell is too narrow it drops
  its least important values or wraps onto a second line, e.g. "Pt 2213 · 32.1 km · 1622 m · 7.2 %
  · 11 km/h · ↗ 820 m ↘ 310 m · 2:05 h".
- Range values in the range bubble on the plot (`CScrOptRangeTrk`, P2), and in the readout line while a range is set:
  the bubble opens only after a plot's second click (`plot/IPlot.cpp:445`), not for a range from the point table or
  the map.
- Rejected: a range column; one block switching between point and range values.

## Overview map (I1)

Today: track outline on white, hover dot (`plot/ITrack.cpp:148-160`, `CPlotTrack.cpp`).

- Map in the background from `canvas/CMapSnapshot`, shared with the project details (`CDiaryTiles`): a hidden copy of
  the visible map view, made on the first draw, dropped when the overview is hidden. `draw(area, shape)` returns the
  image and the shape in its pixels. Without a map view the overview shows the outline with range and markers.
- Track in a fixed colour as today (`Qt::darkBlue`) with a white halo as on the map (`penBackground`), visible on any
  map; selected range highlighted; start and end markers.
- Shows the focused point (from table, graphs or list), so it is visible without switching to the map tab (#913).
- Zoom: a tool button toggles "whole track" and "around the point": 1 km across, centred on the point in focus, drawn
  again on each focus change, one draw at a time (measured 11–133 ms a draw at 222 px). The extent may become a
  setting.
- Rejected: waypoints and track point infos (too cluttered); click actions; the track's colours (colour source,
  activities): range and focus are green and red on top, the graphs show the values.
- The track is drawn by the overview, not by `CGisItemTrk::drawItem()`: that keeps the line in the drawing canvas's
  pixels (`lineSimple`, `lineFull`), which the map's range, highlight and colours read.
- Combine Tracks keeps its outline (`CPlotTrack`). The `ITrack` defects (Plot classes — review) are fixed in QMS-1455:
  stale line, zero extent, pole test, HiDPI buffer.

## Track point info list (I3)

Today: `gis/trk/CTableTrkInfo` (number and text). Profile tags show both waypoints (`plot/CPlotProfile.cpp:98-109`)
and numbered infos (`:113-125`). Waypoints are attached by `trkpt.keyWpt`, which un-hides the point.

- One "along the track" list: attached waypoints and track point infos together, sorted by distance; each entry with
  distance from start, elevation and text. An info shows its number, a waypoint its icon and name; only infos are
  numbered, as on map and profile.
- Clicking an entry sets the move focus there (graphs, map, overview follow), as the point table: the click focus
  only selects the point table's row, and in range mode it starts or ends a range. The list does not follow the focus
  from graphs or map.
- Edit and delete of an info stay (context menu, double-click); help block only for a track with neither infos nor
  waypoints; "show track info points" off hides the info entries, waypoints stay. On a waypoint "Edit" opens its dialog (`CGisWorkspace::editItemByKey()`);
  no delete.
- A point with an info is never hidden: hide, both filters and `setTrkPtDesc()` already skip or refuse it; a hidden
  point with an info from a file is un-hidden in `consolidatePoints()`. Map and canvas info table skip hidden points in
  their numbering, details list and profile count them; with this rule they agree.
- Rejected: "+" to add from the list (stays in the plot's context menu, `plot/IPlot.cpp:90`); merging into the point
  table.

## Point table (T1)

On `dev` since ticket 4, columns since QMS-1446, rows since QMS-1447: `CTableTrk : QTreeView` with the local model
`CTrkPtModel` (`gis/trk/CTableTrk.cpp`), one row per track point that matches the filter; `pointIndex()` gets from the
row to the total index, `rowByPoint()` back. Ten fixed columns (`CTableTrk::columns_t`), then
one per other value of the track; double-click on elevation edits it.

- Same number of points: selection and scroll position stay. Other number: the selection is cleared, the row numbers
  belong to other points.
- When the details open, a column is widened to its content, never made narrower.
- A click on the track on the map selects the row (`CTableTrk::selectPoint`) without moving the focus.
- Ascent and descent showed 2147482645m after a point without elevation: QMS-1451, fixed on its branch.

Columns (QMS-1446):

- The header's context menu shows and hides them, also part of the scenario later. `CTableTrk::columns`, shared by all
  open tables, holds selection, order and width per value, also for values the track does not have; saved in
  `TrackDetails/trackPointColumns`. Replaced by the scenario (QMS-1464).
- In Qt 6 `QHeaderView::restoreState()` adds sections if the state has more than the model: check `count()` after it.
- `CInvalidTrk` uses the same class without `enableColumnSelection()`: fixed columns, nothing saved.
- `updateSurface()` notifies by `eVisualSurface`; `eVisualTrkTable` would also rebuild `CTableTrkInfo`.
- With two tables open, the other one shows a changed selection at its next update. Order and width: the last closed
  wins.

Rows (QMS-1447):

- Row filter: all, visible, hidden, invalid, with description; not saved. No filter "selected range" (user). Flat buttons
  with the number of points instead of a combobox (user), in a `QToolBar`: buttons that do not fit move into its menu,
  so the row sets no minimum width. If the active filter is in the menu the row does not show which one is on.
- A point that no longer matches after a change leaves the table, the next one is selected. After a change of the filter
  nothing is selected if the point does not match.
- Range sync: selecting rows selects the range in the graphs and on the map and the other way round. A range has an
  owner (`CGisItemTrk::setMode()`), only the view that started it can change it. Filter and columns keep it, a step in
  the history drops it.
- Follows the focus: hover in a graph or on the map centers the row and frames it, the selection stays.
- Elevation edit by double-click (not on read-only tracks) and invalid marking stay.
- A column first shown under a filter can be too narrow: the hidden rows are not measured (user: leave it).
- Shift+click after a change of the filter starts at the last clicked row, not at the start of the range.
- Rejected: copying rows as CSV.
- While a widget holds a range no other widget can work on it (user). A click on the track on the map or into a graph
  shows the "not possible" icon then, the table shows none (user: leave it). "Select Range" in the workspace menu does
  not check it: the tool opens, but its buttons stay disabled.

Possible extra, not planned: hide, show or copy for a range selected in the table.

Related: discussion #915 (ticket #913): the details dialog is a canvas tab, so switching to the map tab loses the track
point focus. Branch `QMS-913` is not part of this plan (user).

## Filter window (F1–F4)

A tool window from the header (Main widget, Structure).

- Selector: a `QComboBox` (`comboFilter`); a group is a bold header with the group icon that cannot be selected
  (`Qt::NoItemFlags`, drawn greyed), the 19 filters under it with their own icon; names are `tr()` strings in
  `CTrkFilterWindow.cpp` (`addFilterGroup()`, `addFilter<T>()`). The entry's data is the filter's index in `layoutFilter`;
  the selection is not stored.
- Pages: all filter widgets in `layoutFilter` (`QVBoxLayout` of `widgetFilter`), only the selected one visible
  (`slotFilterSelected()`). Not a `QStackedWidget`: `QStackedLayout::heightForWidth()` is the largest of all pages
  whatever their size policy, and every page with a wrapped label has one. `CFilterSpeed` switches its activity pages
  the same way. A spacer below takes the rest.
- Rejected: the group tree on top and the parameters below (the list needs height the tab lacks).
- Every filter page (user): no icon, no title (the selector names it); the description one wrapped label across the
  width; a `QFormLayout`, one control per row; at the bottom an "Apply" `QPushButton` (`pushApply`) on the right,
  help (`HelpHint.svgt`) or Preview on the left. Combo boxes with free text (`comboExtensions`, `comboView`,
  `comboBox`) have a minimum contents length of 10. The speed sub-pages keep their layout, without vertical spacers.
- Minimum widths before (px, `minimumSizeHint()`): DeleteExtension 453, NewDate 424, Speed 416 (height 302, all others
  about 70), OffsetElevation 402, ObscureDate 394, InterpolateElevation 385, ZeroSpeedDriftCleaner 319, ChangeStartPoint
  313, Reset 308, LoopsCut 302, Median 281, Invalid 280, SplitTrack 263, DouglasPeuker 259, ReplaceElevation 246,
  TerrainSlope 219, Delete 205, SubPt2Pt 164, SplitSegment 157. After: all at most 215 but DeleteExtension 239 (before
  its combo box got a minimum contents length; not measured since), Speed with Cycling about 225 (screenshot).
- Names of the six filters without a title: Hide Zero Speed Drift, Hide Invalid Points, Split Segments into Tracks,
  Split Track, Cut Loops, Change Speed.

### Progress

- [x] Selector and pages, all 19 filters restructured, filter icons in the selector, help buttons with `HelpHint`.
  Built and checked in the app (every page, the three speed activities, Apply on Douglas Peuker).
- [x] Issue #1457 text rewritten for the restructure.
- [x] `changelog.txt`; `.ts` entries for the 74 new strings (German unfinished until checked by the user); Clang-Tidy
  (one warning, also on `dev`: `clearDlgDetails()` in the destructor), Clazy (only `<QtWidgets>` includes).
- [x] User review, German translations checked; PR #1458 merged.

## Training data (goal 3) — deferred

### What the track has today

- Values per point: heart rate, cadence, power, temperature, speed, respiration rate from FIT
  (`gis/fit2/CFit2Project.cpp:180-205`); GPX TrackPointExtension the same; all usable as graph and colour sources.
- FIT session totals go into the track comment as text (`CFit2Project.cpp:221-266`); FIT laps are read but dropped
  (`OnMesg(fit::LapMesg&)`, "Currently not supported", `:273-275`). A timer stop starts a new segment (`:277-290`).
- FIT records without a position are skipped (`:200-205`): an indoor activity has no track.
- Rider data exists only in the energy dialog (driver and bike weight, `CEnergyCycling.h:57-58`).

### Common analyses (web research)

- Time in zones (heart rate, power, speed), zones from max/resting heart rate or a functional threshold power.
- Laps / intervals: from the device (FIT lap: `start_time`, elapsed vs timer time, sequential, non-overlapping;
  developer.garmin.com/fit/file-types/activity) or made by the user / automatically.
- Heart-rate load: TRIMP (Banister) = minutes × ΔHR ratio × e^(b × ΔHR ratio), ΔHR ratio = (HR − rest) / (max − rest),
  b 1.92 men / 1.67 women; weak for intervals (HR lags).
- Power: weighted average power (30 s rolling mean, 4th power, mean, 4th root), intensity = weighted / threshold,
  load = hours × intensity² × 100. The common names (NP, IF, TSS) are trademarks of Peaksware: use neutral names.
- Decoupling: power or speed per heart beat, first half vs second half of a steady stretch; < 5 % good.
- Climbing: VAM = metres ascended per hour.
- Best efforts: highest mean power / speed / lowest pace over fixed durations (5 s … 1 h).
- Long-term load (fitness, fatigue over weeks), calendars, multi-track comparison: training platforms.

### Deferred (user)

Not part of the redesign. Possible features (laps, climbs, zones, key values like heart-rate load or weighted power,
best-effort curve) wait for user feedback. The concepts must not block them; checked below.

### Concepts checked against these features

| Feature | Fits | Needed in the concept |
|---|---|---|
| Rider profile (max/rest HR, threshold power, weight) | Settings, not scenario. A default rider weight exists already (`personalWeight`, `CEnergyCycling.cpp:65`, `88`) | — |
| Laps / climbs as ranges | Range state in the controller, range values in readout and bubble | `CPlotData` x ranges generic (any labelled range with colour), not only activities and selection |
| Laps / climbs / zones as parts | Parts list | Zones for several values in one part; "other parts than graphs once each" stays |
| Zones as horizontal bands in graphs | — | `CPlotData`: y bands per y axis, beside x ranges |
| Key values for track and range | Summary part; readout line; range bubble | One range statistics function used by summary, readout, bubble and a lap table |
| Lap storage | — | No GPX element for laps; `.qms` appends after `trk.segs` (Limits decision 6). Decide with the feature |
| Best-effort curve (x = duration) | Graph dialog | x dimension type open for an axis with no track mapping (no hover sync, no range) |
| Indoor activity (no positions) | — | Out of scope: a track needs positions |

## Plot classes — review

All files in `src/qmapshack/plot/` were read in the first planning session and by two independent review agents;
nothing was run. Paths are below `src/qmapshack/`. "Checked" = I read the quoted lines myself; the rest is from the
agents' reports, not re-checked line by line.

### Bugs — crash or wrong output

| #  | Where | What | Status |
|----|-------|------|--------|
| B1 | `plot/IPlot.cpp:1439-1454` `setMouseRangeFocus()` | walks `ptRange++/--` over hidden points without bound: past the segment's vector when the hidden run reaches a segment/track end; both ends in one hidden run give `idxSel1 > idxSel2`, then `mid()` with a negative length highlights to the track end | fixed QMS-1436 |
| B2 | `plot/IPlot.cpp:1230-1243` `drawActivities()` | `lines[0].points[trkptBeg->idxVisible]`: past the line's point when points without a value were skipped, marker height wrong in graphs with gaps; `trkptBeg` used before its null test. A hidden begin or end point cannot occur: activity start points and the last point are kept visible (`CActivityTrk.cpp:110-125`) | fixed QMS-1436 |
| B3 | `plot/IPlot.cpp:1090` + `CPlot.cpp:74`, `CPlotProfile.cpp:102` | range highlight indexes the line by `idxVisible`, but points without a value were skipped: highlight shifted | fixed QMS-1436 |
| B4 | `plot/CPlotProfile.cpp:140-142` | DEM `NOFLOAT` multiplied by `elevationFactor` (imperial) is no longer `NOFLOAT`: y max ~3e12, profile flat at the bottom | fixed QMS-1436 |
| B5 | `plot/IPlot.cpp:53-55`, `99` | owner tag `IPlot<cnt>`, `cnt--` in the destructor: two living plots can share a tag (e.g. reopen details while the canvas profile exists) and fight over range mode | run: gdb shows details graph 3 and the map profile in window mode both `IPlot4`; fixed QMS-1436 |
| B6 | `plot/IPlot.cpp:395-398`, `416-419` | click outside the graph area: `NOPOINT.x()` (INT_MAX) is turned into a track position; in idle state range mode starts anyway, plot and track state machines diverge; time axis: double ~1e10 to `quint32` (UB) | fixed QMS-1436 |
| B7 | `plot/IPlot.cpp:245-249` | Esc `deleteLater()` in every mode; the range bubble is a focusable child of the plot, so Esc there can delete an embedded `CDetailsTrk::plot1..3` (raw pointers) | plausible, not run |
| B8 | `plot/IPlot.cpp:776` | interpolation `oldPty + (pty-oldPty)/(left-oldPtx)`; correct form at `764` | checked |
| B9 | `plot/IPlot.cpp:784` | `oldPtx/oldPty` still `NOINT` when the first point is right of the view: signed int overflow (UB) | agents |
| B10 | `plot/CPlotProfile.cpp:132` | info tags of hidden points or points without elevation: `val2pt(2.1e9)` overflows `qRound` (asserts in debug) | checked (no filter) |
| B11 | `plot/CPlot.cpp:74-75`, `CPlotAxisTime.cpp:25` | only y is filtered; points without time give x = `NOFLOAT` (`CPropertyTrk.cpp:58-60`): `int dSec` overflows, plot shows "No or bad data" | checked |
| B12 | `plot/CPlotAxisTime.cpp:65-70` | ranges ≥ 60 h: axis invalid, multi-day tracks get no time plot | checked |
| B13 | `plot/CPlotAxisTime.cpp:92-94` | labels in system local time, QMS uses `IUnit` time zone mode (default UTC) | checked (code), effect not run |
| B14 | `plot/IPlot.cpp:805-808`, `1040` | 5+ lines read past `pens[4]`/`colors[4]` | checked |
| B15 | `plot/IPlot.cpp:1410` | "Add Trackpoint Info" uses owner `"IPlot"`, not `ownerTag`: no-op while this plot owns range mode | checked |
| B16 | `helpers/CLimit.cpp:140` | `setMax` marks the track changed only when `maxUser == NOFLOAT`, `setMin` tests `!=` (114) | run: after save, max change leaves no mark, min change marks; fixed QMS-1436 |
| B17 | `gis/trk/CGisItemTrk.h:768` | `limitsGraphRange` uses the `TrackDetails/Graph3` cfg path; latent: the path is read only in `eModeSys` (`CLimit.cpp:76-79`, `100-102`), `limitsGraphRange` never leaves `eModeAuto` (no `setMode()`, not serialized) | fixed QMS-1436 |
| B18 | map range tool, range statistics | range with both ends in one hidden run: negative distance and ascent, time ~1193046 h | fixed QMS-1436 |
| B19 | track details header, range column | same range: speed "nankm/h" | fixed QMS-1436 |
| B20 | range tool "set activity" | activity on a hidden range makes a hidden point visible again (point 29 of 27–31): by design, activity start points are kept visible (`CActivityTrk.cpp:110-125`) | no bug |
| B21 | graphs, mouse focus | focus on a hidden point (distance `NOFLOAT`) draws the focus line at the left edge | fixed QMS-1436 |

### Bugs — minor or latent

- Zoom-in has no lower bound: int overflow in tics (`CPlotAxis.cpp:76`), `qRound` in `val2pt`, possible tic loop hang;
  time axis < 1 s → "No or bad data" (agents, plausible). Kept in `CPlotWidget` (decided: zoom as the old plot).
- Wheel ignores the delta size (touchpad zooms far too fast); delta 0 means zoom out; reads
  `QApplication::keyboardModifiers()` instead of `e->modifiers()`, Shift+wheel does nothing (`IPlot.cpp:497-539`,
  checked). Kept in `CPlotWidget` (decided: zoom as the old plot).
- Override cursor stack unbalanced with the range bubble (`IPlot.cpp:217-226`, `IScrOpt`) (agents, plausible).
- `setMouseRangeFocus()` drops a reset while the plot has no data; the old highlight comes back (`IPlot.cpp:1430`,
  checked).
- `NOFLOAT` y values drawn at the bottom edge (DEM gaps, metric) (`IPlot.cpp:754`).
- `addLine` rejects a flat line (`!r.isValid()`, `IPlot.cpp:179`); `newLine` accepts it (checked).
- `setScale()` with an invalid graph area in the wheel path (`IPlot.cpp:518`, `524`).
- `CPlotAxis::zoom()` compares `qRound()`ed ranges (`CPlotAxis.cpp:246`).
- Year 2038: `int t1` in `CPlotAxisTime.cpp:79`.
- `ITrack`: stale preview when all tracks are removed (`ITrack.cpp:86`); infinite scale for a zero-extent line
  (`121-133`); pole test differs between track and polygon input (`56-59`, top = north vs south).
- HiDPI: buffers in logical pixels (`IPlot.cpp:214`, `ITrack.cpp:51`).
- The destructor resets the track's range and redraws the canvas whenever no one owns the range (`IPlot.cpp:105`,
  `CGisItemTrk.cpp:2318-2328`), e.g. every screenshot temp plot.
- Non-monotonic time cuts the curve at the first point ≥ right (`IPlot.cpp:789-791`).
- Decorations drawn over "No or bad data" when an axis is invalid.
- `setSizeYLabel()` clears `rectX1Label` (`IPlot.cpp:616-618`).
- `posMouse1.ry()` computed with the wrong origin and without the factor; only `.x()` is used.
- `CPlotAxisTime.cpp:53-58`: 6000 s and 12000 s both use 600 s.

### Engineering

- **God class:** `IPlot.cpp` is 1471 lines; it does layout, axes, grid, legend, tags, activities, zoom/pan, a range
  state machine parallel to the track's, context menu, track editing (hide/show/copy/activity/cut/waypoint/info), PNG
  save dialog, tool window, canvas cursor and geometry.
- **Singletons inside the plot:** `CMainWindow::self()` (map font 5×, canvas update 3×, `flipMouseWheel`,
  `getElevationAt`, `isShowTrackInfoPoints`), `CCanvas::setOverrideCursor` (changes the map's cursor even when
  embedded), `CGisWorkspace::self()`. The destructor `dynamic_cast`s its parent to `CCanvas` to save its geometry.
- **Mode flags:** `eModeNormal/Icon/Window/Simple` tested at ~25 places (labels, margins, background, clicks, legend,
  activity size, menu, tags, settings, window flags, palette, destructor). Icon/Window used only by `CCanvas`, Simple
  only by the range tool. `eModeNormal` also exists in `CGisItemTrk`.
- **Two elevation plots:** `CPlotProfile` (DEM, interpolation, tags) vs `CPlot` with `"ql:ele"` in the range tool
  (`CScrOptRangeTool.cpp:58`).
- **Model depends on view:** `CPropertyTrk::setupPlot(CPlot*)`; `CPropertyTrk.h` includes `CPlotData.h` unused;
  `CPlot::setup()` writes `limit.setSource()` into the track's `CLimit`; `CGisItemTrk.cpp:1148` knows graph 1 is
  elevation; canvas profile, screenshot and self test borrow `limitsGraph1`.
- **Public mutable data:** all of `CPlotData`; ~40 protected `IPlot` fields poked by subclasses; public
  `limitsGraph*`; `CLimit` friend of `CGisItemTrk`.
- **Duplicates:** `CPlot::setLimits` ≡ `CPlotProfile::setLimits`; `setMouseFocus` ×2; `resetZoom` ≡ `slotResetZoom`;
  distance label setup ×2; focus dot ×3; X/Y tic and grid functions mirrored; `CLimit` min/max copy-paste (source of
  B16).
- **Name hiding / overloads:** `setLimits()` non-virtual in `IPlot`, public slot of the same name in subclasses;
  private `setMouseFocus(qreal, focusmode_e)` overloads the `INotifyTrk` one with another meaning.
- **Axis code:** printf format strings built at runtime (`fmtsgl/fmtdbl`), `CPlotAxisTime` returns `"hh:mm:ss"` as a
  "format"; `ticmark()` is a stateful iterator returning a member pointer; own `qLog10`; C casts.
- **Layout:** `left` depends on the plot's own y scale width, so stacked graphs don't align; state held twice
  (`left/right/top/bottom` and `rectGraphArea`, off by one); `setSizes()` from every setter; `fm` member overwritten
  and shadowed 4×.
- **`CLimit`:** opens `QSettings` on every `getMin/getMax`; six `std::function` arguments; hidden global registry
  `allLimits`.
- **Rendering tied to the widget:** `save()` resizes the widget; the screenshot dialog builds a full interactive plot
  (registers with the track, menus, destructor side effects) to get an image.

### Dead code (grep over `src/`)

`CPlot` 9-argument ctor; `CPlotProfile(QWidget*)`, `CPlotProfile::setTrack()`; `CPlotTrack(CGisItemTrk*, QWidget*)`;
`ITrack::save()`; `IPlot::save()` track point branch; `IPlot::setSolid()`/`solid`; `CPlotAxis::min()/max()`;
`CPlotData::grid`, `focus`, `line_t::color`, `point_t::color`; `rectIconArea`, `rectTrackInfo` and setters;
`CPlotAxis::initialized`, `points`, `scaleWidth` branch, `autoscale` branches; tic types other than `eTicNorm` and the
save/restore in `drawGridX/Y`; `CPropertyTrk::property_t::max`; `#define Q 32` (`CPlotProfile.cpp:72`, checked);
redundant `updateData()` after `setup()` (`CScrOptRangeTool.cpp:59`, checked).

### Readability and project rules

- Long functions: `mouseReleaseEventNormal` (408-490), `drawActivities`, `drawDecoration`, `drawYScale`,
  `CPlotProfile::updateData`.
- Misleading names: `save()` renders; `graphAreaContainsMousePos()` clamps; `posMouse1/2`; `*1` suffixes for a
  second axis that doesn't exist; `IPlot`/`ITrack` are concrete; `actionPrint` labelled "Save…".
- Magic numbers throughout (tic length, legend, activity bar `18/26, 3/3, 12/20, 8/16, 27`, margins, zoom 1.1);
  colours hard-coded (`Qt::darkBlue`, grid green, red zoom bars).
- Comments: typos ("save" → safe, "loosing", "a asprintf", "slots,too"), wrong references
  (`CGisItem::registeredPlots`), narrating comments, commented-out code, `qDebug() << "ouch"`.
- Rule violations: legend labels `"GPS"/"DEM"/"Interp."` not in `tr()`; `QPixmap` icon in `point_t`; `#define`
  constant; missing `explicit`; `0` for a pointer (`CDetailsTrk.cpp:646-648`); `int` instead of Qt types; `///`
  comments; slots without `slot` prefix; `INotifyTrk` in `CGisItemTrk.h`; `switch` without `eModeAuto`
  (`CLimit.cpp:112`, `138`).

### What blocks goal 1

- One x and one y axis per plot (`CPlotData.h:85-86`); `line_t` has no unit or axis.
- `lines[0]` is special (data checks, selection, activities by point index); selection should work in x-value space.
- 4 fixed pens; slot 3 doubles as the selection colour; legend only with 2+ lines.
- Limits per graph slot (`limitsGraph1..3`, serialised as exactly three, `gis/qms/serialization.cpp:518-520`);
  "system" limits stored per slot + source instead of per source.
- `CDetailsTrk` triplicated (`plot1..3`, widgets ×3, `sender()` dispatch).
- Every plot is a full track editor with its own registration, menu, range owner and zoom: N graphs = N competing
  owners, no shared x viewport.
- No common margins: stacked graphs can't align.
- Rendering tied to `QWidget`: no image/print/export path without a live widget.
- x dimension as two enums (`CPlotData`, `CPropertyTrk`), translated in `CPlot::setup`.

## Work to do — plot classes

From "Plot classes — review"; details and file:line there.

### Fix first on `dev` (QMS-1436, PR #1437)

- [x] B1 `setMouseRangeFocus()`: bounded walk over hidden points, keep `idxSel1 <= idxSel2`
- [x] B2 `drawActivities()`: null checks first; no index into `lines[0]` by `idxVisible`; hidden end point
- [x] B3 range highlight: map `idxVisible` to the line's points, not 1:1
- [x] B4 DEM `NOFLOAT` kept as `NOFLOAT` before `elevationFactor`
- [x] B5 unique owner tag (no `cnt--`)
- [x] B6 click outside the graph area: no focus, no range mode
- [x] B16 `CLimit::setMax` `==` → `!=` (`CLimit.cpp:140`)
- [x] B18, B19 range statistics with both ends in one hidden run: no negative values, no `nan`
- [x] B17 (latent) `limitsGraphRange` own cfg path (`CGisItemTrk.h:768`)

### Requirements and test cases for the new classes

- [ ] B7 Esc deletes the plot only in window mode
- [ ] B8 interpolation at the left edge (`IPlot.cpp:776`)
- [ ] B9 `NOINT` start values in `getVisiblePolygon()` (`IPlot.cpp:784`)
- [ ] B10 info tags: skip hidden points and points without elevation
- [ ] B11 filter points without x (untimed points on a time axis)
- [ ] B12 time axis for ranges ≥ 60 h, with dates
- [ ] B13 time labels in the `IUnit` time zone
- [ ] B14 more than 4 lines (palette)
- [ ] B15 "Add Trackpoint Info" uses `ownerTag`
- [ ] minor/latent list: cursor stack, dropped range reset, `NOFLOAT` y at the bottom, flat `addLine`, `setScale()`
      with invalid area, 2038, `ITrack` stale preview / zero extent / pole test, HiDPI buffers, destructor focus reset,
      non-monotonic time, decorations over "No or bad data", `rectX1Label`, `posMouse1.ry()`, duplicate 600 s
      interval. Zoom-in bound, wheel delta and modifiers and the `qRound` zoom limit stay (decided: zoom as the old plot).

### Clean up

- [ ] remove dead code (list in the review)
- [ ] remove duplicates (`setLimits`, `setMouseFocus`, `resetZoom`/`slotResetZoom`, distance label, focus dot, X/Y
      tics and grid, `CLimit` min/max)
- [ ] fix comments: typos, wrong references, narration, commented-out code, `qDebug() << "ouch"`
- [ ] project rules: `tr()` for legend labels, `QIcon` for tag icons, no `#define`, `explicit`, `nullptr`, Qt types,
      `/** */` comments, `slot` prefix, `switch` with `eModeAuto`, `INotifyTrk` in its own header
- [ ] magic numbers into named constants; colours from `CUiTheme` roles, never hard-coded or stored (README_CODING
      rules 1–3); one plot style place
- [ ] axis: label function instead of runtime printf formats; tics as a list from a const method; `std::log10`

### Rework (goal 1; design in "Plot rework")

- [ ] series data with unit, colour and y axis; several y axes per graph
- [ ] selection, activities and tags in x-value space, not point index
- [ ] `QWidget`-free renderer (widget, screenshot, print, export)
- [ ] thin widget: events, DPR-aware buffer, zoom
- [x] one controller per graph: track registration, range, context menu; x view linked by the dialog (QMS-1468)
- [ ] move track editing and canvas handling out of `IPlot`; no singletons in the plot (list in "Engineering")
- [ ] replace the 4 mode flags by a style value; window/icon specifics into `CCanvas`
- [ ] one elevation plot (elevation, DEM, interpolated as series); range tool uses it
- [x] limits keyed by value instead of `limitsGraph1..3`; `.qms` serialisation (QMS-1439)
- [x] `CDetailsTrk`: graphs created in a loop, no `sender()` dispatch (QMS-1468)
- [ ] common margins so graphs in a grid column align
- [x] model no longer depends on the view (`CPropertyTrk::setupPlot`, `CPlot::setup` writing the limit source) (QMS-1468)
- [x] `CLimit`: no `QSettings` per call, no hidden global registry (QMS-1469)
- [ ] one x dimension type instead of two enums

## Observations from a run

Current `build/bin/qmapshack`, Vilsalpsee track from `doc/shots/fixtures/quickstart-database`, 1920×1040, default docks.

- Bottom half: the header pane takes ~40 % of the width and is mostly empty; Style, Graphs, Activity, Surface and Filter
  (collapsed) fill a fraction of their page.
- Graphs tab, Auto mode: the disabled min/max boxes show `1000000.00m` / `0.00km/h` — not the range the plot uses.
- Style tab, solid colour: disabled Maximum `-100.0`, Minimum `100.0` (min above max).
- Top readout: three fixed columns; the range column shows `-` until a range is selected.
- No sample track here has heart rate, cadence or power.

## UX and design quirks — own ticket

Collected for one ticket that addresses all of them; not part of a to f.

- Colouring by activity is not good enough (user); a better idea is needed.

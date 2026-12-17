# QMapShack — Claude project notes

Qt/C++ desktop app for planning and analysing GPS tracks, routes and waypoints. Loads map tiles,
vector maps and DEM data; supports online and offline routing engines.

---

## Stack

- **Language:** C++20
- **GUI / framework:** Qt 6.8+
- **Key libs:** GDAL, PROJ 9.4+, Routino
- **Build:** CMake 3.20+, Ninja; build tree `build/`, binaries in `build/bin/`
- **Bundled 3rdparty:** Garmin FIT SDK; Blend2D and AsmJit fetched at pinned revisions (FetchContent)
- **Minimum GDAL:** 3.10

---

## Source layout

```
src/
  qmapshack/        main app
    canvas/         map rendering
    gis/            tracks, routes, waypoints, DB, GPX, routing (gis/rte/router/)
    mouse/          mouse interaction; line editing in mouse/line/
    map/, dem/, poi/, grid/, plot/, realtime/, device/, tool/, helpers/, widgets/
  qmaptool/         map creation tool
  qmt_map2jnx/      utility
  qmt_rgb2pct/      utility
  qms_surfacedb/    surface database tool
  common/           shared code
```

---

## Working rules

- **Never build** (`cmake`, `ninja`, `make`), not even to verify. Edit, run `clang-format`, report, stop. The user builds with
  `cmake --build build --target qmapshack -j$(nproc)`.
- **Check facts first**: code, ticket or measurement. Say what could not be checked.
- **Run it before reporting it.** Headless: `doc/tools/shots.py` (`-o <scratch> replay`, `selftest`); read the images and the
  JSON/INI written. Name the command that showed it, or say nothing was run and what would settle it.
  - GUI steps: run the app on `Xephyr :7` (`-screen 1600x1000+60+30`, user's built-in screen) with its own `HOME`/`XDG_*`;
    drive with `xdotool`, read `import -display :7 -window root`; stop both by PID. `-c <conf>` replaces only the settings; the
    workspace database stays in `userDataPath()`; a run stopped by `timeout` saves its state back into `<conf>`.
  - QMapTool finds `qmt_*` and GDAL only through `PATH` on Linux: put `build/bin` first. A second start hands over to a
    running instance and exits: start through `bash -c '… exec qmaptool …'` to stop it by PID.
  - A map is keyed by the MD5 of its first 4096 bytes: a swapped file needs its config key renamed; an entry with only
    `filename` and `isActive` stays unused (`CMapItem::noShadowConfig()`): copy another map's keys.
- **IMG support ends where Garmin devices end** (e.g. no gmapsupp over 4 GB, FAT32).
- **BaseCamp under Wine is the reference for IMG maps** (`~/wine/basecamp`, `.notes/basecamp-wine.md`); no separate device check.
- **Syntax-check changed files**: `.notes/syntax-check.sh <file.cpp>...` (a header through a `.cpp`). Misses moc, AUTOUIC,
  linking and `#if defined(Q_OS_WIN32)`.
- **Read `README_CODING.md` before writing code.**
- **Before a PR: Clang-Tidy and Clazy**: `ninja -C build -t compdb > <scratch>/compile_commands.json`, then
  `$B/clang-tidy -p <scratch> <files>` and `$B/clazy-standalone -p <scratch>/compile_commands.json <files>`, with
  `B=/opt/Qt/Tools/QtCreator/libexec/qtcreator/clang/bin` (LLVM 18; files as absolute paths). No
  `.clang-tidy`: default checks. `#pragma pack` from `CGarminImg.h` is known.
- **Dead code goes in the change that makes it dead**, never left for a later ticket.
- **Never commit or push** without being asked for that specific change.
- **Folding fixes into a branch**: one `--fixup` per group of whole files, into the last commit touching them (files using each
  other's new API together); `rebase -i --autosquash --exec '<build>'`; `git diff <before> HEAD` must be empty.
- **Translations have their own commit**: `.ts` entries never go into the commit with the code.
- **No commits for bookkeeping**: Clang-Tidy/Clazy fixes go into the commit they belong to; the plan is
  updated once per ticket, in its last commit before the PR, never after it. No notes commit after a merge: pending notes
  ride along with the next ticket's last commit.
- **New `tr()` strings**: `lupdate src/qmapshack src/common -ts <scratch copy>`, insert only the new contexts into the tracked
  `.ts` (a full run rewrites thousands of location lines). Review entries lupdate pre-fills from other contexts. Rewrite
  `<location>` paths to `../<path below src/qmapshack>`. German keeps `type="unfinished"` until the user checks it; Spanish
  and Italian go in without it.
- **Garmin map change**: only the `quickstart-vector-map` doc page loads an IMG map.
- **`/code-review`**: target the checkout, `/home/oeichler/projects/qmapshack …`.
- **`gh pr edit` fails** (Projects classic): set a PR body with `gh api -X PATCH repos/Maproom/qmapshack/pulls/<n> --input <json>`.
- **PRs** go to `Maproom/qmapshack` `dev` from `kiozen:<branch>`; body from `.github/PULL_REQUEST_TEMPLATE.md`, every section kept.
- **Notes-only change** (`CLAUDE.md` files, `.notes/`): no ticket, no PR; branch from `dev`, `git push upstream <branch>:dev`.
- **Ticket branch** is named `QMS-nnnn`, nothing appended; written `QMS-#nnnn` in tickets and PRs.
- **A development ticket's PR goes to `dev` only complete** (fix whole and checked, nothing broken); otherwise it stays on its branch.
- **Every PR is checked for documentation changes**: which `doc/<lang>/pages` text and images show what changed; the
  template's documentation section says both.
- **`dev`'s documentation images are the repo's** (`doc/<lang>/images`): compare a `replay` of the branch's build against them
  (`shoot/CLAUDE.md`, "Updating the images"). Never build `dev`. When unsure which to retake, show an HTML contact sheet.
- **Name no other map viewer** in commits, tickets or PRs; only mkgmap and BaseCamp.
- **No Claude attribution** in commits or PRs.
- **Ticket work adds `[QMS-nnnn] <commit subject>` to `changelog.txt`** under the top version block, sorted by number, unless
  present. A `development` ticket gets no line; its parent gets one when done.
- **"What were we working on"**: read `git status && git diff` first; the diff is ground truth.
- **Project learnings** go in this file or the subsystem's `CLAUDE.md`, not auto-memory; not if already said here or in
  `.notes/`. One or two lines; no measurements, anecdotes or history.
- **Multi-session plans** go in `.notes/<topic>-plan.md`, pointed to from `## Open work`.
- **Work happens in this checkout** (`~/projects/qmapshack`, remote `kiozen/qmapshack`); `~/projects/qmapshack_master` is
  reference only, never branch or edit there.

### Windows from the start

Everything must work on Windows, though only Linux is run here. Check each change against these before reporting:

- **Text a tool writes gets its line ending pinned**: Python `open(..., "w", newline="\n")` (Python 3.9, which the doc tools
  support, has no `write_text(newline=)`), and a post-pass to LF for files a third-party tool (Sphinx) writes. Text mode writes CRLF on Windows, and a CRLF copy
  of an `eol=lf` file shows as modified in `git status` while `git diff` is empty.
- **Every text file is LF in every checkout** (`* text=auto eol=lf`, whatever `core.autocrlf` says); `.gitattributes`
  lists only exceptions: CRLF scripts, vendored files, bytes that must not change. `generate_html.py` refuses a
  `TEXT_SUFFIXES` file under `doc/html` that `git check-attr` does not pin to `eol=lf`.
- **A compiled-in source-tree path is a developer fallback only**; the installed layout must work on its own, and the
  Windows deploy scripts (`msvc_64/*.bat`) are updated with every CMake `install()` change.
- **Paths via `pathlib`/`QDir`**, never `/`-joined strings or a `bin/` that is `Scripts\` on Windows.
- Windows-only instructions in a doc are spelled out; a Linux command does not stand for both.

---

## Build system

Target-scoped CMake. Directory scope holds only platform and toolchain flags (PIC, MSVC, Apple
libc++, ASan).

- **Never touch the translation block's gating.** With `UPDATE_TRANSLATIONS` off no lupdate target
  exists, so no build rewrites the tracked `.ts` files; Qt's `update_translations` is no substitute.
  Keep the `/locale` resource in the `else` branch: it makes the `.qm` files inputs of the application target, which the packaging scripts copy from `<build>/src/<app>/`.
- **All ten `.qm` catalogs (base plus nine languages) are in the binary under `:/locale`**.
  `prepareTranslators()` takes the installed catalog first and falls back to `:/locale` only for an explicit
  `--locale`: a build-tree run is English unless given one. With `UPDATE_TRANSLATIONS` on there is no `:/locale`.
- **Standard dialog buttons are translated by the platform theme** (`LANGUAGE`/`LC_MESSAGES`), not a `.qm`. An
  empty or unknown `QT_QPA_PLATFORMTHEME` still loads the desktop's theme (`kde` via `XDG_CURRENT_DESKTOP`); `generic`
  does not; offscreen loads none.
- **A theme difference a documentation run must not show goes into `CQmsStyle::pinThemeIndependentHints()`**, never
  a per-symptom patch; `QIcon::themeName()` is not pinned.
- **`QLocale::system()` follows `LANGUAGE`, not only `LANG`.** A desktop-independent run passes
  `--locale`.
- **Run tests with `/usr/bin/ctest`**: `/usr/local/bin/ctest` is a broken pip shim.
- **Stack smashing at startup after a checkout:** stale objects; `ninja -C build -t clean qmapshack`.
- **Heap corruption after a header change:** `ninja -C build -t deps | grep '#deps 0,'` lists objects without recorded
  headers, which are never rebuilt for one; delete them and build.
- **`qms_options`** is the INTERFACE target carrying the project's warning set. First-party targets
  link it `PRIVATE`; bundled 3rdparty must not. Add flags through `qms_add_flag_if_supported()`.
- **`target_link_libraries` is keyword form everywhere.** Plain and keyword signatures cannot be
  mixed on one target, so a new call must say `PRIVATE`.
- **Dependencies are imported targets**: `GDAL::GDAL`, `PROJ::proj`, `JPEG::JPEG`,
  `ROUTINO::ROUTINO`. `ROUTINO_XML_PATH` stays a plain variable — qmapshack passes it as a define.
- **In `QMS_DOC_MODE`, `Qt6::GuiPrivate` is an `OPTIONAL_COMPONENTS` find with no version test** (part of `Gui` in
  6.8, own package from 6.9, required from 6.10); a missing package fails at `target_link_libraries`.
  `QT_NO_PRIVATE_MODULE_WARNING` is set there. Only Qt 6.10.2 is tested.
- **Defines are per target**: `HELPPATH` on qmapshack and qmaptool, `ROUTINO_XML_PATH`,
  `HAVE_DBUS` and `QMS_SOURCE_DOC_HTML` (the source tree's `doc/html`, F1's first choice) on qmapshack. Global on purpose: `_CRT_SECURE_NO_WARNINGS`, `/MP` and `/utf-8` under
  MSVC, which the bundled FIT SDK needs, and `-march=native` with `BUILD_FOR_LOCAL_SYSTEM`.
- **Install paths** come from `GNUInstallDirs` on UNIX and stay relative to the application
  directory on Windows, where `CAppSetupWin` resolves `HELPPATH` against it. Its six cache
  variables let a packager override them. `HTML_INSTALL_DIR` is `share/doc/HTML`, not
  `CMAKE_INSTALL_DOCDIR` — changing it moves the installed help.
- **`CMAKE_RUNTIME_OUTPUT_DIRECTORY` is set, the four per-config variables deliberately not**: a
  multi-config generator needs them unset for its `$<CONFIG>` suffix (`msvc_64/CopyFilesGis.bat` reads
  `bin\Release\`); pinned, every configuration shares one `bin` and mixes `.pdb` and `.exe`.
- **The project enables C as well as C++**: PROJ's imported target can carry C compile features
  (Homebrew's `c_std_99`). `ConfigureChecks.cmake` still probes with the `_cxx` variants.
- **`CMAKE_AUTOUIC` is OFF** — the `.ui` files are listed explicitly and go through `qt_wrap_ui`.
  `qt_standard_project_setup()` follows the `find_package(Qt6 ...)` calls because it flips
  AUTOMOC/AUTOUIC and appends to `CMAKE_INSTALL_RPATH`.
- **`Qt6::Core5Compat` is required, not legacy.** `QTextCodec` decodes the Garmin codepages
  (`CGarminTyp.cpp`, `IGarminStrTbl.cpp`; also `CMapJNX.cpp`) that `QStringDecoder` cannot.
- **`CMAKE_CXX_EXTENSIONS` is left ON** — the UNIX warning set passes `-fms-extensions`.
- **The command line tools `qmt_map2img`, `qmt_map2jnx` and `qmt_rgb2pct` stay free of Qt**: standard library, GDAL,
  PROJ, libjpeg; PROJ's API directly, no `CProj`; messages in English, no catalogs. IMG format reference:
  `src/qmt_map2img/RASTER_IMG.md`.
- `CMakePresets.json` holds three usable Linux presets; the Windows and macOS entries are untested
  stubs and the platform blocks in `CMakeLists.txt` still drive those builds. The developer-facing
  howto is `README_PRESETS.md`, linked from the README's Linux build section.

### Translator loading

- **The application catalog is the gate** (`IAppSetup::prepareTranslators()`): without
  `<appPrefix><locale>.qm` Qt's own strings are English too. The desktop installs a Qt catalog before
  the app runs, so the untranslated branch installs `CSourceTextTranslator`, which answers every
  lookup with the source text and wins as the newest translator. One copy per app.
- **A desktop integration translates its own strings by `LANGUAGE`** while the platform plugin loads
  (KDE's button labels come from `kwidgetsaddons6_qt.qm`). So `IAppSetup::exportLocaleEnv()`, first
  in `main()`, puts `--locale` into `LANGUAGE`, parsing argv by hand.
- **`QTranslator::load()` succeeding is no existence test**: it strips suffixes until something loads
  (`qmapshack_pl` loads `qmapshack.qm`). Test `QFileInfo::exists()` on the exact name and pass the
  full `<prefix><locale>.qm`.

---

## Stored data — compatibility

New versions must read data written by old versions (`.qms`, databases, settings). Old versions need not read new
data, but do not break that on purpose when it can be avoided.

## Code style

**All C++ is formatted with clang-format.** After editing any `.cpp` or `.h`:

```bash
clang-format -i <file> [<file> ...]
```

Only `.cpp`/`.h`: given a Markdown file it rewrites it as C++. From a diff:
`git diff --name-only -- '*.cpp' '*.h' | xargs clang-format -i`.

Style is `.clang-format` in the project root (Google base, 120 columns). Always accept its output —
never revert or hand-tune it, and keep reformat hunks it makes on unrelated pre-existing drift.

**Win32 includes are the one exception.** `<windows.h>` must precede every other SDK header, or MSVC
fails with `winnt.h: #error "No Target Architecture"`. clang-format sorts alphabetically and puts
`errhandlingapi.h`, `fileapi.h`, `winbase.h` in front of it, so include only `<windows.h>` (it pulls
those in) or guard the block with `// clang-format off` as `CMainWindow.cpp` does.

- **Every control-flow block requires braces**, including single-statement bodies.
- **No preprocessor switches unless unavoidable.** A deprecation that goes away with the next minimum Qt version
  stays a warning.
- **Platform-specific code (`#pragma pack`, Windows branches) is not changed without a build on that platform**: when
  none is here, the fix is committed on the ticket branch and the reporter builds it.
- **Doc comments are `/** */` doxygen blocks** (`@brief`, `@param`, `@return`); inline member docs
  are `/**< */`; plain `//` for non-doxygen annotations.
- **Comments state the fact needed to understand the code — one terse line.** Explain a non-obvious
  invariant, workaround or gotcha; never narrate what the code already says, and never the
  ticket/bug/PR history behind it.
- **Pass `QString` and complex objects (`QVector`, `QImage`, …) by `const&`** unless the function
  mutates them. Plain `T&` is for genuine out-parameters only.
- **A time stamped on an item, project or filter result comes from `CClock::nowUtc()`** (`helpers/CClock.h`),
  never `QDateTime::currentDateTime*()`: a documentation run pins it so images stay the same.
- **Prefer static `QFileInfo::exists(path)`** over `QFileInfo(path).exists()` for a bare existence
  check.
- **Prefer Qt fixed-width typedefs**: `qint32`/`quint32`, `qreal`, `qsizetype` for Qt container
  sizes. Exception: match an external API's own types (GDAL's `int*` out-param, `size_t` in
  `ReadRaster()`).
- **Constructor and destructor come first in a `.cpp`**, in that order; every other member function
  follows both.
- **Log and error messages are for the reader, not the code.** Say what is wrong in the user's terms
  and hint how to fix it. No raw JSON, internal keys or class names as the message itself — that
  detail goes after it or behind `-d`. Report the first cause once, not every failure it triggers.

---

## Dock widgets

`QDockWidget::setFeatures()` disables `toggleViewAction()` unless `DockWidgetClosable` is in the set,
so a docker missing that flag has a permanently greyed-out *Window* menu entry — and a floating one
loses its close button too. Every docker in both apps must keep `DockWidgetClosable`.

---

## Minimum sizes — a preference is not a requirement

Qt enforces `minimumSizeHint()` on a window with a layout, so anything that inflates it decides the
smallest the main window can be. Each of these reads a *preferred* width as a *required* one:

- **A `QLabel` without `wordWrap` reports its whole unwrapped string as a minimum.** With `wordWrap`
  it reports its widest word. Give any label holding a sentence `wordWrap`, especially one whose
  text is set at runtime or translated.
- **`QSplitter` sizes a child through `qSmartMinSize()`**, which takes `qMax(sizeHint,
  minimumSizeHint)` unless the child's size policy carries a `ShrinkFlag`. `MinimumExpanding` and
  `Minimum` have none, so the child's preferred width becomes a hard floor. Use `Expanding` or
  `Preferred` for a splitter child that may shrink.
- **A `QTreeWidget` row is as high as the item's size hint, which does not follow the width.** A
  wrapped label in an item widget is clipped as the tree narrows; recompute the item size hints from
  `heightForWidth()` on resize.
- **A combo box beside a field frame adds both widths**; stack it above instead.
- **A window's size comes from its layout and size policies in the `.ui`**, never from `resize()` in code or an event
  handler. A window that fits its contents gets `sizeConstraint` `SetFixedSize`; with the default constraint it can open
  shorter than its contents.
- **`QComboBox` is `Fixed` vertically by default** (`QToolButton` both ways): beside buttons set to `Preferred` it
  stays lower unless it gets `Preferred` too.

---

## External tool paths

Always resolve via `IAppSetup::getPlatformInstance()->findExecutable("toolname")`, never a bare
name. `CAppSetupWin` restricts `PATH` to the app directory to prevent DLL conflicts, so a bare name
silently yields `QProcess::FailedToStart` on Windows if the binary isn't co-located with the app.

---

## Subsystem notes elsewhere

Loaded when files there are touched; read them before working on the subsystem from outside.

- `src/qmapshack/shoot/` — documentation mode (`-DQMS_DOC_MODE=ON`, `doc/tools/shots.py`); design in `DESIGN.md`
- `src/qmapshack/helpers/` — overview advisory (VRT overviews, Fix, Combine), `CSmoothingSpline`, `CFolderWatcher`, `CGdalZip`
- `src/qmapshack/mouse/line/` — line editors, routing re-entrancy
- `src/qmapshack/device/` — MTP devices, macOS libmtp
- `src/qmapshack/gis/rte/router/` — routers
- `src/qmapshack/gis/` — item keys, read-only mode, project details, tree delegates and icons
- `src/qmapshack/gis/trk/surface/` — surface databases
- `src/qmapshack/map/` — tile cache, GDAL/VRT; `map/garmin/` — Garmin maps, marine data, label cache
- `src/qmapshack/dem/` — DEM lookups
- `src/qmapshack/poi/` — Mapsforge POI loading
- `src/qmapshack/canvas/` — `IDrawContext`, HiDPI, seam, viewport resize
- `src/common/theme/` — `CUiTheme`, colour scheme
- `src/common/help/` — help browser
- `src/icons/` — icons, SVG pipeline, waypoint icons
---

## Open work

### Command line tools

A deep review of `qmt_map2img`, `qmt_map2jnx` and `qmt_rgb2pct` as a whole; so far only their changes were reviewed.

### Documentation

`.notes/documentation-plan.md`: the documentation in `doc/html/`, its open work and future pages. How a page is made:
`src/qmapshack/shoot/CLAUDE.md`, "Making a documentation page".

Analysed designs live in `.notes/`, each wanting its own branch. De-freeze one by pointing at the
file.

- `QMS-1135-overview-restore-plan.md` — transactional rollback when a *Fix overviews* job is
  cancelled.
- `waypoint-icon-resolution-plan.md` — 32 → 96 px waypoint icons, gated on storing `icon_t::focus`
  relative.

### Track details redesign

`.notes/track-details-plan.md`, branch `QMS-1459`: goals, constraints, open questions, the inventory of
`CDetailsTrk` with a decision per function, the decided concepts (main widget, arrange, plot rework, limits, readout,
overview, info list, point table), the plot class review and "Work to do — plot classes" checklist.
"State" at the top of the plan says where to continue. A plan change goes into the commit of the work it
belongs to, never into a commit of its own. Development PRs go to `Maproom` `QMS-1459`, not `dev`; after each merge
the fork's `QMS-1459` is updated from `upstream`.

### CMake — remaining

- Retire the platform blocks: the hardcoded `C:\...` cache defaults and the macOS
  `QT_DEV_PATH`/`ROUTINO_DEV_PATH`/… `FATAL_ERROR` gauntlet can move into `CMakePresets.json`, and
  `MacOSX/build-QMS.sh` and the msvc batch files can call `--preset`. Needs someone who can test
  both release paths.
- Shared `qms_common` library: eleven files under `src/common/` are compiled once per app. Blocker
  is `src/common/help/CHelp.cpp`'s `"helpers/CSettings.h"`, which resolves per-app; the two copies
  are byte-identical, so moving that header to `src/common/helpers/` unblocks it.
- Unverified on macOS: no `LINK_FLAGS`, no `-framework` in `CMAKE_C_FLAGS`, no framework include dirs; on Windows:
  no `Win32/` include dir for qmt_map2jnx. `msvc_64/cmake/{FindGDAL,FindPROJ,FindJPEG}.cmake` can go if the
  gisinternals GDAL ships `GDALConfig.cmake`.

### `CDemVRT`/`IDem` rendering speed

- **Open:** batch `getElevationAt()`/`getSlopeAt()` point queries. Each is one small `RasterIO` call
  per point (e.g. per vertex of a track elevation profile) — a different path from `draw()`'s map
  rendering. Worth revisiting only if track-profile performance comes up.
- **Deliberately skipped:** caching `1/xscale`/`1/yscale` for `slopeOfWindowInterp()`;
  `xscale`/`yscale` have no setter to keep a reciprocal in sync.

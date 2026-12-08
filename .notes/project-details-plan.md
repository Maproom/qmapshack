# Project details: contents by switches and named setups

Concept agreed with the user, to be fine-tuned; no code yet. Replaces the sort combobox of `CDetailsPrj`.

## Always shown

Title, date, keywords, project description and links, as today.

## Switches

| Group | Section on/off | Options |
|---|---|---|
| Summary | - | totals, activity table |
| Tracks | yes | activity table, facts, texts, roadbook |
| Waypoints | yes | facts, texts, geocache details |
| Routes | yes | facts, texts |
| Areas | yes | facts, texts |

Texts are description, comment and links. Each switch does one thing only.

- **Entry:** the row is always visible, the rest expands. Not optional: map, warnings and profile of a track; map of a
  route or area; photo of a waypoint; symbol buttons above the waypoint list.
- **Track activity table off:** descent, total time and speeds go into the facts. Both off: not shown.
- **Waypoint section:** always lists all waypoints, also those in a roadbook.
- **Closed geocache row:** cache name, container, difficulty and terrain in place of the start of the description.
- **Geocache details:** short and long description, hint in plain text, attributes as one line. No logs.

## Roadbook

Below the track's row, also when the track is closed. Needs the track section and the waypoint correlation. The stop
line is fixed:

- **Track part:** from start, to next, to end, small profile and track.
- **Waypoint:** symbol, name, elevation, arrival, description, comment, links, photo.
- **Geocache:** symbol, code, elevation, arrival, cache name, container, difficulty, terrain.
- **Described track point:** numbered symbol, text, elevation, arrival.

Every pass of a waypoint is a stop: "single" (`eSortRoadbookTrackWithoutDouble`) is dropped. This also changes the
profile plot and the TCX export of projects saved with it.

## Controls

- **Combobox:** the setups by name.
- **"Contents" button:** a panel with the switches as checkboxes, and save, rename and delete for setups. It stays open,
  the page changes at once. Options of a switched-off section are greyed out, groups without items hidden. Look: as
  the workspace setup (`ISetupWorkspace.ui`).
- **A changed switch** leaves the saved setup alone until it is saved; the combobox shows the name with a `*`.
- **"Details"**, not part of a setup: the page opens with all entries closed. Checked: all open, gray:
  some, unchecked: none. Pressing unchecked opens all, pressing checked or gray closes all. "All" is what is listed
  with the current filter, symbol and sections, including entries behind "Show all".
- **Printing:** entries open or closed as on screen, lists complete.

## Storage

Setups and the last selection, unsaved changes included, are in QMapShack's settings. A new page starts with the last
selection, open pages keep theirs. Nothing in the project; the `.qms` format does not change.

## Ready-made setups

Fixed (no overwrite, no delete), names translated. "Diary" is the first start's.

| | Diary | Track summary | Roadbook | Geocaches |
|---|---|---|---|---|
| Totals, activity table | x | x | | |
| Tracks | x | x | x | |
| - activity table | x | x | | |
| - facts | x | x | x | |
| - texts | x | | x | |
| - roadbook | | | x | |
| Waypoints, facts, texts | x | | | x |
| - geocache details | | | | x |
| Routes, facts, texts | x | | | |
| Areas, facts, texts | x | | | |

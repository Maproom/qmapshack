# Project details: contents by switches and named setups

Concept agreed with the user. Replaces the sort combobox of `CDetailsPrj`.

## Always shown

Title, date, keywords, project description and links, as today.

## Switches

| Group | Section on/off | Options |
|---|---|---|
| Summary | - | totals, activity table |
| Tracks | yes | activity table, facts, texts, waypoints, roadbook |
| Waypoints | yes | facts, texts, geocache details |
| Routes | yes | facts, texts |
| Areas | yes | facts, texts |

Texts ("More information") are description, comment and links. Each switch does one thing only.

- **Entry:** the row is always visible, the rest expands. Not optional: map, warnings and profile of a track; map of a
  route or area; photo of a waypoint; symbol buttons above the waypoint list.
- **Track activity table off:** total time and speeds go into the facts. Both off: not shown.
- **Track waypoints:** waypoints and described points along an opened track, in columns row by row, each waypoint once.
  Left out with the roadbook on. On in "Diary" only.
- **Labels:** waypoints have letters, described track points the numbers of the map view; in the profile, the list and
  the roadbook. The map of a track shows waypoint symbols only.
- **Large profile:** the area has the colors of the activities, the default color without activity.
- **Symbol buttons:** several at once; a click must not move them.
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
- **"Contents" button:** a panel with the switches as checkboxes, and save, save as, rename and delete or
  reset for setups. It stays open, the page changes at once. Options of a switched-off section are greyed out. Look: as
  the workspace setup (`ISetupWorkspace.ui`).
- **A changed switch** leaves the saved setup alone until it is saved; the combobox shows the name with a `*`.
- **"Details"**, not part of a setup: the page opens with all entries closed. Checked: all open, gray:
  some, unchecked: none. Pressing unchecked opens all, pressing checked or gray closes all. "All" is what is listed
  with the current filter, symbol and sections, including entries behind "Show all".
- **Printing:** entries open or closed as on screen, lists complete.

## Storage

The own setups are in QMapShack's settings. The project stores which setup it uses, as a number in the field of the
old roadbook mode, so the `.qms` format does not change: 0 Diary, 1 Roadbook (2 and 3 are read as Roadbook), -1 Track
summary, -2 Geocaches, own setups a checksum of the name. Unknown setup: Diary. Changed switches (`*`) are not stored.

## Ready-made setups

Can be changed (kept in the settings by id) and reset to the default, not renamed or deleted. Names
translated. "Diary" is the first start's.

| | Diary | Track summary | Roadbook | Geocaches |
|---|---|---|---|---|
| Totals, activity table | x | x | | |
| Tracks | x | x | x | |
| - activity table | x | x | | |
| - facts | x | x | x | |
| - texts | x | x | x | |
| - waypoints | x | | | |
| - roadbook | | | x | |
| Waypoints, facts, texts | x | | | x |
| - geocache details | | | | x |
| Routes, facts, texts | x | | | |
| Areas, facts, texts | x | | | |

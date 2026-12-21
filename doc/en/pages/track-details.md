# Track details

The track details show one track in many ways at once: graphs, a small map, a summary and a table of all points. This page explains what each part does and where each setting is kept. It also tells you which changes affect one track and which affect all tracks.

Images: *Datenquelle: BEV – Bundesamt für Eich- und Vermessungswesen, CC BY 4.0*; *Datenquelle: Land Tirol -
data.tirol.gv.at, CC BY 4.0*.

```{index} single: Track; details
```

## Opening the track details

1. Right-click a track in the **Workspace** panel and click **Edit...**.
2. The track details open in a new tab next to the map.

```{image} ../images/track-details/track-details-dialog.png
:width: 100%
```

The bar at the top holds the track's name and the buttons **Style**, **Activity**, **Energy**, **History** and
**Filter**, framed in blue. They change the track. With the controls framed in yellow, you choose the scenario: the
layout of everything below. The pencil button makes the track read-only or editable, and the **?** button opens this page.

Below the buttons is the readout. Then come the graphs, the map, the summary, the comment and the tables.

## Where a setting is kept

Before you change something, ask yourself: should this look the same for every track, or only for this one? Every
setting lives in one of four places.

````{container} qms-places
```{admonition} Scenario: the layout
:class: qms-place qms-scenario

Every track that uses the same scenario shares these.

- Which parts are shown, where, and how big
- Each graph: values, axis side, line colors, distance or time, filled or lines, activities
- Graph limits
- Columns of the point table
- Waypoint names in the graphs
- Readout shown or hidden
```

```{admonition} The track: its own data
:class: qms-place qms-track

These are saved with the track and go wherever the track goes.

- The scenario it opens with
- Name, comment, description, links
- Track color and what colors the line
- Line width, arrows and gradient limits set to **This track**
- Graph limits with **Only this track** checked
- Activity of each point and whether it is hidden
- Energy use and history
```

```{admonition} Settings: all tracks
:class: qms-place qms-settings

These have one value for all tracks on this computer.

- Line width, arrows and gradient limits set to **All tracks**
- Activity colors
- The last values entered in each filter
- Surface databases and surface details
- Default values for energy use
- The folder of the scenario files
```

```{admonition} Not kept: just for now
:class: qms-place qms-none

These start fresh each time the tab opens.

- Zoom of the small map
- Which points the table shows (at first **Visible**)
- Whether the filter window is open
- The readout's columns: they follow the track's data and the window's width
```
````

## Working with scenarios

A scenario is a saved layout, not part of the track. A hike, a bike ride and a ski day may each want different graphs. Make one scenario for each and switch between them with the scenario list at the top right. Each track remembers the scenario it used last.

1. Click **Scenario → Arrange...** to move, resize, add or remove parts, or to change a graph. A `*` after the scenario's name means it has unsaved changes.
2. Click **Scenario → Save** to keep the change in the scenario. Every track that uses this scenario shows the change.
3. Or click **Scenario → Save as...** to keep the change as a new scenario. The old one stays as it was.

With **Rename...** and **Delete...** you manage your own scenarios. You can change the built-in **Standard** scenario too; **Reset...** brings back its original layout.

To set one scenario for several tracks, select them in the **Workspace** panel. Then right-click the selection and choose the scenario under **Set Scenario**.

## The parts

| Part | What it shows | Kept in |
|---|---|---|
| Readout | The values at the mouse position and of a selected range | [Scenario]{.qms-tag .qms-scenario}: shown or hidden |
| Graphs | One or more values along the distance or the time | [Scenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} for **Only this track** limits |
| Map | A small map of the track, drawn with the maps of your map view | [Not kept]{.qms-tag .qms-none} |
| Summary | Length, ascent and descent, times, speeds, start and end | Computed from the track |
| Comment | The description, comment and links of the track | [Track]{.qms-tag .qms-track} |
| Summary and comment | Summary and comment in one part | Computed from the track, [Track]{.qms-tag .qms-track} |
| Activities | One row per activity, once the track has more than one | [Track]{.qms-tag .qms-track}, the colors in [Settings]{.qms-tag .qms-settings} |
| Surface | The surface along the track, from surface databases | [Settings]{.qms-tag .qms-settings} |
| Point info | Waypoints and other information along the track | [Track]{.qms-tag .qms-track} |
| Point table | One row for each trackpoint | Columns: [Scenario]{.qms-tag .qms-scenario}; points: [Not kept]{.qms-tag .qms-none} |

Rest the mouse on a graph to see all values at that point and of the selected range, including the date and time. Right-click a graph and click **Graph...** to change it, or **Limits...** to set its limits. The mouse wheel zooms the small map in the same steps as the map view.

## The buttons

The buttons change the track, not the layout.

| Button | What it does | Kept in |
|---|---|---|
| **Style** | Track color, what colors the line, gradient limits, line width and arrows | [Track]{.qms-tag .qms-track}, [Settings]{.qms-tag .qms-settings} for **All tracks** |
| **Activity** | Sets the activity of the whole track | [Track]{.qms-tag .qms-track} |
| **Energy** | Energy use for cycling, from weight, wind, ground and more | [Track]{.qms-tag .qms-track} |
| **History** | Lists every change; select one to go back to it | [Track]{.qms-tag .qms-track} |
| **Filter** | Changes the points: smooth, reduce, add elevation, split and more | [Track]{.qms-tag .qms-track}, your entered values in [Settings]{.qms-tag .qms-settings} |

On a read-only track, **Style**, **Activity**, **Energy** and **Filter** are switched off. You can still change the scenario. In the menus of the graphs and the point table, everything that changes the track is switched off, too.

## Notes and pitfalls

```{warning}
Of the values on this page, a GPX file keeps only the track color, and the activity of each point and whether it is hidden. To keep the scenario, the style, the limits, the energy values and the history, save the project as `.qms` or into a database.
```

- When you close the tab with unsaved scenario changes, QMapShack asks whether to save them. When you quit QMapShack, the changes are lost without a question.
- If a track's scenario was deleted, the track opens with **Standard**. A renamed scenario keeps its tracks.
- A track on a GPS device does not remember its scenario.
- The scenario files are in the subfolder `Scenarios` of your [home folder](quickstart-main-window.md#setting-up-the-home-folder). Without a home folder, QMapShack asks for a folder the first time you save a scenario. Copy the files to use your layouts on another computer.
- The QMapShack settings are in `~/.config/QLandkarte/QMapShack.conf` on Linux and in the registry on Windows.

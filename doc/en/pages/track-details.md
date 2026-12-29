# Track details

The track details show one track in many ways at once: graphs, a small map, a summary and a table of all points. This page explains what each part does and where each setting is kept. It also tells you which changes affect only one track and which affect all tracks.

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

The bar at the top holds the track's name and two groups of controls:

- The buttons&nbsp;[1]{.qms-num} change the track: **Style**, **Activity**, **Energy**, **History** and **Filter**.
- The scenario controls&nbsp;[2]{.qms-num} change the layout: which parts you see below, and where. A
    scenario is a saved layout.

The pencil button makes the track read-only or editable, and the **?** button opens this page.

Below the buttons is the readout&nbsp;[3]{.qms-num}, a line with the values at the mouse position. Then come the graphs&nbsp;[4]{.qms-num}, the map&nbsp;[5]{.qms-num}, the summary&nbsp;[6]{.qms-num}, the
comment&nbsp;[7]{.qms-num} and the tables&nbsp;[8]{.qms-num}&nbsp;[9]{.qms-num}&nbsp;[10]{.qms-num}.

## Where a setting is kept

Before you change something, ask yourself: should this look the same for every track, or only for this one? A
setting is kept in one of three places, or not at all.

````{container} qms-places
```{admonition} Scenario: the layout
:class: qms-place qms-scenario

Every track that uses the same scenario shares these.

- Which parts are shown, where, and how big
- Each graph: values, axis side, line colors, distance or time, filled or lines, activities
- Graph limits
- Columns of the point table
- Labels in the graphs, such as waypoint names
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
- The last values entered in most filters
- Surface databases and surface details
- The last values entered for energy use
- The folder of the scenario files
```

```{admonition} Not kept: just for now
:class: qms-place qms-none

These start fresh each time the tab opens.

- Zoom of the small map and the graphs
- Which points the table shows (at first **Visible**)
- Whether the filter window is open
- The readout's columns: they follow the track's data and the window's width
```
````

## Working with scenarios

A scenario is not part of the track. A hike, a bike ride and a ski day may each want different graphs. Make one scenario for each and switch between them with the scenario list&nbsp;[2]{.qms-num} at the top right. Each track remembers the scenario it used last, once you save its project.

1. Click **Scenario → Arrange...** to move, resize, add or remove parts, or to change a graph. A `*` after the scenario's name means it has unsaved changes.
2. Click **Scenario → Save** to keep the change in the scenario. Every track that uses this scenario shows the change.
3. Or click **Scenario → Save as...** to keep the change as a new scenario. The old one stays as it was.

With **Rename...** and **Delete...** you manage your own scenarios. You can change the built-in **Standard** scenario too; **Reset...** brings back its original layout.

To set one scenario for several tracks, select them in the **Workspace** panel. Then right-click the selection and choose the scenario under **Set Scenario**.

## The parts

| Part | What it shows | Kept in |
|---|---|---|
| **Readout**&nbsp;[3]{.qms-num} | The values at the mouse position and of a selected range | [Scenario]{.qms-tag .qms-scenario}: shown or hidden |
| **Graphs**&nbsp;[4]{.qms-num} | One or more values along the distance or the time | [Scenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} for **Only this track** limits |
| **Map**&nbsp;[5]{.qms-num} | A small map of the track, drawn with the maps of your map view | [Not kept]{.qms-tag .qms-none} |
| **Summary**&nbsp;[6]{.qms-num} | Length, ascent and descent, times, speeds, start and end | Computed from the track |
| **Comment**&nbsp;[7]{.qms-num} | The description, comment and links of the track | [Track]{.qms-tag .qms-track} |
| **Summary and comment** | Both of the above in one part | Computed from the track, [Track]{.qms-tag .qms-track} |
| **Track points**&nbsp;[8]{.qms-num} | The point table, with one row for each trackpoint | Columns: [Scenario]{.qms-tag .qms-scenario}; points: [Not kept]{.qms-tag .qms-none} |
| **Activities**&nbsp;[9]{.qms-num} | One row per activity, once the track has more than one | [Track]{.qms-tag .qms-track}, the colors in [Settings]{.qms-tag .qms-settings} |
| **Surface** | The surface along the track, from surface databases | [Settings]{.qms-tag .qms-settings} |
| **Track point information**&nbsp;[10]{.qms-num} | Waypoints near the track, and your notes on trackpoints | Notes: [Track]{.qms-tag .qms-track}; waypoints: in the project |

## Working with the graphs

- **See values:** rest the mouse on a graph. You see all values at that point, including the date and time.
- **Zoom:** turn the mouse wheel, and drag the graph to move it. To see everything again, right-click the graph and click
    **Reset Zoom**. The wheel also zooms the small map&nbsp;[5]{.qms-num}.
- **Select a range:** click its start, then its end. A small toolbar shows what you can do with the range. Click the graph
    again to clear it. While a range is selected, most buttons and the scenario list are switched off.
- **Change a graph:** right-click it and click **Graph...**.
- **Set limits:** right-click the graph and click **Limits...**. A limit applies to every graph that shows the same value.

## The buttons

The buttons change the track, not the layout.

| Button | What it does | Kept in |
|---|---|---|
| **Style** | Track color, what colors the line, gradient limits, line width and arrows | [Track]{.qms-tag .qms-track}, [Settings]{.qms-tag .qms-settings} for **All tracks** |
| **Activity** | Sets the activity of the whole track | [Track]{.qms-tag .qms-track} |
| **Energy** | Energy use for cycling, from weight, wind, ground and more; needs times and elevations | [Track]{.qms-tag .qms-track} |
| **History** | Lists changes to the points, the activity and the texts; select one to go back to it | [Track]{.qms-tag .qms-track} |
| **Filter** | Changes the points: smooth, reduce, add elevation, split and more | [Track]{.qms-tag .qms-track}, most entered values in [Settings]{.qms-tag .qms-settings} |

On a read-only track, **Style**, **Activity**, **Energy** and **Filter** are switched off. You cannot change the name, the texts or the points either. You can still change the scenario, set limits and go back in the **History**.

## Notes and pitfalls

```{warning}
A GPX file does not keep everything. It loses the scenario, the limits, the energy values and all of the style except the track color. It lists your changes, but you cannot go back to them after loading the file again. To keep everything, save the project as `.qms` or into a database.
```

- When you close the tab with unsaved scenario changes, QMapShack asks whether to save them. When you quit QMapShack, delete the track or close its project, the changes are lost without a question.
- If you go back in the **History** and then change the track, the later entries are lost.
- If a track's scenario was deleted, the track opens with **Standard**. A renamed scenario keeps its tracks.
- A track on a GPS device does not remember its scenario.
- The scenario files are in the subfolder `Scenarios` of your [home folder](quickstart-main-window.md#setting-up-the-home-folder). Without a home folder, QMapShack asks for a folder the first time you save a scenario. To use your layouts on another computer, copy the files there and restart QMapShack.
- The QMapShack settings are in `~/.config/QLandkarte/QMapShack.conf` on Linux and in the registry on Windows.

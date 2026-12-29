# The map is a stack of sheets

Imagine paper maps on a table. You put down the first one, then the next one on top of it. Each new map goes on top of the
stack, and you look at it from above.

The list in the **Maps** panel tells you in which order the maps were put down. Each new map is added at the end of the
list.

```{image} ../images/map-stack/map-stack-sheets.svg
:width: 100%
```

That is why the list and the stack run in opposite directions. The first map in the list is at the bottom of the stack.
The last one is on top, and it is the one you see. Where it shows nothing, you see the map below it.

Only active maps are part of the stack. A new map is inactive at first. When you activate it, it keeps its place in the
list.

```{index} single: Map; hidden by another map
```

## Seeing another map

To see the road map instead of the hiking map, drag the road map to the end of the list. That puts it on top of the stack.
Or deactivate the hiking map. That takes it off the stack.

Step by step: [Stacking maps](quickstart-maps.md#stacking-maps) and [Activating a
map](quickstart-maps.md#activating-a-map).

To see both, make the hiking map transparent. The road map then shows through.

Step by step: [Making a map transparent](quickstart-maps.md#making-a-map-transparent).

```{index} single: Map; combine several
```

## Switching maps by zooming

A hiking map shows a lot of detail. When you zoom out far, it becomes hard to read. Set how far you can zoom
out before it disappears. Then QMapShack switches maps for you:

- Zoom in, and you see the hiking map.
- Zoom out, and the hiking map disappears. You see the road map below it.

Step by step: [Limiting a map to a zoom range](quickstart-zoom-pan.md#limiting-a-map-to-a-zoom-range).

```{index} single: Map; drawing order
```

## Your tracks are always on top

Your tracks, waypoints, routes and areas lie above all maps. No map can hide them.

If you use hillshading, it lies between the maps and your tracks. When it makes the map too dark, lower the
opacity of the hillshading.

Step by step: [Shading the terrain](quickstart-dem.md#shading-the-terrain).

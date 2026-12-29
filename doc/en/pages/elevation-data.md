# Elevation data is a grid of heights

A map is an image. Elevation data is a grid of numbers: each number is the height of one place. Such a grid is also called
a *DEM*, a digital elevation model.

```{image} ../images/elevation-data/elevation-data-grid.svg
:width: 100%
```

QMapShack can do two things with these numbers: read them and paint with them.

```{index} single: DEM; without shading
```

## Reading the heights

As soon as a DEM is active, QMapShack knows the height of every place it covers. The map looks the same as before, but
QMapShack uses the numbers:

- The status bar shows the elevation and the slope at the mouse pointer.
- When you draw a track, its points get their elevation from the DEM, unless the router already supplied it. You see the
    ascent and descent while you draw.

Step by step: [Enabling the DEM](quickstart-dem.md#enabling-the-dem) and [Elevations from the
DEM](quickstart-draw-track.md#elevations-from-the-dem).

```{index} single: DEM; colors on the map
```

## Painting the heights

QMapShack can also paint the terrain over the map. This is off until you turn it on in the settings of the DEM:

- **Hillshading** adds light and shadow. Mountains and valleys stand out.
- **Slope** colors steep ground, from green to red. The steepest ground is red.
- **Elevation Shading** colors the map by height, from blue to red. Set the lowest and the highest height first.
    Everything outside them turns gray.

Step by step, for hillshading: [Shading the terrain](quickstart-dem.md#shading-the-terrain).

```{index} single: DEM; several
```

## Using several DEMs

Say you have two DEMs. The one of the Alps has a height every 5 meters, the one of Europe only every 90 meters. Which one does
QMapShack use?

To find the height of a place, QMapShack goes through the list of DEMs from top to bottom. It uses the first active DEM that
has data for that place.

```{image} ../images/elevation-data/elevation-data-order.svg
:width: 100%
```

So drag the finer DEM to the top of the list. If the DEM of Europe were first, QMapShack would always use that one, even in
the Alps.

The same goes for painting: where painted DEMs overlap, you see the first one in the list. Each DEM has its own settings,
so turn on the shading for each of them.

Maps work the other way around. They are [stacked like sheets](map-stack.md): the last one is on top.

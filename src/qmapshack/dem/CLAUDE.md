## DEM lookups — `CDemDraw`

The draw thread holds `CDemItem::mutexActiveDems` for a whole draw. `getElevationAt()`/`getSlopeAt()` wait for it;
only the mouse-move status and the ruler's status and paint pass `wait = false` and get `NOFLOAT` during a draw. Line
lookups take the lock once for all points.

`CDemVRT::getElevationAt()`/`getSlopeAt()` read from the original file: the warped dataset warps a 512x128 block for
each point. GDAL's value of a pixel is the one at its center. Get the pixel from `wgs84ToPixel`, not from `CProj` and the
geotransform: GDAL also handles CRSs with a height and longitudes past 180°. Do not use `InterpolateAtPoint()`: it reads
64x64 pixels, for WCS each time with a request of its own.

## Pixel size for slope and hillshading

The slope needs the size on the ground of the pixels read (`pixelSizeOnGround()`), not `xscale`/`yscale`: Web Mercator
stretches by 1 / cos(latitude), and `draw()` reads larger pixels if zoomed out. `draw()` takes it once, at the center of
the view. The hillshading uses `xscale`/`yscale` on purpose: with the size on the ground it is barely visible if zoomed
out.

## Overlapping DEMs

Where DEMs overlap, the first active DEM in the list is drawn. `CDemDraw::drawt()` draws the list from last to first;
`CDemVRT::draw()` erases what is below its data before painting its layers. Legends follow in a second pass. A DEM
out of scale or with no layer enabled erases nothing, while lookups still take its values.

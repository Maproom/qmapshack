## DEM lookups — `CDemDraw`

The draw thread holds `CDemItem::mutexActiveDems` for a whole draw. `getElevationAt()`/`getSlopeAt()` wait for it;
only the mouse-move status and the ruler's status and paint pass `wait = false` and get `NOFLOAT` during a draw. Line
lookups take the lock once for all points.

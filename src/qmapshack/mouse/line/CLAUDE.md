## Architecture: mouse/line editor

`src/qmapshack/mouse/line/`; the three editors are in `mouse/`.

```
IMouseEditLine          – owns the point list (SGisLine), undo/redo history,
│                          routing mode buttons, and the active ILineOp
├── CMouseEditTrk       – edits a track (CGisItemTrk)
├── CMouseEditRte       – edits a route (CGisItemRte)
└── CMouseEditArea      – edits an area overlay (CGisItemOvlArea)

ILineOp                 – base for one interactive editing operation
├── CLineOpAddPoint     – insert new points / extend the line
├── CLineOpMovePoint    – drag an existing point to a new position
├── CLineOpDeletePoint  – remove a point
└── CLineOpSelectRange  – select a range of points for bulk operations
```

`IMouseEditLine` delegates all mouse events to the active `ILineOp`. Switching the toolbar button
deletes the current op and creates a new one.

### Routing event-loop re-entrancy — the subsystem's key invariant

The router's `calcRoute()` (via `CRouterSetup`) shows a `CProgressDialog` running a nested `QEventLoop`. The full Qt
event pipeline stays live while it spins, so during routing:

- `mouseMove()` fires; `CLineOpAddPoint`/`CLineOpMovePoint` ignore it while `isRouting`.
- A right-click reaches `abortStep()` → `restoreFromHistory()`, which reallocates `points` and
  invalidates every saved index or pointer into it.
- A left-click can re-enter `leftClick()`.

**Any `ILineOp` that triggers routing calls `runRoutingAndPin(coord)` and returns at once on `false`** (aborted;
`idxFocus` no longer valid). It pins the coord; `slotTimeoutRouting()` sets `isRouting` around `finalizeOperation()`,
and subclasses test it in `leftClick()`/`mouseMove()`.

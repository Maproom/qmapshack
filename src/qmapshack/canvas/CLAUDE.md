## IDrawContext — logical vs device pixels (HiDPI)

`convertRad2Px()` / `convertPx2Rad()` work in **logical** viewport pixels (built from `center` and
`scale*zoomFactor`) so they match Qt mouse/widget coordinates. The draw **buffers** are **device**
pixels: `bufWidth/bufHeight = viewWidth/viewHeight * pixelRatio + 2*BUFFER_BORDER`, and `draw()`
divides the scale by `pixelRatio`.

**Never compare a `convertRad2Px()` result against `bufWidth`/`bufHeight`** — they agree only at
`pixelRatio == 1`. Use `viewWidth`/`viewHeight` for viewport-fit tests.

Test HiDPI paths on a normal screen with `QT_SCALE_FACTOR=2 build/bin/qmapshack`, adding
`QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough` for fractional factors like 1.5.

### Across the projection's seam

The caller unwraps longitudes by meaning (line: `convertRad2Px(QPolygonF&)` chains them; rectangle, tile, outline:
`convertRad2PxShape()` keeps them; item box: `IGisItem::lonRange()`); the context moves the result by whole
`worldWidth` next to the focus (0 for non-cylindrical projections: nothing moves). A box's east may pass 180°.
Data is selected per range within ±180°: `IDrawContext::viewports()` for the buffer, `splitAt180()` for any other box.

### Applying a new viewport size

A draw thread holds its buffer with the mutex unlocked, so a resize is deferred.
`CCanvas::slotUpdateDrawContextViewport()` is the only path that applies size and pixel ratio: it reads
`size()`/`devicePixelRatio()` at apply time (never a size captured earlier: a queued resize for an intermediate
geometry can arrive after the final one), applies all or nothing (`canResize()` before `resize()`), and
`paintEvent()` reconciles a context left behind (a canvas shown again at the same geometry gets no resize event).
Retries come from `timerViewport` and each context's `finished`. `print()` must `waitForDrawContexts()` before and
after its second `draw()`.

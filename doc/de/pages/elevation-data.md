# Höhendaten sind Zahlen, kein Bild

Eine Karte ist ein Bild. Höhendaten sind ein Raster aus Zahlen: Jede Zahl ist die Höhe eines Ortes. Ein solches Raster heißt
auch *DEM*, digitales Höhenmodell.

```{image} ../images/elevation-data/elevation-data-grid.svg
:width: 100%
```

QMapShack kann diese Zahlen ablesen, und es kann mit ihnen das Gelände auf der Karte darstellen.

```{index} single: DEM; ohne Schummerung
```

## Höhen ablesen

Sobald ein DEM aktiv ist, kennt QMapShack die Höhe jedes Ortes, den das DEM abdeckt. Die Karte sieht aus wie vorher, aber
QMapShack verwendet die Zahlen:

- Die Statusleiste zeigt Höhe und Hangneigung an der Position des Mauszeigers.
- Wenn Sie einen Track zeichnen, erhalten seine Punkte ihre Höhe aus dem DEM, sofern der Router sie nicht schon geliefert
    hat. Anstieg und Abstieg sehen Sie bereits beim Zeichnen.

Schritt für Schritt: [Das DEM einschalten](quickstart-dem.md#das-dem-einschalten) und [Höhen aus dem
DEM](quickstart-draw-track.md#höhen-aus-dem-dem).

```{index} single: DEM; Farben auf der Karte
```

## Das Gelände darstellen

QMapShack kann das Gelände auch über die Karte zeichnen. Das ist ausgeschaltet, bis Sie es in den Einstellungen des DEM
einschalten:

- **Schummerung** fügt Licht und Schatten hinzu. Berge und Täler treten hervor.
- **Hangneigung** färbt steiles Gelände ein, von Grün bis Rot. Das steilste Gelände ist rot.
- **Höhenfärbung** färbt die Karte nach der Höhe ein, von Blau bis Rot. Stellen Sie zuerst die niedrigste und die höchste
    Höhe ein. Alles außerhalb wird grau.

Schritt für Schritt, für die Schummerung: [Das Gelände schummern](quickstart-dem.md#das-gelände-schummern).

```{index} single: DEM; mehrere
```

## Mehrere DEMs verwenden

Angenommen, Sie haben zwei DEMs. Das für die Alpen enthält alle 5 Meter eine Höhe, das für Europa nur alle 90 Meter. Welches
verwendet QMapShack?

Um die Höhe eines Ortes zu finden, geht QMapShack die Liste der DEMs von oben nach unten durch. Es verwendet das erste aktive
DEM, das Daten für diesen Ort hat.

```{image} ../images/elevation-data/elevation-data-order.svg
:width: 100%
```

Ziehen Sie deshalb das feinere DEM an den Anfang der Liste. Stünde das DEM für Europa oben, würde QMapShack immer dieses
verwenden, auch in den Alpen.

Das gilt auch für die Darstellung: Wo sich dargestellte DEMs überlappen, sehen Sie das erste in der Liste. Jedes DEM hat
eigene Einstellungen. Schalten Sie die Schummerung deshalb für jedes DEM ein.

Bei Karten ist es umgekehrt. Karten [liegen auf einem Stapel](map-stack.md): Die letzte liegt obenauf.

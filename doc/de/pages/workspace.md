# Der Arbeitsplatz ist Ihr Schreibtisch

Stellen Sie sich den Arbeitsplatz als Ihren Schreibtisch vor. Dateien und Datenbanken sind der Schrank daneben. Sie holen
ein Projekt aus dem Schrank, bearbeiten es am Schreibtisch und legen es zurück, wenn Sie fertig sind.

```{image} ../images/workspace/workspace-desk.svg
:width: 100%
```

```{index} single: Arbeitsplatz; so funktioniert er
```

```{index} single: Projekt; laden und speichern
```

## Laden und speichern

Ein *Projekt* ist eine Sammlung von Tracks, Wegpunkten, Routen und Gebieten. Wenn Sie es laden, legt QMapShack eine Kopie
davon im Bereich **Arbeitsplatz** ab. Was Sie auf der Karte sehen und bearbeiten, ist diese Kopie. Das Original in der Datei
oder Datenbank ändert sich erst, wenn Sie das Projekt speichern.

Solange ein Projekt ungespeicherte Änderungen hat, sehen Sie im Bereich **Arbeitsplatz** in seiner Zeile eine
Speichern-Schaltfläche.

QMapShack kann nicht jedes Format schreiben, das es lesen kann. Eine geänderte `.fit`-Aufzeichnung zum Beispiel müssen Sie
als neue Datei in einem anderen Format speichern, etwa als `.gpx`.

```{index} single: Ungespeicherte Änderungen
```

## Beenden, ohne zu speichern

Sie können QMapShack jederzeit beenden. Beim nächsten Start sind Ihre Projekte wieder im Arbeitsplatz, einschließlich Ihrer
ungespeicherten Änderungen.

Diese Änderungen gibt es aber nur im Arbeitsplatz. Damit sie in Ihre Datei oder Datenbank kommen, müssen Sie das Projekt
speichern. Beim Beenden erinnert QMapShack Sie nicht daran.

Wenn Sie nicht selbst ans Speichern denken möchten, klicken Sie mit der rechten Maustaste auf das Projekt und dann auf
**Autom. Speichern**. Von da an speichert QMapShack jede Änderung an diesem Projekt sofort.

```{index} single: Datenbank; oder Datei
```

## Datei oder Datenbank wählen

Eine Datei enthält ein einziges Projekt. Sie eignet sich am besten für eine Tour, die Sie weitergeben möchten.

Eine Datenbank enthält beliebig viele Projekte, die Sie in Ordnern organisieren. Nutzen Sie sie für Ihre eigene Sammlung.

Derselbe Track kann sogar in mehreren Projekten liegen. Die Datenbank speichert ihn nur einmal. Eine gespeicherte Änderung
erscheint deshalb auch in den anderen Projekten, sobald Sie sie das nächste Mal laden.

Liegt Ihre Datenbank auf einem USB-Stick oder einem Server, speichern Sie Ihre Änderungen vor dem Beenden. Ist die
Datenbank beim nächsten Start nicht erreichbar, gehen ungespeicherte Änderungen an ihren Projekten verloren.

```{index} single: Löschen; was dabei passiert
```

## Schließen und löschen

Wenn Sie ein Projekt schließen, entfernen Sie es nur aus dem Arbeitsplatz. In Ihrer Datei oder Datenbank bleibt es
erhalten. Bei ungespeicherten Änderungen fragt QMapShack, ob Sie diese vorher speichern möchten.

Was beim Löschen eines Tracks passiert, hängt davon ab, wo Sie ihn löschen:

| Wo Sie den Track löschen | Was passiert |
|---|---|
| Im Arbeitsplatz, in einem Projekt aus einer Datei | Der Track wird beim nächsten Speichern des Projekts aus der Datei entfernt. |
| Im Arbeitsplatz, in einem Projekt aus einer Datenbank | Der Track verschwindet nur aus dem Arbeitsplatz. In der Datenbank bleibt er so erhalten, wie Sie ihn zuletzt gespeichert haben. |
| Im Bereich **Datenbank** | Der Track wird aus diesem Projekt entfernt. Liegt er in keinem anderen Projekt, wird er nach **Verloren & Gefunden** verschoben. |

Um einen Track zurückzuholen, laden Sie **Verloren & Gefunden** in den Arbeitsplatz. Kopieren Sie den Track in ein Projekt
aus derselben Datenbank und speichern Sie dieses Projekt. Endgültig weg ist ein Track erst, wenn Sie ihn auch aus
**Verloren & Gefunden** löschen.

Dasselbe gilt für Wegpunkte, Routen und Gebiete.

## Verwandte Seiten

- [Eine GPX-Datei laden](quickstart-load-file.md)
- [Ihre Arbeit speichern](quickstart-save.md)
- [Datenbanken](quickstart-database.md)

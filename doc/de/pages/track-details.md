# Trackdetails

Die Trackdetails zeigen einen Track auf viele Arten zugleich: Graphen, eine kleine Karte, eine Zusammenfassung und eine Tabelle aller Punkte. Diese Seite erklärt, was jeder Teil tut und wo jede Einstellung gespeichert wird. Außerdem erfahren Sie, welche Änderungen einen Track betreffen und welche alle Tracks.

Bilder: *Datenquelle: BEV – Bundesamt für Eich- und Vermessungswesen, CC BY 4.0*; *Datenquelle: Land Tirol -
data.tirol.gv.at, CC BY 4.0*.

```{index} single: Track; Details
```

## Die Trackdetails öffnen

1. Klicken Sie im Bereich **Arbeitsplatz** mit der rechten Maustaste auf einen Track und dann auf **Bearbeiten...**.
2. Die Trackdetails öffnen sich in einem neuen Reiter neben der Karte.

```{image} ../images/track-details/track-details-dialog.png
:width: 100%
```

Die Leiste oben enthält den Namen des Tracks und die Knöpfe **Stil**, **Aktivität**, **Energie**, **Historie** und
**Filter**, blau umrahmt. Sie ändern den Track. Mit den gelb umrahmten Elementen wählen Sie das Szenario, also die
Anordnung von allem darunter. Der Knopf mit dem Stift macht den Track schreibgeschützt oder bearbeitbar, der Knopf **?**
öffnet diese Seite.

Unter den Knöpfen liegt die Werteanzeige. Dann folgen die Graphen, die Karte, die Zusammenfassung, der Kommentar und die
Tabellen.

## Wo eine Einstellung gespeichert wird

Bevor Sie etwas ändern, fragen Sie sich: Soll das für jeden Track gleich aussehen oder nur für diesen? Jede
Einstellung liegt an einem von vier Orten.

````{container} qms-places
```{admonition} Szenario: die Anordnung
:class: qms-place qms-scenario

Diese Einstellungen gelten für alle Tracks mit demselben Szenario.

- Welche Teile gezeigt werden, wo und wie groß
- Jeder Graph: Werte, Achsenseite, Linienfarben, Strecke oder Zeit, gefüllt oder Linien, Aktivitäten
- Grenzen der Graphen
- Spalten der Punkttabelle
- Namen der Wegpunkte in den Graphen
- Werteanzeige ein- oder ausgeblendet
```

```{admonition} Der Track: seine eigenen Daten
:class: qms-place qms-track

Diese Daten werden mit dem Track gespeichert und gehen mit, wohin der Track geht.

- Das Szenario, mit dem er sich öffnet
- Name, Kommentar, Beschreibung, Links
- Trackfarbe und was die Linie färbt
- Linienbreite, Pfeile und Grenzen des Farbverlaufs mit **Dieser Track**
- Grenzen der Graphen mit **Nur dieser Track**
- Aktivität jedes Punkts und ob er ausgeblendet ist
- Energieverbrauch und Historie
```

```{admonition} Einstellungen: alle Tracks
:class: qms-place qms-settings

Diese Einstellungen haben einen Wert für alle Tracks auf diesem Rechner.

- Linienbreite, Pfeile und Grenzen des Farbverlaufs mit **Alle Tracks**
- Farben der Aktivitäten
- Die zuletzt eingegebenen Werte jedes Filters
- Belagsdatenbanken und Belagsdetails
- Vorgaben für den Energieverbrauch
- Das Verzeichnis der Szenariodateien
```

```{admonition} Nicht gespeichert: nur für jetzt
:class: qms-place qms-none

Das beginnt jedes Mal neu, wenn Sie den Reiter öffnen.

- Zoom der kleinen Karte
- Welche Punkte die Tabelle zeigt (zuerst **Sichtbare**)
- Ob das Filterfenster offen ist
- Die Spalten der Werteanzeige: Sie richten sich nach den Daten des Tracks und der Breite des Fensters
```
````

## Mit Szenarien arbeiten

Ein Szenario ist eine gespeicherte Anordnung, kein Teil des Tracks. Eine Wanderung, eine Radtour und ein Skitag brauchen vielleicht verschiedene Graphen. Legen Sie für jede ein Szenario an und wechseln Sie mit der Liste der Szenarien oben rechts zwischen ihnen. Jeder Track merkt sich das zuletzt benutzte Szenario.

1. Klicken Sie auf **Szenario → Anordnen...**, um Teile zu verschieben, zu vergrößern, hinzuzufügen oder zu entfernen oder um einen Graphen zu ändern. Ein `*` hinter dem Namen des Szenarios zeigt ungespeicherte Änderungen an.
2. Klicken Sie auf **Szenario → Speichern**, um die Änderung im Szenario zu behalten. Jeder Track mit diesem Szenario zeigt die Änderung.
3. Oder klicken Sie auf **Szenario → Speichern unter...**, um die Änderung als neues Szenario zu behalten. Das alte bleibt, wie es war.

Mit **Umbenennen...** und **Löschen...** verwalten Sie Ihre eigenen Szenarien. Auch das eingebaute Szenario **Standard** können Sie ändern; **Zurücksetzen...** bringt seine ursprüngliche Anordnung zurück.

Um ein Szenario für mehrere Tracks festzulegen, wählen Sie die Tracks im Bereich **Arbeitsplatz** aus. Klicken Sie dann mit der rechten Maustaste auf die Auswahl und wählen Sie das Szenario unter **Szenario festlegen**.

## Die Teile

| Teil | Was er zeigt | Gespeichert in |
|---|---|---|
| Werteanzeige | Die Werte an der Mausposition und die eines gewählten Bereichs | [Szenario]{.qms-tag .qms-scenario}: ein- oder ausgeblendet |
| Graphen | Ein oder mehrere Werte entlang der Strecke oder der Zeit | [Szenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} für Grenzen mit **Nur dieser Track** |
| Karte | Eine kleine Karte des Tracks, gezeichnet mit den Karten Ihrer Kartenansicht | [Nicht gespeichert]{.qms-tag .qms-none} |
| Zusammenfassung | Länge, Auf- und Abstieg, Zeiten, Geschwindigkeiten, Start und Ziel | Aus dem Track berechnet |
| Kommentar | Beschreibung, Kommentar und Links des Tracks | [Track]{.qms-tag .qms-track} |
| Zusammenfassung und Kommentar | Zusammenfassung und Kommentar in einem Teil | Aus dem Track berechnet, [Track]{.qms-tag .qms-track} |
| Aktivitäten | Eine Zeile pro Aktivität, sobald der Track mehr als eine hat | [Track]{.qms-tag .qms-track}, die Farben in [Einstellungen]{.qms-tag .qms-settings} |
| Belag | Der Belag entlang des Tracks, aus Belagsdatenbanken | [Einstellungen]{.qms-tag .qms-settings} |
| Trackpunktinformationen | Wegpunkte und andere Informationen entlang des Tracks | [Track]{.qms-tag .qms-track} |
| Trackpunkte | Eine Zeile für jeden Trackpunkt | Spalten: [Szenario]{.qms-tag .qms-scenario}; Punkte: [Nicht gespeichert]{.qms-tag .qms-none} |

Lassen Sie die Maus auf einem Graphen ruhen, um alle Werte an dieser Stelle und die des gewählten Bereichs zu sehen, auch Datum und Uhrzeit. Klicken Sie mit der rechten Maustaste auf einen Graphen und dann auf **Graph...**, um ihn zu ändern, oder auf **Grenzen...**, um seine Grenzen festzulegen. Das Mausrad zoomt die kleine Karte in denselben Schritten wie die Kartenansicht.

## Die Knöpfe

Die Knöpfe ändern den Track, nicht die Anordnung.

| Knopf | Was er tut | Gespeichert in |
|---|---|---|
| **Stil** | Trackfarbe, was die Linie färbt, Grenzen des Farbverlaufs, Linienbreite und Pfeile | [Track]{.qms-tag .qms-track}, [Einstellungen]{.qms-tag .qms-settings} mit **Alle Tracks** |
| **Aktivität** | Setzt die Aktivität des ganzen Tracks | [Track]{.qms-tag .qms-track} |
| **Energie** | Energieverbrauch beim Radfahren, aus Gewicht, Wind, Untergrund und mehr | [Track]{.qms-tag .qms-track} |
| **Historie** | Listet jede Änderung auf; wählen Sie eine aus, um zu ihr zurückzukehren | [Track]{.qms-tag .qms-track} |
| **Filter** | Ändert die Punkte: glätten, ausdünnen, Höhen ergänzen, teilen und mehr | [Track]{.qms-tag .qms-track}, Ihre eingegebenen Werte in [Einstellungen]{.qms-tag .qms-settings} |

Bei einem schreibgeschützten Track sind **Stil**, **Aktivität**, **Energie** und **Filter** deaktiviert. Das Szenario können Sie trotzdem ändern. In den Menüs der Graphen und der Tabelle der Trackpunkte ist ebenfalls alles deaktiviert, was den Track ändert.

## Hinweise und Fallstricke

```{warning}
Von den Werten auf dieser Seite behält eine GPX-Datei nur die Trackfarbe sowie die Aktivität jedes Punkts und ob er ausgeblendet ist. Um Szenario, Stil, Grenzen, Energiewerte und Historie zu behalten, speichern Sie das Projekt als `.qms` oder in einer Datenbank.
```

- Wenn Sie den Reiter mit ungespeicherten Änderungen am Szenario schließen, fragt QMapShack, ob es sie speichern soll. Wenn Sie QMapShack beenden, gehen die Änderungen ohne Nachfrage verloren.
- Wurde das Szenario eines Tracks gelöscht, öffnet sich der Track mit **Standard**. Ein umbenanntes Szenario behält seine Tracks.
- Ein Track auf einem GPS-Gerät merkt sich sein Szenario nicht.
- Die Szenariodateien liegen im Unterverzeichnis `Scenarios` Ihres [Hauptverzeichnisses](quickstart-main-window.md#das-hauptverzeichnis-einrichten). Ohne Hauptverzeichnis fragt QMapShack beim ersten Speichern eines Szenarios nach einem Verzeichnis. Kopieren Sie die Dateien, um Ihre Anordnungen auf einem anderen Rechner zu nutzen.
- Die Einstellungen von QMapShack liegen unter Linux in `~/.config/QLandkarte/QMapShack.conf` und unter Windows in der Registry.

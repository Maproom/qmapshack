# Trackdetails

Die Trackdetails zeigen einen Track auf viele Arten zugleich: Graphen, eine kleine Karte, eine Zusammenfassung und eine Tabelle aller Punkte. Diese Seite erklärt, was jeder Teil tut und wo jede Einstellung gespeichert wird. Außerdem erfahren Sie, welche Änderungen nur einen Track betreffen und welche alle Tracks.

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

Die Leiste oben enthält den Namen des Tracks und zwei Gruppen von Bedienelementen:

- Die Schaltflächen&nbsp;[1]{.qms-num} ändern den Track: **Stil**, **Aktivität**, **Energie**, **Historie** und **Filter**.
- Die Liste der Szenarien und die Schaltfläche **Szenario**&nbsp;[2]{.qms-num} ändern die Anordnung: welche Teile Sie darunter
    sehen und wo. Ein Szenario ist eine gespeicherte Anordnung.

Die Schaltfläche mit dem Stift macht den Track schreibgeschützt oder bearbeitbar, die Schaltfläche **?** öffnet diese
Seite.

Unter den Schaltflächen liegt die Werteanzeige&nbsp;[3]{.qms-num}, eine Zeile mit den Werten an der Mausposition. Dann folgen die Graphen&nbsp;[4]{.qms-num}, die Karte&nbsp;[5]{.qms-num}, die
Zusammenfassung&nbsp;[6]{.qms-num}, der Kommentar&nbsp;[7]{.qms-num} und die Tabellen&nbsp;[8]{.qms-num}&nbsp;[9]{.qms-num}&nbsp;[10]{.qms-num}.

## Wo eine Einstellung gespeichert wird

Bevor Sie etwas ändern, fragen Sie sich: Soll das für jeden Track gleich aussehen oder nur für diesen? Eine
Einstellung wird an einem von drei Orten gespeichert oder gar nicht.

````{container} qms-places
```{admonition} Szenario: die Anordnung
:class: qms-place qms-scenario

Diese Einstellungen gelten für alle Tracks mit demselben Szenario.

- Welche Teile gezeigt werden, wo und wie groß
- Jeder Graph: Werte, linke oder rechte Achse, Linienfarben, Strecke oder Zeit, gefüllt oder als Linie, Aktivitäten
- Grenzen der Graphen
- Spalten der Tabelle mit den Trackpunkten
- Beschriftungen in den Graphen, zum Beispiel Namen von Wegpunkten
- Werteanzeige ein- oder ausgeblendet
```

```{admonition} Der Track: seine eigenen Daten
:class: qms-place qms-track

Diese Daten werden mit dem Track gespeichert und mit ihm weitergegeben.

- Das Szenario, mit dem er sich öffnet
- Name, Kommentar, Beschreibung, Links
- Trackfarbe und wonach die Linie eingefärbt wird
- Linienbreite, Pfeile und Grenzen des Farbverlaufs mit der Einstellung **Dieser Track**
- Grenzen der Graphen, wenn **Nur dieser Track** aktiviert ist
- Aktivität jedes Punkts und ob er ausgeblendet ist
- Energieverbrauch und Historie
```

```{admonition} Einstellungen: alle Tracks
:class: qms-place qms-settings

Diese Einstellungen gelten für alle Tracks auf diesem Computer.

- Linienbreite, Pfeile und Grenzen des Farbverlaufs mit der Einstellung **Alle Tracks**
- Farben der Aktivitäten
- Die zuletzt eingegebenen Werte der meisten Filter
- Datenbanken für Straßenbeläge und ob **Belag im Detail** eingeschaltet ist
- Die zuletzt eingegebenen Werte für den Energieverbrauch
- Das Verzeichnis der Szenariodateien
```

```{admonition} Nicht gespeichert: nur vorübergehend
:class: qms-place qms-none

Diese Einstellungen werden bei jedem Öffnen des Reiters zurückgesetzt.

- Zoom der kleinen Karte und der Graphen
- Welche Punkte die Tabelle zeigt (zuerst **Sichtbare**)
- Ob das Filterfenster offen ist
- Die Spalten der Werteanzeige: Sie richten sich nach den Daten des Tracks und der Breite des Fensters
```
````

## Mit Szenarien arbeiten

Ein Szenario ist kein Teil des Tracks. Eine Wanderung, eine Radtour und ein Skitag brauchen vielleicht verschiedene Graphen. Legen Sie jeweils ein eigenes Szenario an und wechseln Sie mit der Liste der Szenarien&nbsp;[2]{.qms-num} oben rechts zwischen ihnen. Jeder Track merkt sich das zuletzt benutzte Szenario, sobald Sie sein Projekt speichern.

1. Klicken Sie auf **Szenario → Anordnen...**, um Teile zu verschieben, hinzuzufügen, zu entfernen oder ihre Größe zu ändern. Auch die Graphen ändern Sie hier. Ein `*` hinter dem Namen des Szenarios zeigt ungespeicherte Änderungen an.
2. Klicken Sie auf **Szenario → Speichern**, um die Änderung in das Szenario zu übernehmen. Jeder Track mit diesem Szenario zeigt die Änderung.
3. Oder klicken Sie auf **Szenario → Speichern unter...**, um die geänderte Anordnung als neues Szenario zu speichern. Das alte bleibt unverändert.

Mit **Umbenennen...** und **Löschen...** verwalten Sie Ihre eigenen Szenarien. Auch das eingebaute Szenario **Standard** können Sie ändern; **Zurücksetzen...** stellt die ursprüngliche Anordnung wieder her.

Um ein Szenario für mehrere Tracks festzulegen, wählen Sie die Tracks im Bereich **Arbeitsplatz** aus. Klicken Sie dann mit der rechten Maustaste auf die Auswahl und wählen Sie das Szenario unter **Szenario festlegen**.

## Die Teile

| Teil | Was er zeigt | Gespeichert in |
|---|---|---|
| **Werteanzeige**&nbsp;[3]{.qms-num} | Die Werte an der Mausposition (**Punkt**) und für einen ausgewählten Abschnitt des Tracks (**Bereich**) | [Szenario]{.qms-tag .qms-scenario}: ein- oder ausgeblendet |
| **Graphen**&nbsp;[4]{.qms-num} | Ein oder mehrere Werte entlang der Strecke oder der Zeit | [Szenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} für Grenzen mit **Nur dieser Track** |
| **Karte**&nbsp;[5]{.qms-num} | Eine kleine Karte des Tracks, gezeichnet mit den Karten Ihrer Kartenansicht | [Nicht gespeichert]{.qms-tag .qms-none} |
| **Zusammenfassung**&nbsp;[6]{.qms-num} | Länge, Auf- und Abstieg, Zeiten, Geschwindigkeiten, Start und Ende | Aus dem Track berechnet |
| **Kommentar**&nbsp;[7]{.qms-num} | Beschreibung, Kommentar und Links des Tracks | [Track]{.qms-tag .qms-track} |
| **Zusammenfassung und Kommentar** | Beides in einem Teil | Aus dem Track berechnet, [Track]{.qms-tag .qms-track} |
| **Trackpunkte**&nbsp;[8]{.qms-num} | Die Punkttabelle mit einer Zeile für jeden Trackpunkt | Spalten: [Szenario]{.qms-tag .qms-scenario}; Punkte: [Nicht gespeichert]{.qms-tag .qms-none} |
| **Aktivitäten**&nbsp;[9]{.qms-num} | Eine Zeile pro Aktivität, sobald der Track mehr als eine hat | [Track]{.qms-tag .qms-track}; Farben: [Einstellungen]{.qms-tag .qms-settings} |
| **Belag** | Der Belag entlang des Tracks, aus Datenbanken für Straßenbeläge | [Einstellungen]{.qms-tag .qms-settings} |
| **Trackpunktinformationen**&nbsp;[10]{.qms-num} | Wegpunkte in der Nähe des Tracks und Ihre Notizen zu Trackpunkten | Notizen: [Track]{.qms-tag .qms-track}; Wegpunkte: im Projekt |

## Mit den Graphen arbeiten

- **Werte ablesen:** Lassen Sie den Mauszeiger auf einem Graphen ruhen. Sie sehen alle Werte an dieser Position, auch
    Datum und Uhrzeit.
- **Zoomen:** Drehen Sie das Mausrad. Ziehen Sie den Graphen, um ihn zu verschieben. Um wieder alles zu sehen, klicken
    Sie mit der rechten Maustaste auf den Graphen und dann auf **Zoom zurücksetzen**. Das Mausrad zoomt auch die kleine
    Karte&nbsp;[5]{.qms-num}.
- **Einen Abschnitt auswählen:** Klicken Sie auf den Anfang und dann auf das Ende. Eine kleine Werkzeugleiste zeigt, was
    Sie mit dem Abschnitt tun können. Ein weiterer Klick auf den Graphen hebt die Auswahl auf. Solange ein Abschnitt
    ausgewählt ist, sind die meisten Schaltflächen und die Liste der Szenarien deaktiviert.
- **Einen Graphen ändern:** Klicken Sie mit der rechten Maustaste darauf und dann auf **Graph...**.
- **Grenzen festlegen:** Klicken Sie mit der rechten Maustaste auf den Graphen und dann auf **Grenzen...**. Eine Grenze
    gilt für alle Graphen, die denselben Wert zeigen.

## Die Schaltflächen

Die Schaltflächen ändern den Track, nicht die Anordnung.

| Schaltfläche | Was sie tut | Gespeichert in |
|---|---|---|
| **Stil** | Trackfarbe, wonach die Linie eingefärbt wird, Grenzen des Farbverlaufs, Linienbreite und Pfeile | [Track]{.qms-tag .qms-track}, [Einstellungen]{.qms-tag .qms-settings} mit **Alle Tracks** |
| **Aktivität** | Legt die Aktivität für den ganzen Track fest | [Track]{.qms-tag .qms-track} |
| **Energie** | Energieverbrauch beim Radfahren, berechnet aus Gewicht, Wind, Untergrund und mehr; braucht Zeiten und Höhen | [Track]{.qms-tag .qms-track} |
| **Historie** | Listet Änderungen an den Punkten, der Aktivität und den Texten auf; wählen Sie eine aus, um zu ihr zurückzukehren | [Track]{.qms-tag .qms-track} |
| **Filter** | Ändert die Punkte: glätten, ausdünnen, Höhen ergänzen, teilen und mehr | [Track]{.qms-tag .qms-track}; die meisten eingegebenen Werte: [Einstellungen]{.qms-tag .qms-settings} |

Bei einem schreibgeschützten Track sind **Stil**, **Aktivität**, **Energie** und **Filter** deaktiviert. Auch den Namen, die Texte und die Punkte können Sie nicht ändern. Sie können aber das Szenario wechseln, Grenzen festlegen und in der **Historie** zurückgehen.

## Hinweise und Fallstricke

```{warning}
Eine GPX-Datei speichert nicht alles. Verloren gehen das Szenario, die Grenzen, die Energiewerte und vom Stil alles außer der Trackfarbe. Die Datei listet Ihre Änderungen auf, aber nach dem erneuten Laden können Sie nicht mehr zu ihnen zurückkehren. Um alles zu behalten, speichern Sie das Projekt als `.qms` oder in einer Datenbank.
```

- Wenn Sie den Reiter mit ungespeicherten Änderungen am Szenario schließen, fragt QMapShack, ob Sie die Änderungen speichern möchten. Wenn Sie QMapShack beenden, den Track löschen oder sein Projekt schließen, gehen sie ohne Nachfrage verloren.
- Wenn Sie in der **Historie** zurückgehen und dann den Track ändern, gehen die späteren Einträge verloren.
- Wurde das Szenario eines Tracks gelöscht, öffnet sich der Track mit **Standard**. Wenn Sie ein Szenario umbenennen, bleibt es seinen Tracks zugeordnet.
- Ein Track auf einem GPS-Gerät merkt sich sein Szenario nicht.
- Die Szenariodateien liegen im Unterverzeichnis `Scenarios` Ihres [Hauptverzeichnisses](quickstart-main-window.md#das-hauptverzeichnis-einrichten). Ohne Hauptverzeichnis fragt QMapShack beim ersten Speichern eines Szenarios nach einem Verzeichnis. Um Ihre Anordnungen auf einem anderen Computer zu nutzen, kopieren Sie die Dateien dorthin und starten Sie QMapShack neu.
- Die Einstellungen von QMapShack liegen unter Linux in `~/.config/QLandkarte/QMapShack.conf` und unter Windows in der Registry.

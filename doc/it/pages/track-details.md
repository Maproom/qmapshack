# Dettagli della traccia

I dettagli della traccia mostrano una traccia in molti modi insieme: grafici, una piccola mappa, un riepilogo e una tabella di tutti i punti. Questa pagina spiega cosa fa ogni parte e dove viene conservata ogni impostazione. Ti dice anche quali modifiche riguardano una sola traccia e quali tutte.

Immagini: *Datenquelle: BEV – Bundesamt für Eich- und Vermessungswesen, CC BY 4.0*; *Datenquelle: Land Tirol -
data.tirol.gv.at, CC BY 4.0*.

```{index} single: Traccia; dettagli
```

## Aprire i dettagli della traccia

1. Fai clic con il tasto destro su una traccia nel riquadro **Spazio di lavoro** e fai clic su **Modifica...**.
2. I dettagli della traccia si aprono in una nuova scheda accanto alla mappa.

```{image} ../images/track-details/track-details-dialog.png
:width: 100%
```

La barra in alto contiene il nome della traccia e i pulsanti **Stile**, **Attività**, **Energia**, **Storico** e
**Filtri**, incorniciati in blu. Cambiano la traccia. Con i controlli nella cornice gialla scegli lo scenario: la
disposizione di tutto ciò che sta sotto. Il pulsante con la matita rende la traccia di sola lettura o modificabile, e il
pulsante **?** apre questa pagina.

Sotto i pulsanti c'è il pannello dei valori. Poi vengono i grafici, la mappa, il riepilogo, il commento e le tabelle.

## Dove viene conservata un'impostazione

Prima di cambiare qualcosa, chiediti: deve apparire uguale per ogni traccia o solo per questa? Ogni impostazione sta
in uno di quattro posti.

````{container} qms-places
```{admonition} Scenario: la disposizione
:class: qms-place qms-scenario

Tutte le tracce che usano lo stesso scenario condividono queste impostazioni.

- Quali parti sono mostrate, dove e quanto grandi
- Ogni grafico: valori, lato dell'asse, colori delle linee, distanza o tempo, riempito o linee, attività
- Limiti dei grafici
- Colonne della tabella dei punti
- Nomi dei waypoint nei grafici
- Pannello dei valori mostrato o nascosto
```

```{admonition} La traccia: i suoi dati
:class: qms-place qms-track

Questi dati sono salvati con la traccia e la seguono ovunque vada.

- Lo scenario con cui si apre
- Nome, commento, descrizione, link
- Colore della traccia e cosa colora la linea
- Spessore della linea, frecce e limiti del gradiente con **Questa traccia**
- Limiti dei grafici con **Solo questa traccia**
- Attività di ogni punto e se è nascosto
- Consumo di energia e storico
```

```{admonition} Impostazioni: tutte le tracce
:class: qms-place qms-settings

Queste impostazioni hanno un solo valore per tutte le tracce su questo computer.

- Spessore della linea, frecce e limiti del gradiente con **Tutte le tracce**
- Colori delle attività
- Gli ultimi valori inseriti in ogni filtro
- Database delle superfici e dettagli delle superfici
- Valori predefiniti per il consumo di energia
- La cartella dei file degli scenari
```

```{admonition} Non conservato: solo per ora
:class: qms-place qms-none

Questo riparte da capo ogni volta che si apre la scheda.

- Zoom della piccola mappa
- Quali punti mostra la tabella (all'inizio **Visibili**)
- Se la finestra dei filtri è aperta
- Le colonne del pannello dei valori: seguono i dati della traccia e la larghezza della finestra
```
````

## Lavorare con gli scenari

Uno scenario è una disposizione salvata, non parte della traccia. Un'escursione, un giro in bici e una giornata sugli sci possono richiedere grafici diversi. Crea uno scenario per ciascuno e passa dall'uno all'altro con l'elenco degli scenari in alto a destra. Ogni traccia ricorda l'ultimo scenario usato.

1. Fai clic su **Scenario → Disponi...** per spostare, ridimensionare, aggiungere o togliere parti, o per cambiare un grafico. Un `*` dopo il nome dello scenario indica modifiche non salvate.
2. Fai clic su **Scenario → Salva** per tenere la modifica nello scenario. Ogni traccia che usa questo scenario mostra la modifica.
3. Oppure fai clic su **Scenario → Salva come...** per tenere la modifica come nuovo scenario. Quello vecchio resta com'era.

Con **Rinomina...** ed **Elimina...** gestisci i tuoi scenari. Puoi cambiare anche lo scenario incluso **Standard**; **Ripristina...** riporta la sua disposizione originale.

Per impostare uno scenario per più tracce, selezionale nel riquadro **Spazio di lavoro**. Poi fai clic con il tasto destro sulla selezione e scegli lo scenario in **Imposta lo scenario**.

## Le parti

| Parte | Cosa mostra | Conservata in |
|---|---|---|
| Pannello dei valori | I valori alla posizione del mouse e quelli di un tratto selezionato | [Scenario]{.qms-tag .qms-scenario}: mostrato o nascosto |
| Grafici | Uno o più valori lungo la distanza o il tempo | [Scenario]{.qms-tag .qms-scenario}, [Traccia]{.qms-tag .qms-track} per i limiti con **Solo questa traccia** |
| Mappa | Una piccola mappa della traccia, disegnata con le mappe della tua vista mappa | [Non conservato]{.qms-tag .qms-none} |
| Riepilogo | Lunghezza, salita e discesa, tempi, velocità, partenza e arrivo | Calcolato dalla traccia |
| Commento | La descrizione, il commento e i link della traccia | [Traccia]{.qms-tag .qms-track} |
| Riepilogo e commento | Riepilogo e commento in una sola parte | Calcolato dalla traccia, [Traccia]{.qms-tag .qms-track} |
| Attività | Una riga per attività, appena la traccia ne ha più di una | [Traccia]{.qms-tag .qms-track}, i colori in [Impostazioni]{.qms-tag .qms-settings} |
| Superficie | La superficie lungo la traccia, dai database delle superfici | [Impostazioni]{.qms-tag .qms-settings} |
| Informazioni punti traccia | Waypoint e altre informazioni lungo la traccia | [Traccia]{.qms-tag .qms-track} |
| Punti traccia | Una riga per ogni punto della traccia | Colonne: [Scenario]{.qms-tag .qms-scenario}; punti: [Non conservato]{.qms-tag .qms-none} |

Tieni fermo il mouse su un grafico per vedere tutti i valori in quel punto e quelli del tratto selezionato, compresi data e ora. Fai clic con il tasto destro su un grafico e poi su **Grafico...** per modificarlo, o su **Limiti...** per impostarne i limiti. La rotella del mouse ingrandisce la piccola mappa con gli stessi passi della vista mappa.

## I pulsanti

I pulsanti cambiano la traccia, non la disposizione.

| Pulsante | Cosa fa | Conservato in |
|---|---|---|
| **Stile** | Colore della traccia, cosa colora la linea, limiti del gradiente, spessore della linea e frecce | [Traccia]{.qms-tag .qms-track}, [Impostazioni]{.qms-tag .qms-settings} con **Tutte le tracce** |
| **Attività** | Imposta l'attività dell'intera traccia | [Traccia]{.qms-tag .qms-track} |
| **Energia** | Consumo di energia in bici, da peso, vento, fondo e altro | [Traccia]{.qms-tag .qms-track} |
| **Storico** | Elenca ogni modifica; selezionane una per tornarci | [Traccia]{.qms-tag .qms-track} |
| **Filtri** | Cambia i punti: smussare, ridurre, aggiungere quote, dividere e altro | [Traccia]{.qms-tag .qms-track}, i tuoi valori inseriti in [Impostazioni]{.qms-tag .qms-settings} |

Su una traccia di sola lettura, **Stile**, **Attività**, **Energia** e **Filtri** sono disattivati. Lo scenario puoi comunque cambiarlo. Nei menu dei grafici e della tabella dei punti è disattivato anche tutto ciò che cambia la traccia.

## Note e insidie

```{warning}
Dei valori di questa pagina, un file GPX conserva solo il colore della traccia, e l'attività di ogni punto e se è nascosto. Per conservare lo scenario, lo stile, i limiti, i valori di energia e lo storico, salva il progetto come `.qms` o in un database.
```

- Se chiudi la scheda con modifiche dello scenario non salvate, QMapShack chiede se salvarle. Se esci da QMapShack, le modifiche vanno perse senza alcuna richiesta.
- Se lo scenario di una traccia è stato eliminato, la traccia si apre con **Standard**. Uno scenario rinominato mantiene le sue tracce.
- Una traccia su un dispositivo GPS non ricorda il suo scenario.
- I file degli scenari sono nella sottocartella `Scenarios` della tua [cartella home](quickstart-main-window.md#impostare-la-cartella-home). Senza una cartella home, QMapShack chiede una cartella la prima volta che salvi uno scenario. Copia i file per usare le tue disposizioni su un altro computer.
- Le impostazioni di QMapShack sono in `~/.config/QLandkarte/QMapShack.conf` su Linux e nel registro su Windows.

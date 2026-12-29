# Dettagli della traccia

I dettagli della traccia mostrano una traccia in molti modi contemporaneamente: grafici, una piccola mappa, un riepilogo e una tabella di tutti i punti. Questa pagina spiega cosa fa ogni parte e dove viene conservata ogni impostazione. Ti dice anche quali modifiche riguardano una sola traccia e quali tutte.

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

La barra in alto contiene il nome della traccia e due gruppi di controlli:

- I pulsanti&nbsp;[1]{.qms-num} modificano la traccia: **Stile**, **Attività**, **Energia**, **Storico** e **Filtri**.
- I controlli dello scenario&nbsp;[2]{.qms-num} cambiano la disposizione: quali parti vedi sotto e dove. Uno
    scenario è una disposizione salvata.

Il pulsante con la matita rende la traccia di sola lettura o modificabile, e il pulsante **?** apre questa pagina.

Sotto i pulsanti c'è il pannello dei valori&nbsp;[3]{.qms-num}, una riga con i valori alla posizione del mouse. Poi vengono i grafici&nbsp;[4]{.qms-num}, la mappa&nbsp;[5]{.qms-num}, il riepilogo&nbsp;[6]{.qms-num}, il
commento&nbsp;[7]{.qms-num} e le tabelle&nbsp;[8]{.qms-num}&nbsp;[9]{.qms-num}&nbsp;[10]{.qms-num}.

## Dove viene conservata un'impostazione

Prima di cambiare qualcosa, chiediti: deve apparire uguale per ogni traccia o solo per questa? Un'impostazione
viene conservata in uno di tre posti, oppure non viene conservata.

````{container} qms-places
```{admonition} Scenario: la disposizione
:class: qms-place qms-scenario

Tutte le tracce che usano lo stesso scenario condividono queste impostazioni.

- Quali parti sono mostrate, dove e quanto grandi
- Ogni grafico: valori, lato dell'asse, colori delle linee, distanza o tempo, riempito o linee, attività
- Limiti dei grafici
- Colonne della tabella dei punti
- Etichette nei grafici, come i nomi dei waypoint
- Pannello dei valori mostrato o nascosto
```

```{admonition} La traccia: i suoi dati
:class: qms-place qms-track

Questi dati sono salvati con la traccia e la seguono ovunque vada.

- Lo scenario con cui si apre
- Nome, commento, descrizione, collegamenti
- Colore della traccia e in base a quale valore è colorata la linea
- Spessore della linea, frecce e limiti della sfumatura con **Questa traccia**
- Limiti dei grafici con **Solo questa traccia**
- Attività di ogni punto e se è nascosto
- Consumo di energia e storico
```

```{admonition} Impostazioni: tutte le tracce
:class: qms-place qms-settings

Queste impostazioni hanno un solo valore per tutte le tracce su questo computer.

- Spessore della linea, frecce e limiti della sfumatura con **Tutte le tracce**
- Colori delle attività
- Gli ultimi valori inseriti nella maggior parte dei filtri
- Database delle superfici e dettagli delle superfici
- Gli ultimi valori inseriti per il consumo di energia
- La cartella dei file degli scenari
```

```{admonition} Non conservato: solo finché la scheda è aperta
:class: qms-place qms-none

Queste impostazioni tornano allo stato iniziale ogni volta che apri la scheda.

- Zoom della piccola mappa e dei grafici
- Quali punti mostra la tabella (all'inizio **Visibili**)
- Se la finestra dei filtri è aperta
- Le colonne del pannello dei valori: dipendono dai dati della traccia e dalla larghezza della finestra
```
````

## Lavorare con gli scenari

Uno scenario non fa parte della traccia. Un'escursione, un giro in bici e una giornata sugli sci possono richiedere grafici diversi. Crea uno scenario per ciascuno e passa dall'uno all'altro con l'elenco degli scenari&nbsp;[2]{.qms-num} in alto a destra. Ogni traccia ricorda l'ultimo scenario usato, non appena salvi il suo progetto.

1. Fai clic su **Scenario → Disponi...** per spostare, ridimensionare, aggiungere o togliere parti, o per cambiare un grafico. Un `*` dopo il nome dello scenario indica modifiche non salvate.
2. Fai clic su **Scenario → Salva** per tenere la modifica nello scenario. Ogni traccia che usa questo scenario mostra la modifica.
3. Oppure fai clic su **Scenario → Salva come...** per tenere la modifica come nuovo scenario. Quello vecchio resta com'era.

Con **Rinomina...** ed **Elimina...** gestisci i tuoi scenari. Puoi modificare anche **Standard**, lo scenario già presente in QMapShack; **Ripristina...** lo riporta alla disposizione originale.

Per impostare uno scenario per più tracce, selezionale nel riquadro **Spazio di lavoro**. Poi fai clic con il tasto destro sulla selezione e scegli lo scenario in **Imposta lo scenario**.

## Le parti

| Parte | Cosa mostra | Conservata in |
|---|---|---|
| **Pannello dei valori**&nbsp;[3]{.qms-num} | I valori alla posizione del mouse e quelli di un tratto selezionato (**Intervallo**) | [Scenario]{.qms-tag .qms-scenario}: mostrato o nascosto |
| **Grafici**&nbsp;[4]{.qms-num} | Uno o più valori lungo la distanza o il tempo | [Scenario]{.qms-tag .qms-scenario}, [Traccia]{.qms-tag .qms-track} per i limiti con **Solo questa traccia** |
| **Mappa**&nbsp;[5]{.qms-num} | Una piccola mappa della traccia, disegnata con le mappe della tua vista mappa | [Non conservato]{.qms-tag .qms-none} |
| **Riepilogo**&nbsp;[6]{.qms-num} | Lunghezza, salita e discesa, tempi, velocità, inizio e fine | Calcolato in base ai dati della traccia |
| **Commento**&nbsp;[7]{.qms-num} | La descrizione, il commento e i collegamenti della traccia | [Traccia]{.qms-tag .qms-track} |
| **Riepilogo e commento** | I due precedenti in una sola parte | Calcolato in base ai dati della traccia, [Traccia]{.qms-tag .qms-track} |
| **Punti traccia**&nbsp;[8]{.qms-num} | La tabella dei punti, con una riga per ogni punto della traccia | Colonne: [Scenario]{.qms-tag .qms-scenario}; punti: [Non conservato]{.qms-tag .qms-none} |
| **Attività**&nbsp;[9]{.qms-num} | Una riga per attività, appena la traccia ne ha più di una | [Traccia]{.qms-tag .qms-track}, i colori in [Impostazioni]{.qms-tag .qms-settings} |
| **Superficie** | La superficie lungo la traccia, dai database delle superfici | [Impostazioni]{.qms-tag .qms-settings} |
| **Informazioni punti traccia**&nbsp;[10]{.qms-num} | Waypoint vicini alla traccia e le tue note sui punti della traccia | Note: [Traccia]{.qms-tag .qms-track}; waypoint: nel progetto |

## Lavorare con i grafici

- **Leggere i valori:** tieni fermo il mouse su un grafico. Vedi tutti i valori in quel punto, compresi data e ora.
- **Zoom:** gira la rotella del mouse, e trascina il grafico per spostarlo. Per rivedere tutto, fai clic con il tasto
    destro sul grafico e poi su **Ripristina zoom**. La rotella cambia anche lo zoom della piccola mappa&nbsp;[5]{.qms-num}.
- **Selezionare un tratto:** fai clic sul suo inizio e poi sulla sua fine. Una piccola barra degli strumenti mostra che
    cosa puoi fare con il tratto. Fai di nuovo clic sul grafico per annullare la selezione. Finché un tratto è
    selezionato, la maggior parte dei pulsanti e l'elenco degli scenari sono disattivati.
- **Modificare un grafico:** fai clic con il tasto destro sul grafico e poi su **Grafico...**.
- **Impostare i limiti:** fai clic con il tasto destro sul grafico e poi su **Limiti...**. Un limite vale per tutti i
    grafici che mostrano lo stesso valore.

## I pulsanti

I pulsanti modificano la traccia, non la disposizione.

| Pulsante | Cosa fa | Conservato in |
|---|---|---|
| **Stile** | Colore della traccia, in base a quale valore è colorata la linea, limiti della sfumatura, spessore della linea e frecce | [Traccia]{.qms-tag .qms-track}, [Impostazioni]{.qms-tag .qms-settings} con **Tutte le tracce** |
| **Attività** | Imposta l'attività dell'intera traccia | [Traccia]{.qms-tag .qms-track} |
| **Energia** | Consumo di energia in bici, in base a peso, vento, fondo e altro; richiede tempi e quote | [Traccia]{.qms-tag .qms-track} |
| **Storico** | Elenca le modifiche ai punti, all'attività e ai testi; selezionane una per tornarci | [Traccia]{.qms-tag .qms-track} |
| **Filtri** | Cambia i punti: smussare, ridurre, aggiungere quote, dividere e altro | [Traccia]{.qms-tag .qms-track}; la maggior parte dei valori che inserisci: [Impostazioni]{.qms-tag .qms-settings} |

Su una traccia di sola lettura, **Stile**, **Attività**, **Energia** e **Filtri** sono disattivati. Non puoi modificare nemmeno il nome, i testi e i punti. Puoi comunque cambiare scenario, impostare i limiti e tornare indietro nello **Storico**.

## Note ed errori comuni

```{warning}
Un file GPX non conserva tutto. Perde lo scenario, i limiti, i valori di energia e tutto lo stile tranne il colore della traccia. Elenca le tue modifiche, ma non puoi tornarci dopo aver caricato di nuovo il file. Per conservare tutto, salva il progetto come `.qms` o in un database.
```

- Se chiudi la scheda con modifiche dello scenario non salvate, QMapShack chiede se salvarle. Se esci da QMapShack, elimini la traccia o chiudi il suo progetto, le modifiche vanno perse senza alcun avviso.
- Se torni indietro nello **Storico** e poi modifichi la traccia, le voci successive vanno perse.
- Se lo scenario di una traccia è stato eliminato, la traccia si apre con **Standard**. Se rinomini uno scenario, le sue tracce continuano a usarlo.
- Una traccia su un dispositivo GPS non ricorda il suo scenario.
- I file degli scenari sono nella sottocartella `Scenarios` della tua [cartella home](quickstart-main-window.md#impostare-la-cartella-home). Senza una cartella home, QMapShack chiede una cartella la prima volta che salvi uno scenario. Per usare le tue disposizioni su un altro computer, copia lì i file e riavvia QMapShack.
- Le impostazioni di QMapShack sono in `~/.config/QLandkarte/QMapShack.conf` su Linux e nel registro di sistema su Windows.

# I dati altimetrici sono numeri, non un'immagine

Una mappa è un'immagine. I dati altimetrici sono una griglia di numeri: ogni numero è la quota di un luogo. Una griglia di
questo tipo si chiama anche *DEM*, modello digitale di elevazione.

```{image} ../images/elevation-data/elevation-data-grid.svg
:width: 100%
```

QMapShack può leggere questi numeri e può anche usarli per mostrare il terreno sulla mappa.

```{index} single: DEM; senza ombreggiatura
```

## Leggere le quote

Appena un DEM è attivo, QMapShack conosce la quota di ogni luogo che il DEM copre. La mappa appare come prima, ma QMapShack
usa i numeri:

- La barra di stato mostra la quota e la pendenza sotto il puntatore del mouse.
- Quando disegni una traccia, i suoi punti ricevono la quota dal DEM, a meno che non l'abbia già fornita il router. Vedi
    salita e discesa mentre disegni.

Passo per passo: [Attivare il DEM](quickstart-dem.md#attivare-il-dem) e [Quote dal
DEM](quickstart-draw-track.md#quote-dal-dem).

```{index} single: DEM; colori sulla mappa
```

## Mostrare il terreno

QMapShack può anche disegnare il terreno sopra la mappa. Questa funzione è disattivata finché non la attivi nelle
impostazioni del DEM:

- **Ombreggiatura** aggiunge luci e ombre. Montagne e valli risaltano.
- **Pendenza** colora il terreno ripido, dal verde al rosso. Il terreno più ripido è rosso.
- **Colorazione per quota** colora la mappa in base alla quota, dal blu al rosso. Imposta prima la quota minima e quella
    massima. Tutto ciò che resta fuori diventa grigio.

Passo per passo, per l'ombreggiatura: [Ombreggiare il terreno](quickstart-dem.md#ombreggiare-il-terreno).

```{index} single: DEM; più di uno
```

## Usare più DEM

Supponiamo che tu abbia due DEM. Quello delle Alpi contiene una quota ogni 5 metri, quello dell'Europa solo ogni 90 metri. Quale
usa QMapShack?

Per trovare la quota di un luogo, QMapShack scorre l'elenco dei DEM dall'alto in basso. Usa il primo DEM attivo che ha dati
per quel luogo.

```{image} ../images/elevation-data/elevation-data-order.svg
:width: 100%
```

Perciò conviene trascinare il DEM più fine all'inizio dell'elenco. Se il DEM dell'Europa fosse il primo, QMapShack userebbe
sempre quello, anche nelle Alpi.

Lo stesso vale per mostrare il terreno: dove si sovrappongono più DEM disegnati, vedi il primo dell'elenco. Ogni DEM ha le
proprie impostazioni, quindi attiva l'ombreggiatura per ciascuno.

Con le mappe è il contrario. Le mappe [formano una pila](map-stack.md): l'ultima è in cima.

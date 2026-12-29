# Lo spazio di lavoro è la tua scrivania

Immagina che lo spazio di lavoro sia la tua scrivania e che i file e i database siano lo schedario accanto. Prendi un progetto
dallo schedario, ci lavori alla scrivania e lo rimetti a posto quando hai finito.

```{image} ../images/workspace/workspace-desk.svg
:width: 100%
```

```{index} single: Spazio di lavoro; come funziona
```

```{index} single: Progetto; caricare e salvare
```

## Caricare e salvare

Un *progetto* è una raccolta di tracce, waypoint, itinerari e aree. Quando lo carichi, QMapShack ne mette una copia nel
riquadro **Spazio di lavoro**. Questa copia è ciò che vedi sulla mappa e ciò che modifichi. L'originale, nel file o nel
database, non cambia finché non salvi il progetto.

Finché un progetto ha modifiche non salvate, la sua riga nel riquadro **Spazio di lavoro** mostra un pulsante di
salvataggio.

QMapShack non può scrivere tutti i formati che sa leggere. Se modifichi una registrazione `.fit`, per esempio, devi salvarla
come nuovo file in un altro formato, come `.gpx`.

```{index} single: Modifiche non salvate
```

## Uscire senza salvare

Puoi uscire da QMapShack in qualsiasi momento. Al prossimo avvio ritrovi i tuoi progetti nello spazio di lavoro, comprese le
modifiche non salvate.

Per ora, però, queste modifiche si trovano solo nello spazio di lavoro. Per portarle nel tuo file o database devi salvare il
progetto. All'uscita QMapShack non te lo ricorda.

Se preferisci non pensare al salvataggio, fai clic con il tasto destro sul progetto e poi su **Salvataggio automatico**. Da
quel momento QMapShack salva subito ogni modifica a questo progetto.

```{index} single: Database; o file
```

## Scegliere tra un file e un database

Un file contiene un solo progetto. È la scelta migliore per un giro che vuoi condividere con altri.

Un database contiene tutti i progetti che vuoi, ordinati in cartelle. Usalo per la tua raccolta personale.

Puoi persino tenere la stessa traccia in più progetti. Il database la conserva una volta sola. Per questo, una modifica che
salvi arriva anche negli altri progetti la prossima volta che li carichi.

Se il tuo database è su una chiavetta USB o su un server, salva le modifiche prima di uscire. Se al prossimo avvio QMapShack
non riesce ad accedervi, le modifiche non salvate ai suoi progetti vanno perse.

```{index} single: Eliminare; che cosa succede
```

## Chiudere ed eliminare

Quando chiudi un progetto, lo togli solo dallo spazio di lavoro. Nel file o nel database rimane. Se ci sono modifiche non
salvate, QMapShack chiede prima se vuoi salvarle.

Quando elimini una traccia, l'effetto dipende da dove la elimini:

| Dove elimini la traccia | Che cosa succede |
|---|---|
| Nello spazio di lavoro, in un progetto caricato da un file | La traccia viene tolta dal file la prossima volta che salvi il progetto. |
| Nello spazio di lavoro, in un progetto caricato da un database | La traccia scompare solo dallo spazio di lavoro. Il database conserva l'ultima versione che hai salvato. |
| Nel riquadro **Database** | La traccia viene tolta da questo progetto. Se non è in nessun altro, passa nella cartella **Oggetti smarriti**. |

Per recuperare una traccia, carica **Oggetti smarriti** nello spazio di lavoro. Copia la traccia in un progetto dello stesso
database e salva quel progetto. Una traccia scompare per sempre solo quando la elimini anche da **Oggetti smarriti**.

Lo stesso vale per waypoint, itinerari e aree.

## Pagine correlate

- [Caricare un file GPX](quickstart-load-file.md)
- [Salvare il lavoro](quickstart-save.md)
- [Database](quickstart-database.md)

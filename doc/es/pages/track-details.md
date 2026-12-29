# Detalles del track

Los detalles muestran un track de muchas formas a la vez: gráficos, un mapa pequeño, un resumen y una tabla de todos los puntos. Esta página explica qué hace cada parte y dónde se guarda cada ajuste. También te dice qué cambios afectan a un solo track y cuáles a todos.

Imágenes: *Datenquelle: BEV – Bundesamt für Eich- und Vermessungswesen, CC BY 4.0*; *Datenquelle: Land Tirol -
data.tirol.gv.at, CC BY 4.0*.

```{index} single: Track; detalles
```

## Abrir los detalles del track

1. Haz clic con el botón derecho en un track del panel **Espacio de trabajo** y haz clic en **Editar...**.
2. Los detalles del track se abren en una pestaña nueva junto al mapa.

```{image} ../images/track-details/track-details-dialog.png
:width: 100%
```

La barra de arriba contiene el nombre del track y dos grupos de controles:

- Los botones&nbsp;[1]{.qms-num} modifican el track: **Estilo**, **Actividad**, **Energía**, **Historial** y **Filtros**.
- Los controles del escenario&nbsp;[2]{.qms-num} cambian la disposición: qué partes ves debajo y dónde. Un
    escenario es una disposición guardada.

El botón del lápiz pone el track en solo lectura o lo vuelve editable, y el botón **?** abre esta página.

Debajo de los botones está el panel de valores&nbsp;[3]{.qms-num}, una línea con los valores en la posición del ratón. Después vienen los gráficos&nbsp;[4]{.qms-num}, el mapa&nbsp;[5]{.qms-num}, el
resumen&nbsp;[6]{.qms-num}, el comentario&nbsp;[7]{.qms-num} y las tablas&nbsp;[8]{.qms-num}&nbsp;[9]{.qms-num}&nbsp;[10]{.qms-num}.

## Dónde se guarda un ajuste

Antes de cambiar algo, pregúntate: ¿debe verse igual en todos los tracks o solo en este? Un ajuste se guarda en uno de
tres lugares, o no se guarda.

````{container} qms-places
```{admonition} Escenario: la disposición
:class: qms-place qms-scenario

Todos los tracks que usan el mismo escenario comparten estos ajustes.

- Qué partes se muestran, dónde y de qué tamaño
- Cada gráfico: valores, lado del eje, colores de línea, distancia o tiempo, relleno o líneas, actividades
- Límites de los gráficos
- Columnas de la tabla de puntos
- Etiquetas en los gráficos, como los nombres de los waypoints
- Panel de valores visible u oculto
```

```{admonition} El track: sus propios datos
:class: qms-place qms-track

Estos datos se guardan con el track y van adonde vaya el track.

- El escenario con el que se abre
- Nombre, comentario, descripción, enlaces
- Color del track y según qué valor se colorea la línea
- Anchura de la línea, flechas y límites del degradado con **Este track**
- Límites de los gráficos con **Solo este track**
- Actividad de cada punto y si está oculto
- Consumo de energía e historial
```

```{admonition} Ajustes: todos los tracks
:class: qms-place qms-settings

Estos ajustes tienen un solo valor para todos los tracks de este ordenador.

- Anchura de la línea, flechas y límites del degradado con **Todos los tracks**
- Colores de las actividades
- Los últimos valores introducidos en la mayoría de los filtros
- Bases de datos de superficies y detalles de superficie
- Los últimos valores introducidos para el consumo de energía
- La carpeta de los archivos de escenario
```

```{admonition} No se guarda: solo mientras la pestaña está abierta
:class: qms-place qms-none

Estos ajustes vuelven a su estado inicial cada vez que abres la pestaña.

- Zoom del mapa pequeño y de los gráficos
- Qué puntos muestra la tabla (al principio **Visibles**)
- Si la ventana de filtros está abierta
- Las columnas del panel de valores: dependen de los datos del track y del ancho de la ventana
```
````

## Trabajar con escenarios

Un escenario no es parte del track. Una caminata, una salida en bici y un día de esquí pueden necesitar gráficos distintos. Crea un escenario para cada uno y cambia entre ellos con la lista de escenarios&nbsp;[2]{.qms-num} de arriba a la derecha. Cada track recuerda el último escenario que usó, en cuanto guardas su proyecto.

1. Haz clic en **Escenario → Organizar...** para mover partes, cambiar su tamaño, añadirlas o quitarlas, o para cambiar un gráfico. Un `*` tras el nombre del escenario indica cambios sin guardar.
2. Haz clic en **Escenario → Guardar** para guardar el cambio en el escenario. Todos los tracks que usan este escenario muestran el cambio.
3. O haz clic en **Escenario → Guardar como...** para guardar el cambio como escenario nuevo. El anterior queda como estaba.

Con **Renombrar...** y **Borrar...** gestionas tus propios escenarios. También puedes modificar **Estándar**, el escenario que trae QMapShack; **Restablecer...** recupera su disposición original.

Para establecer un escenario para varios tracks, selecciónalos en el panel **Espacio de trabajo**. Después haz clic con el botón derecho en la selección y elige el escenario en **Establecer escenario**.

## Las partes

| Parte | Qué muestra | Se guarda en |
|---|---|---|
| **Panel de valores**&nbsp;[3]{.qms-num} | Los valores en la posición del ratón y los de un tramo seleccionado (**Rango**) | [Escenario]{.qms-tag .qms-scenario}: visible u oculto |
| **Gráficos**&nbsp;[4]{.qms-num} | Uno o más valores a lo largo de la distancia o del tiempo | [Escenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} para límites con **Solo este track** |
| **Mapa**&nbsp;[5]{.qms-num} | Un mapa pequeño del track, dibujado con los mapas de tu vista de mapa | [No se guarda]{.qms-tag .qms-none} |
| **Resumen**&nbsp;[6]{.qms-num} | Longitud, subida y bajada, tiempos, velocidades, inicio y fin | Calculado a partir del track |
| **Comentario**&nbsp;[7]{.qms-num} | La descripción, el comentario y los enlaces del track | [Track]{.qms-tag .qms-track} |
| **Resumen y comentario** | Los dos anteriores en una sola parte | Calculado a partir del track, [Track]{.qms-tag .qms-track} |
| **Puntos del track**&nbsp;[8]{.qms-num} | La tabla de puntos, con una fila por cada punto del track | Columnas: [Escenario]{.qms-tag .qms-scenario}; puntos: [No se guarda]{.qms-tag .qms-none} |
| **Actividades**&nbsp;[9]{.qms-num} | Una fila por actividad, en cuanto el track tiene más de una | [Track]{.qms-tag .qms-track}, los colores en [Ajustes]{.qms-tag .qms-settings} |
| **Superficie** | La superficie a lo largo del track, de bases de datos de superficies | [Ajustes]{.qms-tag .qms-settings} |
| **Información de puntos del track**&nbsp;[10]{.qms-num} | Waypoints cercanos al track y tus notas sobre puntos del track | Notas: [Track]{.qms-tag .qms-track}; waypoints: en el proyecto |

## Trabajar con los gráficos

- **Ver valores:** deja el ratón quieto sobre un gráfico. Ves todos los valores de ese punto, con la fecha y la hora.
- **Zoom:** gira la rueda del ratón, y arrastra el gráfico para moverlo. Para volver a verlo todo, haz clic con el botón
    derecho en el gráfico y luego en **Restablecer zoom**. La rueda también hace zoom en el mapa pequeño&nbsp;[5]{.qms-num}.
- **Seleccionar un tramo:** haz clic en su inicio y después en su final. Una pequeña barra de herramientas muestra qué
    puedes hacer con el tramo. Haz clic otra vez en el gráfico para quitar la selección. Mientras hay un tramo
    seleccionado, la mayoría de los botones y la lista de escenarios están desactivados.
- **Cambiar un gráfico:** haz clic con el botón derecho en él y luego en **Gráfico...**.
- **Fijar límites:** haz clic con el botón derecho en el gráfico y luego en **Límites...**. Un límite vale para todos los
    gráficos que muestran el mismo valor.

## Los botones

Los botones modifican el track, no la disposición.

| Botón | Qué hace | Se guarda en |
|---|---|---|
| **Estilo** | Color del track, según qué valor se colorea la línea, límites del degradado, anchura de la línea y flechas | [Track]{.qms-tag .qms-track}, [Ajustes]{.qms-tag .qms-settings} con **Todos los tracks** |
| **Actividad** | Fija la actividad de todo el track | [Track]{.qms-tag .qms-track} |
| **Energía** | Consumo de energía en bici, a partir del peso, el viento, el suelo y más; necesita tiempos y altitudes | [Track]{.qms-tag .qms-track} |
| **Historial** | Muestra los cambios en los puntos, la actividad y los textos; selecciona uno para volver a él | [Track]{.qms-tag .qms-track} |
| **Filtros** | Cambia los puntos: suavizar, reducir, añadir altitudes, dividir y más | [Track]{.qms-tag .qms-track}; la mayoría de los valores que introduces: [Ajustes]{.qms-tag .qms-settings} |

En un track de solo lectura, **Estilo**, **Actividad**, **Energía** y **Filtros** están desactivados. Tampoco puedes cambiar el nombre, los textos ni los puntos. Sí puedes cambiar de escenario, fijar límites y volver atrás en el **Historial**.

## Notas y errores frecuentes

```{warning}
Un archivo GPX no lo conserva todo. Pierde el escenario, los límites, los valores de energía y todo el estilo salvo el color del track. Muestra la lista de tus cambios, pero no puedes volver a ellos después de cargar el archivo de nuevo. Para conservarlo todo, guarda el proyecto como `.qms` o en una base de datos.
```

- Si cierras la pestaña con cambios del escenario sin guardar, QMapShack pregunta si quieres guardarlos. Si sales de QMapShack, borras el track o cierras su proyecto, los cambios se pierden sin previo aviso.
- Si vuelves atrás en el **Historial** y después cambias el track, se pierden las entradas posteriores.
- Si se ha borrado el escenario de un track, el track se abre con **Estándar**. Si renombras un escenario, sus tracks lo siguen usando.
- Un track en un dispositivo GPS no recuerda su escenario.
- Los archivos de escenario están en la subcarpeta `Scenarios` de tu [carpeta principal](quickstart-main-window.md#configurar-la-carpeta-principal). Sin carpeta principal, QMapShack te pide una carpeta la primera vez que guardas un escenario. Para usar tus disposiciones en otro ordenador, copia allí los archivos y reinicia QMapShack.
- En Linux, los ajustes de QMapShack están en `~/.config/QLandkarte/QMapShack.conf`; en Windows, en el Registro de
    Windows.

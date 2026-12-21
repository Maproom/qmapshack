# Detalles del track

Los detalles del track muestran un track de muchas formas: gráficos, un mapa pequeño, un resumen y una tabla de todos los puntos. Esta página explica qué hace cada parte y dónde se guarda cada ajuste. También te dice qué cambios afectan a un solo track y cuáles a todos.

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

La barra de arriba contiene el nombre del track y los botones **Estilo**, **Actividad**, **Energía**, **Historial** y
**Filtros**, enmarcados en azul. Cambian el track. Con los controles del marco amarillo eliges el escenario: la
disposición de todo lo que hay debajo. El botón del lápiz pone el track en solo lectura o lo vuelve editable, y el botón
**?** abre esta página.

Debajo de los botones está el panel de valores. Después vienen los gráficos, el mapa, el resumen, el comentario y las
tablas.

## Dónde se guarda un ajuste

Antes de cambiar algo, pregúntate: ¿debe verse igual en todos los tracks o solo en este? Cada ajuste está en uno de
cuatro lugares.

````{container} qms-places
```{admonition} Escenario: la disposición
:class: qms-place qms-scenario

Todos los tracks que usan el mismo escenario comparten estos ajustes.

- Qué partes se muestran, dónde y de qué tamaño
- Cada gráfico: valores, lado del eje, colores de línea, distancia o tiempo, relleno o líneas, actividades
- Límites de los gráficos
- Columnas de la tabla de puntos
- Nombres de los waypoints en los gráficos
- Panel de valores visible u oculto
```

```{admonition} El track: sus propios datos
:class: qms-place qms-track

Estos datos se guardan con el track y van adonde vaya el track.

- El escenario con el que se abre
- Nombre, comentario, descripción, enlaces
- Color del track y qué colorea la línea
- Grosor de línea, flechas y límites del degradado con **Este track**
- Límites de los gráficos con **Solo este track**
- Actividad de cada punto y si está oculto
- Consumo de energía e historial
```

```{admonition} Ajustes: todos los tracks
:class: qms-place qms-settings

Estos ajustes tienen un solo valor para todos los tracks de este ordenador.

- Grosor de línea, flechas y límites del degradado con **Todos los tracks**
- Colores de las actividades
- Los últimos valores introducidos en cada filtro
- Bases de datos de superficie y detalles de superficie
- Valores por defecto del consumo de energía
- La carpeta de los archivos de escenario
```

```{admonition} No se guarda: solo por ahora
:class: qms-place qms-none

Esto empieza de nuevo cada vez que se abre la pestaña.

- Zoom del mapa pequeño
- Qué puntos muestra la tabla (al principio **Visibles**)
- Si la ventana de filtros está abierta
- Las columnas del panel de valores: siguen los datos del track y el ancho de la ventana
```
````

## Trabajar con escenarios

Un escenario es una disposición guardada, no parte del track. Una caminata, una salida en bici y un día de esquí pueden necesitar gráficos distintos. Crea un escenario para cada uno y cambia entre ellos con la lista de escenarios de arriba a la derecha. Cada track recuerda el último escenario que usó.

1. Haz clic en **Escenario → Organizar...** para mover, redimensionar, añadir o quitar partes, o para cambiar un gráfico. Un `*` tras el nombre del escenario indica cambios sin guardar.
2. Haz clic en **Escenario → Guardar** para guardar el cambio en el escenario. Todos los tracks que usan este escenario muestran el cambio.
3. O haz clic en **Escenario → Guardar como...** para guardar el cambio como escenario nuevo. El anterior queda como estaba.

Con **Renombrar...** y **Borrar...** gestionas tus propios escenarios. También puedes cambiar el escenario incluido **Estándar**; **Restablecer...** recupera su disposición original.

Para establecer un escenario para varios tracks, selecciónalos en el panel **Espacio de trabajo**. Después haz clic con el botón derecho en la selección y elige el escenario en **Establecer escenario**.

## Las partes

| Parte | Qué muestra | Se guarda en |
|---|---|---|
| Panel de valores | Los valores en la posición del ratón y los de un tramo seleccionado | [Escenario]{.qms-tag .qms-scenario}: visible u oculto |
| Gráficos | Uno o más valores a lo largo de la distancia o del tiempo | [Escenario]{.qms-tag .qms-scenario}, [Track]{.qms-tag .qms-track} para límites con **Solo este track** |
| Mapa | Un mapa pequeño del track, dibujado con los mapas de tu vista de mapa | [No se guarda]{.qms-tag .qms-none} |
| Resumen | Longitud, subida y bajada, tiempos, velocidades, inicio y fin | Calculado a partir del track |
| Comentario | La descripción, el comentario y los enlaces del track | [Track]{.qms-tag .qms-track} |
| Resumen y comentario | Resumen y comentario en una sola parte | Calculado a partir del track, [Track]{.qms-tag .qms-track} |
| Actividades | Una fila por actividad, en cuanto el track tiene más de una | [Track]{.qms-tag .qms-track}, los colores en [Ajustes]{.qms-tag .qms-settings} |
| Superficie | La superficie a lo largo del track, de bases de datos de superficie | [Ajustes]{.qms-tag .qms-settings} |
| Información de puntos del track | Waypoints y otra información a lo largo del track | [Track]{.qms-tag .qms-track} |
| Puntos del track | Una fila por cada punto del track | Columnas: [Escenario]{.qms-tag .qms-scenario}; puntos: [No se guarda]{.qms-tag .qms-none} |

Deja el ratón quieto sobre un gráfico para ver todos los valores de ese punto y del tramo seleccionado, con la fecha y la hora. Haz clic con el botón derecho en un gráfico y luego en **Gráfico...** para cambiarlo, o en **Límites...** para fijar sus límites. La rueda del ratón hace zoom en el mapa pequeño con los mismos pasos que la vista de mapa.

## Los botones

Los botones cambian el track, no la disposición.

| Botón | Qué hace | Se guarda en |
|---|---|---|
| **Estilo** | Color del track, qué colorea la línea, límites del degradado, grosor de línea y flechas | [Track]{.qms-tag .qms-track}, [Ajustes]{.qms-tag .qms-settings} con **Todos los tracks** |
| **Actividad** | Fija la actividad de todo el track | [Track]{.qms-tag .qms-track} |
| **Energía** | Consumo de energía en bici, a partir del peso, el viento, el terreno y más | [Track]{.qms-tag .qms-track} |
| **Historial** | Lista cada cambio; selecciona uno para volver a él | [Track]{.qms-tag .qms-track} |
| **Filtros** | Cambia los puntos: suavizar, reducir, añadir altitudes, dividir y más | [Track]{.qms-tag .qms-track}, tus valores introducidos en [Ajustes]{.qms-tag .qms-settings} |

En un track de solo lectura, **Estilo**, **Actividad**, **Energía** y **Filtros** están desactivados. Pero sí puedes cambiar el escenario. En los menús de los gráficos y de la tabla de puntos también está desactivado todo lo que cambia el track.

## Notas y errores frecuentes

```{warning}
De los valores de esta página, un archivo GPX guarda solo el color del track, y la actividad de cada punto y si está oculto. Para guardar el escenario, el estilo, los límites, los valores de energía y el historial, guarda el proyecto como `.qms` o en una base de datos.
```

- Si cierras la pestaña con cambios del escenario sin guardar, QMapShack pregunta si quieres guardarlos. Si sales de QMapShack, los cambios se pierden sin preguntar.
- Si se ha borrado el escenario de un track, el track se abre con **Estándar**. Un escenario renombrado conserva sus tracks.
- Un track en un dispositivo GPS no recuerda su escenario.
- Los archivos de escenario están en la subcarpeta `Scenarios` de tu [carpeta principal](quickstart-main-window.md#configurar-la-carpeta-principal). Sin carpeta principal, QMapShack te pide una carpeta la primera vez que guardas un escenario. Copia los archivos para usar tus disposiciones en otro ordenador.
- Los ajustes de QMapShack están en `~/.config/QLandkarte/QMapShack.conf` en Linux y en el registro en Windows.

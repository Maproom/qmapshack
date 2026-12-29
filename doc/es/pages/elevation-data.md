# Los datos de altitud son números, no una imagen

Un mapa es una imagen. Los datos de altitud son una cuadrícula de números: cada número es la altitud de un lugar. Esa
cuadrícula también se llama *DEM*, modelo digital del terreno.

```{image} ../images/elevation-data/elevation-data-grid.svg
:width: 100%
```

QMapShack puede leer estos números y también puede mostrar con ellos el terreno en el mapa.

```{index} single: DEM; sin sombreado
```

## Leer las altitudes

En cuanto un DEM está activo, QMapShack conoce la altitud de todos los lugares que abarca. El mapa se ve igual que antes, pero
QMapShack usa los números:

- La barra de estado muestra la altitud y la pendiente bajo el puntero del ratón.
- Cuando dibujas un track, sus puntos reciben la altitud del DEM, salvo que el enrutador ya la haya proporcionado. Ves el
    ascenso y el descenso mientras dibujas.

Paso a paso: [Activar el DEM](quickstart-dem.md#activar-el-dem) y [Altitudes del
DEM](quickstart-draw-track.md#altitudes-del-dem).

```{index} single: DEM; colores en el mapa
```

## Mostrar el terreno

QMapShack también puede dibujar el terreno sobre el mapa. Esta función está desactivada hasta que la actives en la
configuración del DEM:

- **Sombreado** añade luces y sombras. Las montañas y los valles resaltan.
- **Pendiente** colorea el terreno empinado, de verde a rojo. Lo más empinado es rojo.
- **Colorear altitud** colorea el mapa según la altitud, de azul a rojo. Indica primero la altitud más baja y la más alta. Todo
    lo que queda fuera se ve gris.

Paso a paso, para el sombreado: [Sombrear el terreno](quickstart-dem.md#sombrear-el-terreno).

```{index} single: DEM; varios
```

## Usar varios DEM

Supongamos que tienes dos DEM. El de los Alpes contiene una altitud cada 5 metros; el de Europa, solo cada 90 metros. ¿Cuál usa
QMapShack?

Para encontrar la altitud de un lugar, QMapShack recorre la lista de DEM de arriba abajo. Usa el primer DEM activo que tiene
datos de ese lugar.

```{image} ../images/elevation-data/elevation-data-order.svg
:width: 100%
```

Por eso conviene arrastrar el DEM más fino al principio de la lista. Si el DEM de Europa fuera el primero, QMapShack usaría
siempre ese, también en los Alpes.

Lo mismo vale para mostrar el terreno: donde se superponen varios DEM dibujados, ves el primero de la lista. Cada DEM tiene
su propia configuración, así que activa el sombreado en cada uno.

Con los mapas es al revés. Los mapas [forman una pila](map-stack.md): el último está encima.

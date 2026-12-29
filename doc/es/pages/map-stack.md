# El mapa es una pila de hojas

Imagina mapas de papel sobre una mesa. Pones el primero y, encima, el siguiente. Cada mapa nuevo va encima de la pila, y tú
la miras desde arriba.

La lista del panel **Mapas** te dice en qué orden se han puesto los mapas. Cada mapa nuevo se añade al final de la lista.

```{image} ../images/map-stack/map-stack-sheets.svg
:width: 100%
```

Por eso la lista y la pila van en sentidos opuestos. El primer mapa de la lista está abajo del todo en la pila. El último
está encima, y es el que ves. Donde no muestra nada, ves el mapa que está debajo.

Solo los mapas activos forman parte de la pila. Un mapa nuevo no está activo al principio. Cuando lo activas, conserva su
lugar en la lista.

```{index} single: Mapa; tapado por otro mapa
```

## Ver otro mapa

¿Quieres ver el mapa de carreteras en lugar del mapa de senderismo? Arrastra el mapa de carreteras al final de la lista. Así
queda encima de la pila. O desactiva el mapa de senderismo, y así lo quitas de la pila.

Paso a paso: [Superponer mapas](quickstart-maps.md#superponer-mapas) y [Activar un
mapa](quickstart-maps.md#activar-un-mapa).

¿Quieres ver los dos? Haz transparente el mapa de senderismo. Entonces se ve el mapa de carreteras a través de él.

Paso a paso: [Hacer un mapa transparente](quickstart-maps.md#hacer-un-mapa-transparente).

```{index} single: Mapa; combinar varios
```

## Cambiar de mapa con el zoom

Un mapa de senderismo muestra muchos detalles. Cuando lo alejas mucho, cuesta leerlo. Elige hasta dónde puedes
alejarlo antes de que desaparezca. Así QMapShack cambia de mapa por ti:

- Si acercas el mapa, ves el mapa de senderismo.
- Si lo alejas, el mapa de senderismo desaparece. Ves el mapa de carreteras que está debajo.

Paso a paso: [Limitar un mapa a un rango de zoom](quickstart-zoom-pan.md#limitar-un-mapa-a-un-rango-de-zoom).

```{index} single: Mapa; orden de dibujo
```

## Tus tracks siempre están encima

Tus tracks, waypoints, rutas y áreas están por encima de todos los mapas. Ningún mapa puede taparlos.

Si usas el sombreado, este queda entre los mapas y tus tracks. Si oscurece demasiado el mapa, baja la
opacidad del sombreado.

Paso a paso: [Sombrear el terreno](quickstart-dem.md#sombrear-el-terreno).

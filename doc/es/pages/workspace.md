# El espacio de trabajo es tu escritorio

Imagina que el espacio de trabajo es tu escritorio y que los archivos y las bases de datos son el armario de al lado. Sacas
un proyecto del armario, trabajas con él en tu escritorio y lo devuelves a su sitio cuando terminas.

```{image} ../images/workspace/workspace-desk.svg
:width: 100%
```

```{index} single: Espacio de trabajo; cómo funciona
```

```{index} single: Proyecto; cargar y guardar
```

## Cargar y guardar

Un *proyecto* es un conjunto de tracks, waypoints, rutas y áreas. Cuando lo cargas, QMapShack pone una copia en el panel
**Espacio de trabajo**. Esa copia es lo que ves en el mapa y lo que modificas. El original, en el archivo o en la base de
datos, no cambia hasta que guardas el proyecto.

Mientras un proyecto tiene cambios sin guardar, su fila en el panel **Espacio de trabajo** muestra un botón de guardar.

QMapShack no puede escribir todos los formatos que puede leer. Si modificas una grabación `.fit`, por ejemplo, tienes que
guardarla como archivo nuevo en otro formato, como `.gpx`.

```{index} single: Cambios sin guardar
```

## Salir sin guardar

Puedes salir de QMapShack en cualquier momento. La próxima vez que lo inicies, tus proyectos estarán de nuevo en el espacio
de trabajo, incluidos los cambios sin guardar.

Eso sí, esos cambios solo están en el espacio de trabajo. Para que lleguen a tu archivo o base de datos, tienes que guardar
el proyecto. QMapShack no te lo recuerda al salir.

Si prefieres no estar pendiente de guardar, haz clic con el botón derecho en el proyecto y luego en **Guardado Automático**.
A partir de ese momento, QMapShack guarda enseguida cada cambio de ese proyecto.

```{index} single: Base de datos; o archivo
```

## Elegir entre un archivo y una base de datos

Un archivo contiene un solo proyecto. Es la mejor opción para una excursión que quieras compartir con otras personas.

Una base de datos contiene todos los proyectos que quieras, ordenados en carpetas. Úsala para tu propia colección.

Incluso puedes tener el mismo track en varios proyectos. La base de datos lo guarda una sola vez. Por eso, un cambio
guardado llega también a los demás proyectos la próxima vez que los cargues.

Si tu base de datos está en una memoria USB o en un servidor, guarda los cambios antes de salir. Si QMapShack no puede
acceder a ella en el próximo inicio, se pierden los cambios sin guardar de sus proyectos.

```{index} single: Borrar; qué ocurre
```

## Cerrar y borrar

Al cerrar un proyecto, solo lo quitas del espacio de trabajo. El proyecto sigue en tu archivo o base de datos. Si hay
cambios sin guardar, QMapShack pregunta antes si quieres guardarlos.

Lo que ocurre al borrar un track depende de dónde lo borres:

| Dónde borras el track | Qué ocurre |
|---|---|
| En el espacio de trabajo, en un proyecto cargado desde un archivo | El track se quita del archivo la próxima vez que guardes el proyecto. |
| En el espacio de trabajo, en un proyecto cargado desde una base de datos | El track solo desaparece del espacio de trabajo. La base de datos conserva la última versión que guardaste. |
| En el panel **Bases de datos** | El track se quita de ese proyecto. Si no está en ningún otro, pasa a la **Papelera**. |

Para recuperar un track, carga la **Papelera** en el espacio de trabajo. Copia el track a un proyecto de la misma base de
datos y guarda ese proyecto. Un track solo desaparece para siempre si lo borras también de la **Papelera**.

Lo mismo vale para waypoints, rutas y áreas.

## Páginas relacionadas

- [Cargar un archivo GPX](quickstart-load-file.md)
- [Guardar tu trabajo](quickstart-save.md)
- [Bases de datos](quickstart-database.md)

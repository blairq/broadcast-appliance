# Los oficios: la herramienta central de cada versión

Cada versión tiene una herramienta que es su oficio: el torneo de quien transmite deportes, el cancionero de una iglesia, la agenda de una conferencia. Todas usan el mismo motor (`src/app/oficio/`), así que guardar, deshacer, publicar en la página del evento, escribir los gráficos y ofrecérselo al asistente se hace una sola vez.

| Versión | Tipo | Qué lleva |
|---|---|---|
| deportes | `torneo` | equipos, grupos, tablas, llave (a uno o dos partidos, y cómo se ve: `arbol`), partido en juego, horarios |
| maestros | `clase` | plan de la clase, consignas, tareas, a quién preguntarle |
| reuniones | `acuerdos` | temas, decisiones, tareas |
| iglesias | `cancionero` | los cantos de la instalación y el orden de hoy |
| asambleas | `acreditacion` | padrón, poderes, quórum por persona o coeficiente |
| conferencias | `agenda` | charlas, quién habla y cuánto le queda |
| creadores | `programa` | temas, momentos marcados, meta |
| senaletica | `cartelera` | listas, precios, turnos, horarios |
| actos | `nombres` | el llamado de cada persona |

El concejo (`gobierno`) no tiene un tipo acá: su sesión vive en `src/app/asamblea/`.

## Cómo es un tipo

Un documento JSON y funciones puras, sin Qt (`Oficio.hpp`). Un archivo por tipo y una prueba por tipo.

| Función | Qué hace |
|---|---|
| `vacio()` | el documento de un evento nuevo. Lo que le falte a un archivo viejo sale de acá |
| `aplicar(d, accion, a, m)` | cambia `d`, o devuelve el error para mostrar. Si falla, `d` queda como estaba |
| `vista(d, m)` | lo que se muestra, ya calculado. Lo que cuelga de `privado` es del operador; **todo lo demás sale en la página del evento** |
| `rotulos(vista)` | qué cambia en la imagen: `{grafico, valores}`, `{ocultar: grafico}`, `{prompter: texto, titulo}`, `{escena: nombre}` |
| `acciones()` | `{accion: "qué hace y qué campos lleva"}`, para el asistente |
| `compartido` | la clave que comparten todos los eventos de la instalación (la biblioteca de cantos), o `""` |
| `archivo(d, cual, m)` | opcional: `{nombre, texto}` para guardar en la carpeta del evento |
| `paraAfuera(vista)` | opcional: la vista para el asistente y los teléfonos, sin lo que solo se ve en la ventana |
| `noVuelve(ahora, antes, m)` | opcional: por qué «deshacer» no puede volver hasta ahí (una votación secreta), o `""` |
| `dice(accion, a, antes, despues)` | opcional: qué se hizo, para «Deshacer: …». Sin esto se nombra solo lo que cambió |
| `teclas()` | opcional: `[{accion, nombre, datos?, id?}]`, lo que se puede hacer con una tecla aunque el programa esté atrás |

`Momento` trae la hora, el día, desde cuándo se graba y se transmite, qué archivo se graba, un número para sortear y la medianoche de un día en el huso del evento. Ningún tipo mira el reloj por su cuenta.

- `rotulos` devuelve siempre el estado completo, no el cambio: el programa manda solo lo que es distinto de lo último.
- Un gráfico se escribe en todas las escenas que lo tienen, así ya está bien cuando la escena sale. Con `soloAlAire: true` se escribe solo en la que se ve (un zócalo que otra escena usa para otra cosa), con `fuente` solo en esa fuente, y con `avisar: true` la ventana dice si no está.
- La vista se vuelve a calcular cada segundo. La parte pública no lleva segundos: lleva a qué hora empezó o termina algo (`empezoMs`, `hastaMs`), y la página cuenta.
- En `rotulos`, `{vaciar: grafico}` borra lo escrito sin ocultarlo, y `{escena, para}` vuelve a pedir la misma escena cuando cambia `para` (otra persona).
- «Deshacer» es común (`Mesa`): ningún tipo lo escribe. Tampoco «ver». Saca un solo paso y deja lo que se hizo después (`Vuelta.hpp`); con `{paso: id}`, uno de los de `privado.pasos` (`[{id, accion, que, ms}]`). Una acción con `sinDeshacer: true` no cuenta como paso; con `sinVuelta: true` olvida los pasos, y lo hecho ya no se deshace. Se guardan en `Config/oficio-pasos.json` durante 12 horas.
- La tecla de fábrica de una acción va en `Config/atajos.json` de cada plantilla, como `oficio_<id o accion>`. Al apretarla con otro programa adelante, un aviso chico dice qué hizo.
- Lo que se graba puede quedar en pedazos (`comun/Tramos.hpp`): el segundo de un momento se cuenta desde el primero, y `Cortador` los une al separar un video.
- Un texto que ve el operador pasa por `traducir("oficio", …)`; uno que ve el público, por `traducirEvento`.
- Una lista de JSON con un solo renglón se escribe `json({{…}})` o con `push_back`: `insert(pos, {{…}})` mete los campos sueltos.

## Un tipo nuevo

1. `src/app/oficio/<Tipo>.cpp`, y su línea en `Oficio.hpp`, en `oficios()` y en `ba_app_oficio` (`src/app/CMakeLists.txt`).
2. `src/app/tests/test_oficio_<tipo>.cpp` con `OficioPrueba.hpp`: una sesión de verdad, escrita como la viviría quien lo usa.
3. `test_oficio.cpp` lo prueba solo con datos raros: toda acción de `acciones()` tiene que existir y ninguna puede romper nada.

## Lo que conecta el programa (`ui/OficioViewModel`)

`Studio.oficio` en la ventana: `tipo`, `vista`, `puedeDeshacer`, `aviso`, `hacer(accion, datos)` (devuelve `""` o el error), `deshacer()`, `guardarArchivo(cual)` y la señal `cambio()`. En C++, además, `aplicar(accion, datos)`, `datos()`, `vistaJson()`, `cambioDatos(accion)` y `ponerExterno(tipo, leer)`, para un tipo que vive en otro módulo.

| Dónde | Qué |
|---|---|
| `Config/oficio.json` | los documentos del evento, por tipo |
| `Config/oficio-equipo.json`, en la raíz | lo compartido por todos los eventos |
| `estado.oficio` de la página del evento | `{tipo, v, datos}`, apenas cambia la parte pública; `null` si no se cargó nada |
| `control/<página>/permisos.json` de la versión | qué acciones puede hacer el teléfono que abre esa página, qué datos le llegan (`recibe`, opcional: `{herramienta: ["vista.privado.charlas.*.titulo"]}`), qué se le dice al operador al habilitarlo (`dice`) y cuándo vence (`vence`). Sin el archivo bien escrito, no se empareja |
| herramienta MCP `oficio` | las mismas acciones, y `ver` |

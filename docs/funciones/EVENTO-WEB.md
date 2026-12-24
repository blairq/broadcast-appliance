# La página web del evento en vivo

Cada evento tiene su sitio: lo que ve el público en la dirección del evento mientras
pasa. La raíz de la dirección pública (p. ej. `https://entrevista-pepito.a.pinggy.link/`)
muestra la página de la **sección** (bloque del guion) que se está tratando, y cambia
sola cuando el guion avanza. Arriba va una franja «en vivo» (qué pasa ahora, qué sigue,
cuánto lleva). Los invitados a la sala entran por `/invitados/` (los enlaces viejos
`/#room=…` se redirigen solos).

## La página se arma sola con los datos de la app

Las páginas no traen datos del evento escritos: todo lo pone `/evento/_/vivo.js` con lo
que publica la app en `/api/v1/evento`. Nombre, bajada, fecha y hora, huso, secciones,
programa (con hora prevista y estimada), anterior/siguiente, números, marquesina, quién
habla, aviso, dónde verlo y gente conectada. Si cambia el guion, la página muestra lo
nuevo sin regenerar nada. Una sección recién agregada (todavía sin su archivo en el
disco) la sirve la sala desde la plantilla.

Las plantillas son del sistema: `assets/web/evento/plantilla/` (portada, seccion,
cierre, estilo.css), en el programa como `Web/evento/plantilla`. El generador solo llena
`{{titulo}}`, `{{evento}}`, `{{descripcion}}`, `{{seccion}}` (el id, en la página de cada
sección), `{{color}}` y `{{fondo}}`. Al abrir y al guardar un evento, las páginas que nadie
editó toman la plantilla de ahora; las editadas no se tocan.

Lo que se publica además del guion:

- **Aviso** del operador («Arrancamos en 5 minutos», nivel info o urgente): Guion →
  Página web → «En el momento», o `evento_web {"accion": "aviso", "texto", "nivel"}`. Es del
  momento: no se guarda en el evento.
- **Quién habla**, si el cue que corre es de orador.
- **Horario estimado**: en vivo, lo que falta de la sección actual más lo previsto de las
  que siguen, desde ahora. Si se va atrasado, se corre.
- **Gente conectada**: `enLaSala` (invitados adentro e integrantes conectados desde el
  navegador) y `mirando` (navegadores con la página abierta en los últimos 15 s). El bloque
  «Ahora mismo» se ve solo si hay alguien.
- **Participar** (opcional, `sitio.json` → `participacion`): el enlace a `/publico/` con su
  clave y si hay una votación abierta.

`/api/v1/evento` tiene caché: la sala arma la respuesta como mucho una vez por segundo
(ajuste `evento.cacheMs`) y la reparte igual a todos. Así cientos de navegadores no
consultan cada uno la sala, las conexiones y la urna. Un dato nuevo de la app la invalida
al instante.

## Dónde vive

En la carpeta del evento, así que es parte del evento y queda en el historial
(`src/app/evento/EventoWeb.hpp`):

```
<evento>/Web/
  sitio.json             título, bajada, color, fondo, subdominio, barra, direccion_al_iniciar
  estilo.css             el estilo de la plantilla
  portada.html           antes de empezar
  seccion-<bloque>.html  una por bloque del guion
  cierre.html            cuando terminó
  (imágenes, logos, otros .html: lo que se quiera)
```

- **Se genera sola** una plantilla básica al crear el evento, y al guardar el guion se crean
  las páginas de las secciones nuevas. Nunca se pisa lo editado (salvo «Rehacer todo»).
- **La personaliza el asistente** (`evento_web`) o se edita a mano. La plantilla es la base
  y el ejemplo de la estructura (programa con enlaces, anterior/siguiente, datos en vivo).

## El diseño

Estilo «dark editorial» (fondo casi negro, bordes de 1px, tipografía grande, un solo acento,
mono para fechas y metadatos), sin dependencias de afuera: anda aunque la sala no tenga
internet. El sistema vive en el programa (`assets/web/evento/sitio.css`, servido en
`/evento/_/sitio.css`), así que mejorarlo mejora todos los eventos. La cara de cada evento
(acento, fondo, letra, logo) es su **tema** (`Eventos/<x>/tema.json`, `evento_apariencia`; ver
docs/planes/PLAN-TEMA-EVENTO.md), que vale para todas las páginas web y llega por
`/comun/tema.css` (entre `sitio.css` y `estilo.css`) y `/comun/tema.js` (el logo); lo que
solo cambia en el sitio va en su `Web/estilo.css`, que le gana al tema.

La plantilla: barra de navegación (con menú de celular), hero con la palabra de marca de
fondo, cuenta regresiva en cajas, marquesina con las secciones, «01 / En vivo» (reproductor
con pestañas YouTube / Twitch / Facebook y botones), «02 / Programa» (lista tipográfica con
hora prevista y duración), «03 / Cómo seguirlo» (A/B/C), «04 / En números», «05 / Preguntas»
(acordeón accesible), cierre y pie. Cada sección: hero con su número, Ahora / Sigue / Lleva,
el vivo, el programa y anterior/siguiente. El cierre: «Gracias», números, la grabación y lo
que pasó. Con JSON-LD (schema.org Event), Open Graph y salto al contenido.

Las páginas que siguen tal cual las escribió la plantilla (su huella queda en
`sitio.json` → `plantillas`) se actualizan solas cuando cambian la plantilla o el guion;
las editadas no se tocan.

## La API del evento (para el HTML)

Toda página carga `<script src="/evento/_/vivo.js" defer></script>`:

- `BAEvento.on(fn)`: llama a `fn(estado)` al cargar y cada vez que el evento cambia.
  `BAEvento.off(fn)`, `BAEvento.estado()`, `BAEvento.ahora()` (hora de la sala, ms),
  `BAEvento.duracion(seg)`.
- El evento `evento` de `window` (`e.detail` = el estado).
- Atributos `data-vivo`: `estado`, `seccion`, `siguiente`, `cuenta`, `transcurrido`,
  `agenda` (una `<ol>`: marca `hecha`/`actual` y se rehace si cambia el guion).
- `GET /api/v1/evento`: el mismo estado en JSON (de solo lectura, con caché de `evento.cacheMs`). El marco lo pide cada 2 s y se lo
  pasa a la página por `postMessage`; una página abierta sola lo pide cada 3 s.

El estado (solo lo público: nunca el texto de los cues ni las notas del operador):

```json
{
  "activo": true, "nombre": "Entrevista a Pepito", "bajada": "", "color": "#ff6a2b",
  "fecha": "2026-10-15", "inicio": "19:00", "huso": "America/Argentina/Buenos_Aires",
  "inicioMs": 1792101600000, "arrancoMs": 0, "ahoraMs": 1792100000000,
  "estado": "proximo | en_vivo | pausa | terminado",
  "seccion": {"id": "b2", "nombre": "Preguntas", "pagina": "seccion-b2.html",
              "inicioPrevistoMs": 0, "duracionSeg": 900, "estado": "actual"},
  "siguiente": {…} ,
  "secciones": [{"id", "nombre", "duracionSeg", "pagina", "inicioPrevistoMs",
                 "estado": "hecha | actual | pendiente"}],
  "pagina": "seccion-b2.html", "barra": true, "version": 3
}
```

Lo demás del estado (cada cosa es `null` o vacía si no hay; la página no muestra nada de eso):

| Campo | Qué |
|---|---|
| `inicioEstimadoMs`, `inicioRealMs` | la hora estimada (se corre si arrancó tarde) y la real de cada sección |
| `vivos` | dónde verlo en vivo (abajo) |
| `aviso` | `{texto, tipo}`: el aviso del operador (Guion → Página web → En el momento) |
| `habla` | quién habla ahora (solo en vivo o en pausa) |
| `aire` | `{transmitiendo, grabando}` |
| `oradores` | `{habla: {nombre, cargo, bloque, asignadoSeg, hastaMs}, fila: [{nombre, …}]}` |
| `preguntas` | las del público ya moderadas (al aire, elegidas o respondidas) |
| `participacion`, `publicoUrl`, `votacionAbierta` | si se puede preguntar y votar, y dónde |
| `invitados`, `preguntasPublico`, `asamblea` (booleanos del guion) | qué usa el evento |
| `enLaSala`, `mirando` | conectados en la sala (invitados y remotos) y navegadores mirando la página |
| `ordenDelDia` | `[{n, titulo, expediente, estado, resultado}]` |
| `quorum` | `{presentes, necesarios, hay}` |
| `votacion` | la del público: pregunta, si está abierta, cuántos votaron; el resultado solo cerrada o si el operador lo muestra |
| `asistencia` | el padrón: presentes y anotados |
| `asamblea` | solo si el evento es una asamblea (abajo) |

### La asamblea

Con «Es una sesión de asamblea» prendido (Guion → Página web, o `guion_guardar {"asamblea": true}`):

```json
"asamblea": {
  "cuerpo": "Consejo de la Ciudad", "presentes": 15, "total": 16,
  "integrantes": [{"nombre", "banca", "bloque", "cargo", "presente": true,
                   "lugar": "sala | remoto | ", "habla": false}],
  "bloques": [{"bloque": "Unión Vecinal", "presentes": 4, "total": 4}],
  "recinto": {"distribucion": "hemiciclo | grilla", "filas": 2, "columnas": 9,
              "bancas": [{"banca": "1", "fila": 0, "columna": 0, "nombre", "bloque",
                          "presente", "lugar", "habla"}]},
  "quorum": {"presentes": 15, "necesarios": 9, "hay": true, "miembros": 16},
  "punto": {"n": 3, "titulo": "…", "expediente": "245/26"},
  "votaciones": [{"asunto", "afirmativos", "negativos", "abstenciones", "aprobado"}]
}
```

Presente = conectado y habilitado en la sesión remota, o presente en su banca según la central
de conferencia. **El recinto** es dónde se sienta cada uno (Asamblea → Recinto): fila 0 la de
adelante, la más cerca de la presidencia; columna 0 la de la izquierda vista desde el fondo. La
plantilla lo dibuja igual que la app (en la grilla la presidencia arriba; en el hemiciclo
abajo, cada fila un arco), con el color de cada bloque, vacía si está ausente y un aro si habla.
Una banca sin nadie va sin `nombre`. Nunca salen presets de cámara ni micrófonos.

## Dónde verlo en vivo (YouTube, Twitch, Facebook)

`GET /api/v1/evento/vivos` → `{activo, vivos: [{plataforma, nombre, url, embed, enVivo}]}` (también
va como `vivos` dentro de `/api/v1/evento`). Salen solos de las cuentas conectadas
(`evento::armarVivos`, lo que sabe StudioViewModel):

- **YouTube**: el vivo que está transmitiendo la app (`watch?v=` y `/embed/<id>`); si no, el vivo
  del canal (`/channel/<id>/live` y `/embed/live_stream?channel=<id>`).
- **Twitch**: el canal de la cuenta (`twitch.tv/<canal>`, `player.twitch.tv/?channel=`; vivo.js
  le agrega el `parent` que Twitch exige).
- **Facebook**: el vivo que creó la app en la página (`facebook.com/<página>/videos/<id>/`, embebido
  con el plugin de video).

Por evento se fijan en `sitio.json` → `vivos {youtube, twitch, facebook}` (Guion → Página web →
«Dónde se ve en vivo», o `evento_web {"accion": "sitio", "vivos": {…}}`): un link o id de un vivo
programado de YouTube, otro canal… Lo fijado manda. En el HTML: `data-vivo="reproductor"`
(el vivo embebido; `data-plataforma` para elegir), `data-vivo="vivos"` (botones) y
`data-vivo="donde"` (se esconde si no hay dónde verlo). La plantilla trae las tres cosas.

## Cómo llega a la sala

La app (EventoViewModel::publicarWeb) le manda al gateway `POST /api/v1/evento-web`
`{activo, dir: <carpeta Web/>, estado}` al abrir el evento, cada vez que el guion avanza y
cada 10 s (por si la sala se reinició). El gateway sirve:

| Ruta | Qué |
|---|---|
| `/` | el marco del evento (assets/web/evento) si hay evento con sitio; si no, la sala de invitados |
| `/invitados/` | la sala de invitados |
| `/evento/<archivo>` | la carpeta Web/ del evento (sin salirse de ella) |
| `/evento/_/<archivo>` | lo del programa: `vivo.js`, `marco.js`, `marco.css` |
| `/api/v1/evento` | el estado público |
| `/api/v1/evento/vivos` | dónde verlo en vivo (YouTube, Twitch, Facebook) |

Un ensayo no se publica (la página queda en «próximamente»).

Por el túnel no atiende el gateway sino **ba-web** (docs/funciones/BA-WEB.md): sirve estas mismas
rutas desde memoria y comprimidas, con un microcaché de `/api/v1/evento`, y le pasa el resto
al gateway.

## La dirección del evento

`sitio.json` → `subdominio` (sale del nombre: «Entrevista_Pepito» → `entrevista-pepito`;
el DNS no acepta «_»). Con la API key de pinggy, «Usar esta dirección ahora» (o
`evento_web {"accion": "direccion"}`) cambia el subdominio de la cuenta y reinicia la sala.
Con `direccion_al_iniciar`, se hace solo al poner el evento en curso (si no se está
transmitiendo ni grabando). El plan Pro tiene un subdominio: la dirección es la del último
evento que la tomó.

## La página propia de una versión

Una versión especializada ([VERSIONES](../desarrollo/VERSIONES.md)) puede traer su página en vez del sitio general:
una sola, `portada.html`, para antes, durante y después, sin la franja de arriba. Está en `versiones/<id>/web/` y se
instala en `Web/evento/propio/`. Si esa carpeta no tiene `portada.html`, la versión usa el sitio general.

| Archivo | Qué es |
|---|---|
| `portada.html` | Las secciones, vacías y escondidas. Se escribe en la carpeta `Web/` del evento con el título puesto. |
| `pagina.js` | Con qué se llena cada sección. |
| `estilo.css` | Lo que hace distinta a esta página. |
| `tema.css` | Los colores, la letra, la forma (cuánto se redondea) y la ilustración de la ventana del oficio. Lo escribe `tools/web/temas.py`: no se edita. |
| `reglas.json` | Qué no se publica y qué pide la clave del enlace. |

Lo que ya está hecho para todas es `assets/web/evento/oficio.css` y `oficio.js`. Una sección es una caja en el HTML:

```html
<section id="llave" hidden><h2 data-i18n="Llave">Llave</h2><div data-caja="llave"></div></section>
```

y una función en `pagina.js` que devuelve lo que va adentro, o `null` si no hay nada (la sección y su enlace del
índice no se ven):

```js
const { h, t, ficha } = Oficio;
Oficio.pagina({
  llave: (e, d) => (d.rondas || []).length ? h("ol", d.rondas.map((r) => h("li", r.nombre))) : null,
  avisos: ficha.avisos,
});
```

- `e` es el estado (`/api/v1/evento`) y `d` lo del oficio (`e.oficio.datos`; `{}` sin nada cargado).
- El texto va siempre con `h()`, que lo escribe como texto. Nunca `innerHTML`.
- `ficha` tiene lo fijo de la página, que se carga una vez: `avisos`, `proximos`, `anteriores`, `enlaces`, `lugar`,
  `auspiciantes`, `fotos` y `colaborar`. Sale de `e.info` (`<evento>/pagina.json`; se escribe con
  `evento_web {"accion": "sitio", "info": {…}}`).
- `Oficio` también trae `documentos`, `reloj` (cuenta regresiva), `alCalendario` (baja un `.ics`; `enlace` lleva a una
  dirección y `huso` es el de esa hora si no es el del evento), `copiable` y
  `guardado`/`guardar` (lo que cada persona marca queda en su celular).
- `Oficio.enElMinuto(e, {vivoSeg, videoSeg})` da el enlace de YouTube en el momento en que pasó algo: con el vivo del
  programa cuenta desde que se salió al aire; con un video fijado a mano (la grabación subida), desde que se empezó a grabar.
- `Oficio.compartir(e, texto)` es el botón de WhatsApp; en una página con clave no sale, para no repartirla.
- Si pasan 25 s sin noticias de la sala, la página dice «Sin conexión» y de qué hora es lo que se ve. Sale sola, salvo que la
  página traiga su propia caja `corte`. `BAEvento.llego()` da cuándo contestó la sala por última vez; `BAEvento.on` avisa solo si algo cambió.
- Los `data-vivo` del sitio general (el reproductor, las preguntas, el estado) también andan.
  Con `data-al-tocar`, el reproductor pide el video recién cuando la persona lo toca.
- Otra página de la misma carpeta se abre en `/evento/_/propio/<archivo>.html`, sola y sin marco. Las de quien
  opera van en `versiones/<id>/control/<pagina>/` y se abren en `/control/<pagina>/`, con su emparejamiento.

Las imágenes que carga la persona (el logo de un auspiciante) entran con `subirImagenWeb(archivo, nombre)` y contesta
`imagenWebLista({nombre, archivo, error})`. No se copian: se abren y se vuelven a escribir, así una foto no lleva dónde se
sacó y un SVG queda como PNG. El archivo es `<nombre>-<huella>.<ext>` y reemplaza al anterior de ese nombre.

### Lo que no sale y lo que pide la clave

`reglas.json` se aplica en el programa, antes de mandarle nada a la sala:

```json
{"ocultar": ["habla", "preguntas.*.nombre"], "con_clave": ["oficio", "documentos"]}
```

- `ocultar`: rutas que no se publican nunca (`*` es cada elemento de una lista).
- `con_clave`: claves de arriba del estado que solo ve quien entra con el enlace completo (`/#k=…`), el mismo del QR.
  La página las pide en `/api/v1/evento/reservado`; los documentos reservados tampoco se bajan sin la clave.
  También puede ser una parte del oficio, con su ruta: `"oficio.datos.listas.*.items.*.proximo"`.

Un documento que el evento tiene como público pero el oficio no (las láminas de un orador que no dio permiso) se
nombra en `oficio.datos.sinPublicar: [id]`: sale de la lista y la sala no lo entrega. Esa clave no se publica.

Si las reglas tienen claves enteras en `con_clave`, el servicio `web` de `Studio.enlaces.servicios` da el enlace con
`#k=`; mientras la sala no recibió nada reservado lo deja vacío, en vez de dar uno que no abre. Si son todas partes del
oficio, la página es pública: `local` y `remoto` van sin clave, `conClaveLocal` y `conClaveRemoto` la llevan, y el estado
trae `e.parteConClave` en lugar de `e.conClave`.
Esa clave es otra que la del público, que en una página pública va a la vista en el enlace para participar.

### Cuánto dura el enlace

La página se ve mientras el programa está abierto; para después, se guarda en una carpeta (más abajo). Desde afuera,
además, sin una dirección propia el enlace es provisorio: `Studio.enlaces.provisorio` lo dice, `avisoTunel` explica por
qué (sin cuenta se corta a los 60 minutos; con cuenta y sin dominio elegido cambia al reconectar) y `direccionFija` dice,
también con el acceso apagado, si ya hay una que es siempre la misma. Se elige en Configuración → Acceso remoto. Un panel
que da el enlace para una invitación o para imprimir muestra ese aviso.

La página sabe cómo está con `e.conClave` y `e.abierta`. `[data-sin-clave]` se ve solo cuando falta la clave y
`[data-clave-mal]` cuando la que vino no sirve. Con `<html data-todo-con-clave>`, sin la clave no se ve nada más.
Si `reglas.json` no se puede leer, no se publica nada.

### Un evento privado

Un casamiento o una despedida en una versión cuya página es pública: `evento_web {"accion": "sitio", "privada": true}`.
Con la clave va todo menos lo técnico (en qué estado está, el idioma, los colores), también lo que se agregue al estado más
adelante, y la portada se rehace sin el nombre. La página trae sola el cartel de que falta el enlace completo, si no
tiene uno propio (`data-sin-clave`). Solo en versiones con página propia. El subdominio de fábrica, que
sale del nombre del evento, pasa a ser uno al azar; uno elegido a mano queda. Lo que no cubre: los archivos sueltos de `Web/`, como las fotos, para quien sepa su nombre; y el video en
YouTube, que tiene su propia privacidad. En la vista previa: `?privada=1`.

### Una sección sola

`/evento/portada.html?solo=<id de la sección>` muestra solo esa sección, con un enlace a la página completa: sirve para
abrirla aparte o para ponerla con un `<iframe>` en otro sitio (el club que muestra la llave en el suyo). Anda en
cualquier página propia; `Oficio.enlaceSola(id)` da la dirección. En OurMatch, la llave trae ese enlace abajo.

La llave de OurMatch se dibuja como dice `oficio.datos.arbol` (los colores, la forma, desde qué ronda, los escudos…), lo
mismo que usa la escena. La forma «centro» necesita que entre entera: en un celular queda hacia la derecha.

### Guardarla para subirla a un hosting

La página la sirve esta máquina: con el programa cerrado no se ve. `webVm.exportarWeb(destino)` (o
`evento_web {"accion": "exportar", "destino": …}`) la deja quieta en una carpeta que se sube tal cual a cualquier
hosting, también en una subcarpeta, y que se abre con doble clic. Contesta `webExportada({carpeta, error, reservado,
sinVideo, bytes, grandes})`.

- **Sale lo mismo que ve cualquiera sin la clave** (se parte del estado ya recortado): los documentos públicos con su
  tapa, las fotos que la página nombra y los enlaces a los videos. Lo que pide clave no sale de ninguna forma, y con
  `reservado` se avisa. Una página privada, o una que pide la clave hasta para el nombre (OurMeet), no se exporta.
- Si se estaba transmitiendo, queda como terminada. Un canal de YouTube o de Twitch no muestra este evento cuando
  terminó, así que solo queda el enlace a su video; si no hay ninguno, `sinVideo`: hay que fijarlo antes
  (`sitio {vivos: {youtube: …}}`).
- `grandes`: los documentos de más de 25 MB, que varios hostings gratuitos no aceptan.
- Una página que pide con clave el nombre o el oficio entero no se exporta: quedaría vacía (`web.exportable` lo dice).
- Volver a exportar reemplaza la carpeta anterior. Una carpeta con ese nombre que no salió de acá no se toca.

Cómo está hecha: las direcciones pasan a relativas, y lo que la página le pide a la sala está en `datos.js`;
`evento/_/estatico.js` se lo contesta sin red. Una página propia no tiene que hacer nada especial, salvo escribir las
rutas enteras entre comillas («"/evento/" + archivo»), que es lo que se reemplaza. Código: `evento/ExportarWeb.cpp`;
prueba: `test_exportar_web`.

### Inscribirse desde la página

Con `evento_web {"accion": "sitio", "inscripcion": true, "cupo": 120}` el estado trae `e.inscripcion`
(`{abierta, cupo, quedan}`; `null` si está apagada o el evento terminó) y `ficha.inscripcion` arma el formulario: nombre
y correo. Va a `POST /api/v1/evento/inscripcion`, y el programa anota a la persona en el padrón como público, sin ningún
permiso. La lista no se publica nunca y la sala no dice si un correo ya estaba. El cupo cuenta todo el público del padrón;
`0` es sin límite. Quien justo se anote mientras se completa entra igual en el padrón. Hay un tope de 60 por conexión
cada 10 minutos. Los datos llegan cuando el programa está abierto: con la computadora apagada la página no se ve.

### Verla sin abrir el programa

```bash
tools/web/temas.py              # tema.css, con los temas de la ventana
tools/web/vista.py deportes     # http://127.0.0.1:8090/evento/portada.html
```

El evento de ejemplo es `tests/paginas/<id>.<idioma>.json`. En la dirección se elige qué mirar: `?idioma=en`,
`?tema=…`, `?estado=proximo|en_vivo|terminado`, `?vacio=1`, y `#k=c0de` para entrar con la clave.
`tests/test_version_web.py` revisa las diez.

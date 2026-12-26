# Cuentas de las plataformas y el vivo de cada salida

Cada salida (ver `docs/planes/PLAN-SALIDAS.md`) puede mandar su programa a uno o más
destinos. Un destino es:

- **el vivo de una cuenta**: (plataforma, cuenta, vivo). YouTube, Twitch o Facebook, con
  **varias cuentas por plataforma** (otro canal, otra Página);
- **uno genérico**: RTMP/RTMPS, SRT o RIST con URL y clave.

Dos destinos (de la misma salida o de dos distintas) **no pueden mandar al mismo vivo**:
la plataforma recibiría dos señales en la misma clave y se pisarían. El aparato no lo deja
guardar y dice qué destino y qué salida lo usan.

## Cuentas

- Son **del aparato**: las comparten todos los eventos. La lista (sin secretos) y el token
  de cada cuenta van cifrados en `Credenciales/` (`security/CredentialStore`); nada va en
  texto plano ni en la línea de comandos.
- La app de cada plataforma (el cliente OAuth de Google Cloud, la app de Twitch, la app de
  Meta) es **una sola** para todas las cuentas de esa plataforma. Se configura como antes,
  en la página de la plataforma (`account_setup_guide`).
- La **principal** es la de siempre: la que usa la página de la plataforma (videos, chat,
  subidas). Su token es el de antes (`youtube-token`, `twitch-token`, `facebook-token`):
  una instalación de antes de las cuentas queda con su cuenta como principal, sin migrar
  nada. Cada cuenta más tiene su token aparte (`youtube-token-cuenta-2`…). Los ids no se
  reusan: un destino viejo nunca termina apuntando a otra cuenta.
- Estado de cada cuenta:

  | estado | qué quiere decir | qué hacer |
  |---|---|---|
  | `conectada` | lista para usar | — |
  | `sin_conectar` | nunca se autorizó (o se desconectó a propósito) | Conectar |
  | `conectando` | esperando que la persona autorice en el navegador | autorizar o Cancelar |
  | `vencida` | estuvo conectada y el token ya no sirve (revocado, vencido) | Reautorizar |
  | `sin_permiso` | conectada, pero la plataforma dice que el permiso no alcanza (YouTube 403) | Reautorizar |
  | `sin_app` | falta la app de la plataforma | `account_setup_guide` |

- La principal no se quita (se desconecta). Una cuenta que usa algún destino del evento
  abierto no se quita: primero se quita o se reasigna el destino.

En la interfaz: cada página (YouTube, Twitch, Facebook) tiene arriba la sección
**Cuentas**: el nombre (se edita en el lugar), el canal, el estado, Conectar/Reautorizar,
Desconectar y ✕ (quitar). «+ Cuenta» suma otra.

## Destinos de cada salida

- Son **del evento**: `Config/destinos.json` (cada uno con su `salida`). Uno de una cuenta
  lleva además `plataforma`, `cuenta`, `vivo` (en Twitch vacío: el vivo es el canal) y
  `vivo_titulo`.
- Al asignarlo se le pide a la plataforma la **ingesta** (en YouTube, si el vivo no tiene
  stream, se crea uno y se enlaza) y queda guardado como cualquier destino: la URL en
  `destinos.json` y la clave cifrada como `stream-<id>`. Arrancar, cortar y volver tras un
  corte de luz no necesitan la red para la clave.
- La ventana «Salir en vivo» (`controls/DialogoTransmitir.qml`) arranca todos los destinos tildados y muestra cómo va
  cada uno; «Terminar» los corta. Cada oficio le dice lo suyo con `transmision` en su ventana.
- Al crear un vivo se le pone título y, en YouTube y Facebook, descripción. La imagen y la fecha, solo en YouTube. En
  Twitch el vivo es el canal: solo el título.
- Se crea «no listado» (en Facebook, en prueba) salvo que el oficio diga otra cosa. Ir público, o salir a un vivo del
  que no se sabe quién lo ve, pregunta antes; `avisoPublico: ""` lo saca donde lo normal es transmitir para todos.
- Los vivos de YouTube se crean sin detención automática: con ella, YouTube los cierra al minuto de un corte de
  internet y no se retoman. Cuando alguien corta un destino, el programa cierra su vivo (`cerrarCortados`); si se
  cayó solo, queda abierto y la señal vuelve al mismo.
- YouTube: un vivo sin inicio automático pasa solo a «en vivo» cuando YouTube ya recibe la
  señal (lo mismo que hace la página).
- Facebook: los vivos creados quedan en prueba (sin publicar) salvo privacidad «public».
- Twitch: no hay vivos aparte; «crear» le pone el título al canal y el destino usa la clave
  del canal.

En la interfaz (página **Salidas**), cada tarjeta lista sus destinos con plataforma ·
cuenta · estado · salud, el bitrate que sale y, si choca con otro, el aviso. «+ Vivo de una
cuenta…» abre el selector (plataforma → cuenta → un vivo programado o uno nuevo con título,
privacidad e inicio); «+ RTMP/SRT…» el de siempre.

### Estado de cada destino

- `estado`: `detenido`, `conectando` (arrancó y todavía no salió nada), `en_vivo`,
  `reintentando` (se cortó y reconecta);
- `kbps`: lo que sale (el mismo dato de la salud de las salidas);
- `salud`: lo que informa la plataforma, pedido cada 30 s **solo** mientras el destino sale
  (cuota de las APIs): en YouTube `estado_stream` (active, ready, inactive, error), `salud`
  (good, ok, bad, noData) y `estado_vivo`; en Twitch y Facebook `estado_vivo` y
  `espectadores`;
- `choque`: si manda al mismo vivo que otro destino (un `destinos.json` de antes o editado a
  mano).

## MCP

| herramienta | clase | para qué |
|---|---|---|
| `cuentas_listar` | lectura | las cuentas (todas o de `plataforma`) con su estado |
| `cuenta_agregar` | escritura | otra cuenta (`conectar: true` abre la autorización) |
| `cuenta_renombrar` | escritura | el nombre que ve el operador |
| `cuenta_quitar` | escritura (destructiva) | revoca, borra el token y la saca |
| `cuenta_conectar` | escritura | conectar o reautorizar (`wait: true` espera) |
| `vivos_listar` | lectura | los vivos programados o activos de una cuenta |
| `vivo_crear` | escritura | uno nuevo; con `salida`, además lo asigna |
| `salida_destino_asignar` | escritura | (plataforma, cuenta, vivo) o URL + clave a una salida |
| `salida_destinos_estado` | lectura | estado, bitrate, salud y choque de cada destino |

Quitar un destino es `stream_destino_borrar`; arrancarlo, `stream_start` con `destino`.
Las de escritura piden aprobación como las demás.

Ejemplos:

```json
// ¿qué cuentas hay?
{"name": "cuentas_listar", "arguments": {"plataforma": "youtube"}}

// otro canal de YouTube, autorizando ya
{"name": "cuenta_agregar", "arguments": {"plataforma": "youtube", "nombre": "Canal en inglés", "conectar": true}}

// sus vivos programados
{"name": "vivos_listar", "arguments": {"plataforma": "youtube", "cuenta": "cuenta-2"}}

// uno nuevo, no listado, asignado a la salida «ingles»
{"name": "vivo_crear", "arguments": {"plataforma": "youtube", "cuenta": "cuenta-2", "titulo": "Sesión en inglés",
                                     "privacidad": "unlisted", "salida": "ingles"}}

// la principal de Twitch como destino de la salida por omisión
{"name": "salida_destino_asignar", "arguments": {"salida": "principal", "plataforma": "twitch"}}

// un SRT genérico para la salida «tv» (la clave va cifrada)
{"name": "salida_destino_asignar", "arguments": {"salida": "tv", "url": "srt://10.0.0.5:9000?mode=caller",
                                                 "clave": "frase-secreta", "nombre": "Canal de TV"}}

// arrancarlo y mirar cómo sale
{"name": "stream_start", "arguments": {"destino": "destino-3"}}
{"name": "salida_destinos_estado", "arguments": {"salida": "ingles"}}
```

Si se pide el mismo vivo para otra salida, `salida_destino_asignar` contesta con error:
«Ese vivo ya lo usa el destino «YouTube · Sesión en inglés» de la salida «Inglés»…».

## Código

- `src/app/vivos/Vivos.*`: el registro de cuentas, los destinos, los choques, el estado y
  el servicio (sin Qt ni red; `tests/test_vivos.cpp` con una plataforma de mentira).
- `src/app/vivos/PlataformasVivo.*`: YouTube, Twitch y Facebook con un cliente por cuenta
  (la principal es el de la página).
- `src/app/ui/VivosViewModel.*`: la vista (`Studio.cuentas.vivos`).
- `src/app/mcp/McpVivosTools.cpp`: las herramientas.
- `ServicioEmision::guardarDestino` rechaza un destino que choca con otro (también los que
  llegan por `stream_destino_agregar` o el diálogo de RTMP/SRT).

## Lo que un oficio pone como condición

`transmision` (en la ventana de cada versión) le dice a «Salir en vivo» cómo transmite ese oficio. Tres cosas valen
además para el programa entero, se pida desde donde se pida (`src/app/emision/ReglasAire.hpp`):

- **La placa con dueño.** `Studio.salidas.placaDelOficioUi(true, texto, porque)` (o `SeguridadAire::placa` con un
  `Dueno`) tapa la imagen y el sonido de todas las salidas. Mientras esté, la ventana, los botones y `aire_placa` no la
  sacan ni la cambian, y contestan `porque`. Sacarla de ahí la suelta; `SeguridadAire::soltarPlaca` la deja puesta y sin
  dueño. La señal limpia y las cámaras grabadas aparte no llevan la placa: si la placa calla (`audio` en `bajar`),
  mientras esté no arrancan y contestan `porque`; las que ya estaban las corta el oficio, si corresponde. Con
  `Dueno::reservada` tampoco se graba el programa ni se prende la repetición. Tras un corte de luz vuelve puesta y sin
  dueño: el oficio la vuelve a tomar si le corresponde. Una salida que se crea mientras está puesta nace con la misma
  placa y el mismo dueño.
- **`transmision.falta`.** Un texto con lo que hay que confirmar antes de transmitir. Mientras no esté vacío no arranca
  ninguna transmisión: ni la ventana, ni «Salidas», ni `stream_start`, ni la señal limpia a un destino. Con
  algo ya saliendo no vuelve a preguntar, y lo que se retoma tras un corte tampoco pregunta.
- **`transmision.faltaGrabar`.** Lo mismo para grabar: el mismo texto que `falta` u otro. Frena «Grabar», «Grabar
  también», `record_start`, cada cámara aparte y la señal limpia a disco. Con algo ya grabándose no vuelve a preguntar.

`calla: true` hace que la placa de la ventana tampoco deje oír nada. `escenaEspera` empieza con esa escena en lugar de
la placa; con `calla`, cierra los micrófonos abiertos y los vuelve a abrir con «Empezar de verdad».

## El retardo

`stream.retardoS` demora lo que se transmite; el negro (`aire_ftb`) tira lo que todavía no salió. Después de taparlo hay
que esperar unos dos segundos para destapar: antes no habría nada tapado que repetir y las plataformas se quedarían sin
señal todo el retardo. Hasta entonces, destapar contesta que sigue tapado. `src/motor/tests/test_retardo_salida.cpp` lo
mide con GStreamer.

## Los subtítulos para quien mira

Van dentro del video (CEA-608, canal 1) y cada uno los prende en su reproductor. `controls/SubtitulosDelVivo.qml` los
prende: qué micrófono se escucha y en qué idioma se leen, el mismo o traducido en esta computadora (`Studio.traductor`,
sin internet). Está en «Salir en vivo» y se puede poner en un paso con `control:SubtitulosDelVivo`.

- `motor/Subtitulos608.hpp` escribe los pares; `Codificacion` los mete en cada cuadro ya codificado. Por eso van a todos
  los destinos, se demoran con el retardo y quedan en la grabación que comparte el codificador.
- En negro o con la placa muda no van: lo que no se oye tampoco se lee.
- Un solo idioma a la vez, y solo alfabeto latino: el ruso y el chino no existen en CEA-608.
- YouTube los muestra si el vivo los espera. A los asignados que todavía no salen se les pide solo
  (`closedCaptionsEmbedded`); con el vivo empezado ya no lo acepta, y con latencia ultra baja no los muestra.
- `transmision.habla` le dice a la ventana en qué idioma se habla, si no es el del evento.

## La página espera al video

Lo que pasa se ve después en el video: el retardo más lo que tarda la plataforma. Ninguna lo informa, así que se estima
con `stream.atrasoPlataformaS` (15 s de fábrica; conviene medirlo con un teléfono al lado). `aire.atrasoS` es la suma. A
quien mira el video en la página, `vivo.js` le muestra todo lo demás con ese atraso, también el reloj. A quien no lo
abrió, o toca «Estoy en el lugar: no esperar», se lo muestra en el acto. Los avisos del operador nunca esperan.

Lo que se cierra en la sala a una hora (una votación) le cierra a quien mira a esa hora menos `BAEvento.atraso()`.

## Falta probar a mano

Los subtítulos en cada plataforma: del otro lado se leyeron con un decodificador, no en YouTube, Twitch ni Facebook.


Con cuentas reales (no se hizo): conectar una segunda cuenta de YouTube, Twitch y Facebook;
listar y crear vivos; asignar a dos salidas y transmitir a la vez; ver la salud de YouTube;
una cuenta revocada desde la plataforma (tiene que quedar «vencida»); y el permiso
insuficiente de YouTube («sin permiso»).

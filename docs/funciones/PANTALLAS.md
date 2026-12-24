# Pantallas externas

Un televisor en la sala, el proyector del escenario, la pantalla del hall. La
página **Pantallas** los maneja a todos igual, y esa es la idea: que agregar
algo nuevo para proyectar no toque ni el protocolo ni la interfaz.

## Dos cosas separadas, a propósito

| | qué es | dónde vive |
|---|---|---|
| **destino** | dónde se muestra | `src/app/pantallas/` (protocolo) |
| **contenido** | qué se muestra | una página que sirve el gateway |

Hoy el único destino es el **Chromecast**. Mañana puede haber otro (una ventana
en un segundo monitor, un televisor por DIAL) y la página no cambia.

Y del lado del contenido está lo que hace que esto crezca solo: **todo lo que
se proyecta es una página web que el gateway ya sirve**. Un mensaje, un QR, la
hora y el teleprompter son la misma página (`/pantalla/`) con distintos
parámetros. Agregar algo nuevo es una entrada más en el catálogo
(`PantallasViewModel`, función `catalogo()`) y, si hace falta, un `tipo` más en
`assets/web/pantalla/app.js`. No se toca el Chromecast ni la pantalla del
operador: los campos del formulario salen del catálogo.

## Cómo se le habla a un Chromecast

`src/app/pantallas/Cast.{hpp,cpp}`. TLS al puerto 8009 con el certificado
propio del aparato (no lo firma nadie: hay que aceptarlo). Adentro, mensajes
con un largo de 4 bytes big endian y un protobuf chico (`CastMessage`) que
lleva origen, destino, un *namespace* y un texto, casi siempre JSON.

**El protobuf está escrito a mano** porque `CastMessage` tiene siete campos y
ninguno anidado: codificarlo son treinta líneas. Traer un compilador de
protobuf significaría vendorear una dependencia grande, generar código en el
build y arrastrarla a las tres plataformas, para una estructura que entra en
una pantalla.

La conversación: `CONNECT` a `receiver-0`, `PING`/`PONG` (si el aparato deja de
oírte, corta), `LAUNCH` de la aplicación receptora, y el `transportId` que
vuelve en el `RECEIVER_STATUS` es el destino de todo lo demás — con su propio
`CONNECT` antes de hablarle.

**Qué aplicación: DashCast**, una receptora pública cuyo trabajo es mostrar la
URL que se le mande. **Ojo con los dos nombres**, que cuesta una tarde: el id de
la aplicación es `84912283` y el *namespace* por el que se le habla es
`urn:x-cast:com.madmod.dashcast`. Lanzar el nombre largo devuelve `NOT_FOUND` y
el televisor se queda como estaba sin explicar mucho más.

Antes de mandar nada se pregunta `GET_APP_AVAILABILITY`: eso dice si el aparato
puede abrir DashCast **sin abrirla**, así se avisa «este no sabe mostrar
páginas» en vez de pisarle a alguien lo que está viendo para después fallar. La alternativa era escribir y
**registrar** una receptora propia en la consola de Google Cast (cuenta de
desarrollador) y servirla por HTTPS con certificado de verdad. Con DashCast no
hace falta nada de eso, y ese era el bloqueo que tenía anotado `EVENTOS.md`.

Cada orden abre el canal, hace lo suyo y lo cierra. No hay nada que mantener
vivo entre órdenes, y así no hay un hilo por televisor esperando de gusto.

## Encontrarlos

`Buscar.{hpp,cpp}`: los Chromecast se anuncian por mDNS como
`_googlecast._tcp.local`, con la misma `libmicrodns` que ya usa NDI (ahora
compilada también en Linux y macOS, no solo en Windows). De una respuesta salen
tres cosas y llegan por separado —el SRV dice máquina y puerto, el TXT el
nombre (`fn`) y el modelo (`md`), el A la dirección—, así que se juntan por
nombre de servicio y al final se descartan las que quedaron a medias.

Si el mDNS no llega (otra VLAN, un firewall), la pantalla se agrega a mano con
su IP. Y si el programa se compiló sin mDNS, lo dice en vez de mostrar una
lista vacía.

## Dos detalles que no son obvios

**HTTP, no HTTPS.** El gateway tiene HTTPS con certificado propio y un
televisor no tiene dónde aceptarlo: se planta y muestra un error. Por la red
local va HTTP.

**Cuál de nuestras direcciones.** Esta máquina puede tener seis IP (Docker,
VPN, WireGuard). Al televisor se le pasa la que está en **su** misma red,
eligiendo la de prefijo más largo en común. Si no, le mandaríamos una URL que
no puede alcanzar y la pantalla quedaría en negro sin decir por qué.

## Lo que cada pantalla tiene que estar mostrando

Un televisor de sala se apaga de noche, se reinicia con una actualización, o el
router le cambia la dirección. Si lo que proyecta viviera solo en la memoria de
la app, cada mañana habría que volver a mandárselo a mano.

Por eso se puede **fijar** un contenido: queda guardado con la pantalla y se le
manda solo cada vez que el aparato vuelve a aparecer. Se guarda contra el
**nombre de servicio mDNS**, no contra la IP — ese id no cambia cuando el DHCP
le da otra dirección, que es justo el caso que hay que sobrevivir.

La ronda de mantenimiento corre cada 15 s y reintenta con espera creciente
(hasta una vez cada cinco minutos) para no martillar a un televisor apagado.
**Nunca pisa una pantalla `ocupada`**: si alguien puso Netflix, lo decide una
persona.

Además de fijar, cada pantalla tiene sus comandos: consultar cómo está,
renombrar (el nombre que pone el operador gana sobre el que anuncia el aparato:
«TV del hall» dice más que «Percee TV»), parar y olvidar.

## Estados

`libre` (no hay nada corriendo), `mostrando` (lo nuestro), **`ocupada`** (hay
otra aplicación: Netflix, YouTube), `apagada` (no contesta) y `error`.

`ocupada` importa: mandarle algo le pisa lo que esté pasando. La interfaz lo
muestra y la ayuda del MCP le dice al asistente que pregunte antes.

## Por MCP

Categoría `pantallas`: `pantalla_listar`, `pantalla_buscar`, `pantalla_mostrar`
y `pantalla_parar`. Las pantallas se nombran por id **o por nombre** («el
televisor del hall»), que es como las piensa una persona. Todo pasa por el
mismo ViewModel que la pantalla del operador.

## Carruseles

Varias cosas rotando en una pantalla. Un carrusel es una lista de pasos, cada
uno con su contenido y sus segundos.

**Cada paso es una URL, y nada más.** Todo lo proyectable ya es una página, así
que cualquier cosa que se pueda mostrar se puede poner en un carrusel sin tocar
la página que lo rota: ella solo sabe rotar. Dos marcos que se turnan, y el que
entra se carga **escondido**: si se cambiara de golpe se vería el blanco de una
página a medio cargar en medio del salón.

La lista vive en el gateway (`/pantalla/carrusel.json?id=…`), no en la URL. Así
cambiar un paso no obliga a mandarle al televisor una dirección nueva —o sea, a
reiniciarle la página y que parpadee—: se republica y él la toma en la próxima
vuelta. Como vive en memoria, la app **las republica cada vez que el gateway
vuelve**; sin eso, un reinicio dejaba las pantallas diciendo «no encuentro ese
carrusel» (pasó).

## El latido: saber si de verdad se está viendo

Que el aparato acepte la orden **no quiere decir que la página se esté viendo**.
Pasó tal cual: el televisor aceptó, abrió el receptor y se quedó en «force
loading» para siempre, mientras del lado del operador todo decía «mostrando».
Un estado que miente es peor que no tener estado.

Por eso cada superficie web late cada 5 segundos contra `/api/superficie`
diciendo qué es y **qué está mostrando ahora** (el carrusel manda «paso 2/3:
Un mensaje»). Si deja de latir, no está. Se lee con `/api/v1/superficies`.

## Por qué hace falta HTTPS de verdad

Un receptor de Chromecast (DashCast) **es una página HTTPS**, y el navegador le
prohíbe cargar contenido `http://` — *mixed content*. Se queda «cargando» sin
decir nada. Y el HTTPS propio del gateway tampoco sirve: su certificado no lo
firma nadie que el televisor conozca.

Comprobado con una prueba de una sola variable: con el túnel apagado,
`https://example.com` abre en el televisor y nuestra página por http no, con la
URL correcta en pantalla.

O sea que **para mostrarle una página nuestra a un televisor hace falta el
túnel** (Configuración → Gateway), que da un origen con certificado real. Sin
él, la app lo dice y no manda nada, en vez de dejar el televisor colgado.
Casting de páginas de afuera (`https://…`) funciona igual.

## Una escena cualquiera, en varias pantallas a la vez

Además de «lo que sale al aire», una pantalla puede mostrar **cualquier escena
armada**, esté o no al aire: la cámara del recinto en el hall mientras el
programa muestra otra cosa, la tanda en el televisor de la cabina. Cada
pantalla con la suya. En la página es «Qué mostrar → Una escena» con la lista de
escenas; por MCP, `pantalla_mostrar {"tipo": "escena", "escena": "…"}`. Se puede
fijar como cualquier otro contenido.

Viaja igual que el programa (WebRTC, el enlace lo acuña el gateway, `/cast/`),
pero por un **canal de escena** propio:

1. La app pone la escena en un canal libre, `BA.Escena.<k>`
   (`BroadcastEngine::escenaACanal`). El motor la compone aparte
   (`verPedir("escena:<n>@pantallas<k>")`): sigue andando aunque no esté al
   aire. Sale a lo sumo a 1280×720, que es lo que el gateway le manda a un
   televisor.
2. Pide `/api/v1/cast-link?canal=k`; la URL de `/cast/` lleva `&canal=k` y la
   página lo repite al entrar por `/ws` (también al reengancharse).
3. El gateway guarda el canal con la pantalla y le da la ruta
   `MediaRoute::escena(k)`: le baja `BA.Escena.<k>` en vez del programa (el
   audio es el retorno del programa, como siempre).

**Dos pantallas con la misma escena comparten canal**: la escena se compone una
sola vez. Hay **4 canales** (`ipc::kCanalesEscena`), o sea hasta 4 escenas
distintas a la vez; la quinta dice que no hay lugar. Cada canal ocupado es una
composición más en el motor y una codificación por pantalla en el gateway.

**Un canal se suelta solo** en cuanto ninguna pantalla lo usa —pasó a otra cosa,
se paró, se apagó o se la tomó otra aplicación—: una composición entera
andando de gusto calienta la máquina (`PantallasViewModel::revisarCanales`, en
cada cambio de estado).

Lo que va en vivo (el programa o una escena) **no entra en un carrusel**: entra
con un permiso de un solo uso que acuña el gateway al mandarlo, y un paso de
carrusel es una URL fija.

Y un detalle que salió de acá: una pantalla con el programa también es alguien
que mira. La vista que baja el programa al gateway descansa si nadie la mira
hace 10 s (`retornoEnUso`), y solo contaba invitados e integrantes remotos: un
televisor solo con el programa se congelaba a los 10 s.

## Distribuciones de pantallas (los monitores de esta máquina)

**Pantallas → Pantallas locales → Distribuciones.** Una distribución es cómo
quedan las ventanas en los monitores de esta máquina, guardado con nombre: en el
monitor 2 las dos escenas con las grillas de los remotos lado a lado, en el 3 el
programa a pantalla completa, en el de control el programa, el previo y la
multivista. Se arma a mano o —lo más común— por MCP, se guarda **con el evento**
(`<evento>/Config/distribuciones-pantallas.json`, «Evento es todo») y se aplica de
un clic.

Modelo: `src/app/pantallas/Distribuciones.{hpp,cpp}` (`DistribucionesModel`,
`LienzosModel`); vista: `controls/DistribucionesPantallas.qml` (la sección) y
`VentanaLienzo.qml` (la ventana madre). Test: `test_pantallas_distribuciones`.

### Cada ventana

| campo | qué es |
|---|---|
| `nombre` | para leer («Remotos A»); vacío = el título de lo que muestra |
| `cosas` | ids de `catalogo_listar {"donde":"monitor"}`: el programa, el previo, una escena, una multivista, un invitado, un panel, una página… Una, o varias en grilla |
| `disposicion` | con varias cosas: `grid`, `focus`, `pip`, `row` |
| `monitor` | id estable, número de orden o nombre (`monitor_listar`). Vacío = el primero que no sea el principal |
| `x`, `y`, `ancho`, `alto` | el lugar **relativo al monitor**, de 0 a 1 (de entrada, el monitor entero) |
| `absoluta` | `{x, y, ancho, alto}` en píxeles desde la esquina del monitor, solo si hacen falta píxeles exactos; si no entran en el monitor se usa la relativa |
| `pantallaCompleta` | ocupa el monitor entero |
| `encima` | siempre encima de las demás ventanas |

**Relativo para sobrevivir a la resolución**: «la mitad izquierda» sigue siendo la
mitad izquierda en un 4K o en un 1080p.

### Una ventana madre por monitor

Aplicar **no** abre una ventana del sistema por cada cosa: arma, en cada monitor
que usa, **una sola ventana sin marco** (a pantalla completa si la distribución
ocupa el monitor entero; si no, del tamaño del rectángulo que encierra sus
ventanas, con negro entre ellas) y adentro dibuja cada ventana de la distribución
como un rectángulo con su vista (la misma `VistaCosas` de las ventanas sueltas).
Fue la idea del usuario y se eligió por esto:

- **nada que se pueda mover, agrandar o cerrar a mano**: no hay marco, ni barra,
  ni bordes; Cmd+W/Alt+F4 se rechazan y si el sistema la corre, vuelve. Lo que
  muestra y dónde lo cambia **solo** el menú Pantallas o el MCP;
- **posiciones exactas**: el gestor de ventanas no reacomoda rectángulos internos
  (con N ventanas sueltas sin marco, macOS a veces las corre);
- **un contexto de render y una superficie por monitor**, no N (menos GPU y menos
  compositor);
- **cambiar de distribución no abre ni cierra ventanas**: el id de la ventana
  madre es el del monitor, así que se queda y cambian sus rectángulos
  (`ListaConClave`: aplicar dos veces lo mismo no avisa nada);
- cada monitor con su ventana respeta **su escala y su frecuencia** (una ventana
  que cruzara monitores no podría).

Lo que de verdad necesite su propia ventana del sistema (algo que se captura por
ventana) sigue siendo una ventana suelta (`output_window`), que no es parte de una
distribución. En Wayland, donde un programa no puede ubicar ventanas, la madre va a
pantalla completa en su monitor (los rectángulos se estiran a él).

Aplicar deja **exactamente** lo de la distribución: las ventanas sueltas se
cierran. Lo fijo de «Pantallas conectadas» (`monitor_asignar`) no se toca; si
comparte monitor con la distribución, se avisa (se taparían).

**Un monitor que no está**: se avisa y su ventana va al que haya (el primero que
no sea el principal; si no, el principal), sin dejar de aplicar el resto. Cuando
aparece (o se desenchufa otro), lo aplicado se vuelve a ubicar solo.

**Lo aplicado se recuerda**: al reiniciar (o al volver la luz) vuelve la marcada
«Al abrir el evento» (`alAbrir`, una sola) o, si no hay, la que estaba aplicada.

### Salida de emergencia

No tienen barra ni botones, así que hay estas maneras de sacarlas (la
distribución queda guardada):

- **Control+Esc** (⌃Esc; también ⌘Esc) en la Mac y **Mayús+Esc** en Windows y
  Linux, desde cualquier ventana de la app (en Windows Ctrl+Esc abre el menú
  Inicio). También **Ctrl+Shift+F12**, para teclados con las F libres;
- al **mover el mouse** sobre la distribución aparece arriba a la derecha
  «Salir de la distribución» con la tecla; a los 3 s quieto se va (sin el
  mouse encima no se ve nada en la salida);
- Pantallas → Distribuciones → **«Cerrar las ventanas de la distribución»**;
- por MCP, `pantallas_distribucion_cerrar`.

### A mano

**Pantallas locales** tiene dos sub-pestañas: **Monitores** (qué va fijo en cada
monitor) y **Distribuciones** (donde se crean y se editan). La sección tiene la lista (doble clic o «Aplicar»), «Guardar la actual» (lo que
hay puesto ahora: la madre de cada monitor y las ventanas sueltas), «Plantilla»
(mosaico 2×1, mosaico 2×2, una por monitor, programa + previo + multivista) y
«Vacía». La elegida se edita con un **esquema de los monitores** como están
puestos: cada ventana es un rectángulo que se arrastra (y se agranda desde la
esquina); al soltar va al monitor donde cae su centro. Abajo, por ventana: nombre,
qué muestra, monitor, pantalla completa, encima, quitar. Si la elegida está
aplicada, cada cambio se ve en el acto.

### Por MCP

`pantallas_distribuciones_listar`, `pantallas_distribucion_crear`, `_editar`,
`_aplicar`, `_capturar`, `_borrar` y `_cerrar`. Los monitores con su geometría los
da `monitor_listar`; lo que se puede mostrar, `catalogo_listar {"donde":"monitor"}`.

Las dos escenas de remotos lado a lado en el monitor 2, y aplicarla ya:

```json
{"nombre": "Remotos lado a lado", "aplicar": true, "ventanas": [
  {"nombre": "Remotos A", "cosas": ["escena:remotos-a"], "monitor": "2", "x": 0,   "y": 0, "ancho": 0.5, "alto": 1},
  {"nombre": "Remotos B", "cosas": ["escena:remotos-b"], "monitor": "2", "x": 0.5, "y": 0, "ancho": 0.5, "alto": 1}
]}
```

Programa a pantalla completa en el 2 y la multivista en el 3, que se abra sola con
el evento:

```json
{"nombre": "Sala", "alAbrir": true, "ventanas": [
  {"cosas": ["programa"], "monitor": "2", "pantallaCompleta": true},
  {"cosas": ["multiview:principal"], "monitor": "3", "pantallaCompleta": true}
]}
```

Desde una plantilla, y después mover una ventana (si está aplicada, se mueve en el
acto):

```json
{"nombre": "Control", "plantilla": "programa-previo-multiview", "monitor": "3"}
```
```json
{"distribucion": "Control", "indice": 3, "ventana": {"x": 0, "y": 0.6, "ancho": 1, "alto": 0.4}}
```

Una fuente suelta (un invitado) y el padrón al costado, con píxeles exactos:

```json
{"distribucion": "Control", "agregar": {"cosas": ["video:guest:1"], "monitor": "3",
  "absoluta": {"x": 1280, "y": 0, "ancho": 640, "alto": 360}}}
```

### Una distribución como contenido de un monitor

Una distribución guardada también es **una cosa más del catálogo**
(`distribucion:<id>`, grupo `distribucion`), como una escena o una página: se
puede poner en un monitor desde **Monitores** (o con `monitor_asignar`) y en una
ventana suelta. Se dibuja **entera** en ese lugar: sus ventanas como rectángulos,
cada una con su vista en vivo (`controls/VistaDistribucion.qml`), en la
proporción del rectángulo de los monitores que usa (con un solo monitor, su
lugar relativo a él). Las piezas las arma el modelo
(`DistribucionesModel::paraCatalogo`) y el catálogo las republica cuando la
distribución se edita, se renombra o cambian los monitores; borrada, el monitor
que la mostraba dice «ya no existe» y no se manda otra cosa.

**Una distribución nunca muestra otra** (ni a sí misma): el modelo no acepta
`distribucion:<id>` en sus ventanas, el selector del editor no las ofrece, y lo
que venga igual (un archivo editado a mano, «Guardar la actual» con una ventana
suelta que muestra una) se saltea. No viaja a una TV de la red.

### Elegir qué mostrar: el selector con búsqueda

Con muchas escenas, invitados, páginas y distribuciones, una lista desplegable
ya no se puede usar. Donde se elige qué mostrar —un monitor, una ventana de una
distribución, una TV— se abre un **modal** (`controls/SelectorCosas.qml`) con un
cuadro de búsqueda, botones por tipo (con cuántas coinciden en cada uno) y una
**vista previa** de la elegida: una escena, un video o una multivista en vivo;
una página o un panel en miniatura (se arman al tamaño de una pantalla y se
achican, sin poder tocarlos); una distribución, su esquema
(`controls/EsquemaDistribucion.qml`). La vista en vivo se arma un momento
después de elegir y en un `Loader` asíncrono: bajar con las flechas no arma una
página por fila.

Todo lo filtra el modelo: `pantallas/BuscadorCatalogo` es un
`QSortFilterProxyModel` sobre el **mismo** catálogo (nada se recorre en QML; la
lista es una `ListView`, que solo arma las filas que se ven). Busca todas las
palabras, sin tildes ni mayúsculas, en el título, el tipo y el id, con un rebote
corto; filtra por tipo, por dónde va (`monitor` / `red`) y saca los tipos que
ese selector no ofrece. Lo elegido también es del modelo (`elegido`, `actual`):
si otro operador o el MCP la renombra o la borra mientras está abierto, la vista
previa cambia sola. Teclado: escribir busca, ↑/↓ mueven, Enter acepta.

Por MCP es lo mismo: `catalogo_listar` acepta `buscar` (las mismas reglas,
`BuscadorCatalogo::coincide`) y `tipo`, y cada cosa trae su `tipo`:

```json
{"donde": "monitor", "tipo": "distribucion"}
```
```json
{"donde": "monitor", "buscar": "remotos sala"}
```

y después `monitor_asignar {"monitor": "2", "cosas": ["distribucion:<id>"]}`.

Test: `test_pantallas_catalogo` (la búsqueda con 3700 cosas: palabras, tipos,
dónde va, cuentas, lo elegido) y `test_pantallas_distribuciones` (sección 8: la
distribución en el catálogo, sus piezas, en un monitor, nunca adentro de otra).

## Lo que falta

- **El programa en vivo ya está**, con una salvedad. `/cast/` es la página del
  invitado sin las partes de invitado: entra por `/ws` con un token que acuña
  `/api/v1/cast-link`, no publica nada y muestra lo que le baja, a pantalla
  completa. El enlace va por **HTTP y al puerto 8787** (no al de HTTPS): un
  televisor no tiene dónde aceptar nuestro certificado propio.

  **Una pantalla no es un invitado.** Entra por `/ws?pantalla` (el token en el
  primer mensaje: docs/arquitectura/06-canal-web.md) y queda
  *fuera* de la sala: no tiene nombre, no aparece en la lista, no pasa por el
  lobby, no ocupa un lugar de invitado y no puede escribir en el chat.

  Y **no puede mandar audio ni video**. Eso no depende de que la página se
  porte bien: el token viaja hasta el televisor y lo puede tener cualquiera, así
  que alcanza con abrir esa URL en otra máquina. Lo que lo garantiza es el
  servidor, en tres capas:

  1. `SignalingServer::soloRecibe` le mira el SDP al offer y **corta la
     conexión** si alguna pista ofrece subir. Callarse no sirve: en SDP, una
     sección sin dirección es `sendrecv`, y eso también se rechaza. Tiene su
     propio test (`test_pantalla`), porque es *la* garantía de que un televisor
     no sea un micrófono abierto en la sala.
  2. De sus mensajes solo se miran tres: `offer`, `ice` y `ping`. Un `chat` se
     descarta y queda en el registro — sin cortar la conexión, que sigue viva.
  3. Su ruta de medios es `backstage` sin preview: recibe el programa y lo que
     llegara a subir no va a ningún lado.

  Sobre el retardo: con el reproductor de fábrica del Chromecast (HLS/DASH, que
  va por segmentos) son 1 a 5 segundos. Por WebRTC son 100–300 ms. La perilla
  concreta es `RTCRtpReceiver.jitterBufferTarget` (antes `playoutDelayHint`, y
  la página pone las dos porque adentro de un televisor suele haber un Chrome
  viejo): cuántos ms retener antes de mostrar, 80 por defecto, ajustable con
  `?buffer=N`. Cerca de cero saca el colchón, al precio de que un hipo de red
  se vea como un salto. Y dos cosas que no son opcionales en un televisor:
  `<video autoplay muted playsinline>` —sin `muted` no arranca solo y ahí no
  hay nadie para hacer clic, así que el audio va en un `<audio>` aparte que se
  reintenta— y **H.264**, que estos aparatos decodifican por hardware.

  Con `?hud=1` la página muestra fps, pérdidas y el tamaño real del buffer: es
  lo que hay que mirar la primera vez, contra un televisor de verdad.

- **El cue `pantalla` del guion** sigue sin ejecutarse: ahora que existe el
  modelo, es conectarlo.
- **Aparatos sin pantalla.** Un Google Nest Mini aparece en la lista, acepta el
  protocolo **y hasta dice que DashCast está disponible**, pero no tiene dónde
  mostrar nada. O sea que `GET_APP_AVAILABILITY` no alcanza para distinguirlos.
  El TXT del mDNS trae un campo `ca` con las capacidades (un bit dice si hay
  salida de video); ese es el camino.
- **El primer casteo de verdad.** Con el id corregido, `GET_APP_AVAILABILITY`
  dice que sí en los dos aparatos de prueba, pero todavía no se mandó una URL a
  un televisor libre: el de prueba está con YouTube y no se pisa.

## La dirección corta

Un televisor que abre `/pantalla/` a mano, sin nada que mostrar, dice que espera y muestra un número de cuatro cifras. La
ventana tiene el mismo en `superficies[].numero` (sale del id que la página guarda, así no cambia al recargar) y con él se
le manda qué mostrar (`empujar`).

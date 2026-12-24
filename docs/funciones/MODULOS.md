# Módulos: prender y apagar secciones

En un equipo chico, lo que no se usa pesa igual: hilos, relojes, procesos, modelos y páginas.
**Configuración → Módulos** (o las herramientas `modulos_listar` y `modulos_poner`) apaga
secciones enteras. Apagada no es escondida: no se crea su página, no se registran sus
herramientas y no arranca su trabajo.

- **De fábrica está todo prendido.**
- **Vale desde el próximo arranque.** Se elige, queda «pendiente de reinicio» y se reinicia
  cuando convenga. Nada cambia con el programa andando ni en vivo.
- **Es de la máquina, no del evento** (`Config/modulos.json`): lo que se apaga depende de lo
  que aguanta el equipo.
- **Lo configurado no se borra.** Las cuentas, los plugins activos, los emparejamientos de la
  botonera y el lugar de las tarjetas quedan guardados y vuelven al prender el módulo.
- **Si el archivo falta, está roto o nombra un módulo que no existe, se prende todo** y queda
  un aviso.

No se pueden apagar: el motor, las escenas, las entradas, la mezcla, los invitados, la emisión,
la grabación, las salidas, el tablero, la configuración y el registro.

## Perfiles

| Perfil | Para qué | Apaga |
|---|---|---|
| `completa` | todo, como viene de fábrica | nada |
| `conferencia` | charla o entrevista con invitados, público y redes | agentes, asamblea, asistente, atención, micrófonos de mesa, personas, plugins, pruebas, tótems |
| `asamblea` | sesión con central, votación y pantallas | agentes, asistente, atención, carruseles, Facebook, micrófonos de mesa, plugins, pruebas, tótems, Twitch |
| `switcher` | mezclar, grabar y transmitir | todos los módulos |

Con cualquier otra combinación el perfil es «a medida».

## Los módulos

Apagar uno apaga los que dependen de él; prenderlo prende lo que necesita.

| Id | Depende de | Qué deja de andar al apagarlo |
|---|---|---|
| `youtube`, `twitch`, `facebook` | — | las consultas a la red de la cuenta y su chat; transmitir con la clave a mano sigue |
| `asistente` | — | el agente (del evento y de automatización), el modelo local, la voz en los racks, las herramientas de voz, traducción y subtítulos automáticos |
| `agentes` | `asistente` | los roles que atienden disparadores (los avisos siguen) |
| `personas` | — | los modelos de rostros no se cargan y nadie mira las cámaras |
| `totems` | `asistente`, `personas` | la página y las herramientas de los tótems |
| `atencion` | `asistente` | sus herramientas; sin asistente no hay quién atienda |
| `asamblea` | — | la página, sus herramientas y el seguimiento por micrófono |
| `publico` | — | la página y las herramientas de preguntas; la votación de la sala sigue |
| `prompter` | — | la página y sus herramientas |
| `plugins` | — | ningún proceso de Python, ni al arrancar ni a pedido |
| `microfonos` | `plugins` | el seguimiento de los micrófonos de la mesa (Bosch): la tarjeta, la franja de Trabajo y las herramientas `microfonos_*`; las `dcn_*` son de `asamblea` |
| `carruseles` | — | la tarjeta y sus herramientas |
| `qr` | — | la página y sus herramientas; los QR de los enlaces siguen |
| `botonera` | — | el servidor de Satellite; el gateway no deja entrar tablets ni navegadores de control |
| `pantallas_red` | — | la búsqueda en la red y la revisión de los televisores; los monitores de esta máquina siguen |
| `multiview` | — | la página y su herramienta |
| `historico` | — | la página y sus herramientas; la bitácora se sigue escribiendo |
| `pruebas` | — | la página y sus herramientas |

## Interfaz liviana

El botón **Interfaz liviana** de la misma sección pone tres ajustes juntos. Se pueden cambiar de
a uno en Apariencia:

| Ajuste | De fábrica | Liviana | Qué hace |
|---|---|---|---|
| `interfaz.efectos` | sí | no | el desenfoque y la sombra de las tarjetas. Apagado no se crean: quedan sobre un fondo casi opaco |
| `interfaz.precargarPaginas` | sí | no | arma las páginas en segundo plano al abrir. Apagado, cada una se arma la primera vez que se abre |
| `ui.previewWidth` | 1280 | 640 | el ancho de las vistas previas (pide reiniciar) |

Nada de esto cambia lo que sale al aire ni lo que se graba.

Aparte, en Video, está `video.previewDescansa` («El preview descansa si nadie lo mira»): apagado
de fábrica, y el botón no lo toca. Deja de componer el PREVIEW de cada salida mientras nadie lo
mira. El corte no pasa por esa composición, pero no está demostrado que no cambie nada al aire.

## Cómo está hecho

El catálogo es uno solo, `src/core/modulos/Modulos.cpp`: qué páginas, tarjetas y herramientas
son de cada módulo y de qué depende. `main.cpp` lo lee una vez, antes de armar nada, y el resto
pregunta `ba::modulos::prendido("totems")`.

| Quién pregunta | Qué hace con un módulo apagado |
|---|---|
| `ui/RielConfig` | la página no está en el catálogo: ni el riel, ni el MCP, ni las ventanas la conocen |
| `qml/Marco.qml` y `qml/Main.qml` | no crean ni precargan la página |
| `ui/DashboardModel`, `pantallas/Catalogo` | no crea ni ofrece la tarjeta; su lugar guardado se conserva |
| `mcp/McpCore::addTool` | no registra la herramienta; si alguien la pide, contesta qué módulo prender |
| cada área | no arranca sus relojes, hilos, procesos, red ni modelos |

| `ui/StudioViewModel` | no crea los modelos de `totems` ni de `pruebas` |

**Deuda.** Los ViewModels de los demás módulos apagados se siguen construyendo: otros los tienen
por referencia (el control a la asamblea, el chat a YouTube, la entrada sola por la cara a la
atención). Construidos no trabajan, pero ocupan memoria y su código sigue en el programa. Para
sacarlos hay que cortar antes esas ataduras.

## Una versión más chica

```bash
cmake -DBA_MODULOS_EXCLUIDOS="asistente;pruebas" …
```

O, con nombre e interfaz propios, `excluir` en su `version.json` ([Versiones](../desarrollo/VERSIONES.md)).

Los excluidos van siempre apagados y figuran como «No incluido en esta versión». Sus páginas, sus
paneles, las herramientas que son solo suyas y los modelos de `totems` y `pruebas` no se compilan, y
el paquete no lleva los componentes que solo usaban ellos. De fábrica no se excluye ninguno.

La tabla de qué archivo es de quién está en `cmake/BaModulos.cmake` (`ba_modulo`). El código que
nombra algo de un módulo pregunta con `#if BA_CON_TOTEMS` (`ConModulos.hpp`).

| Excluir | Deja afuera (Mac) |
|---|---|
| `asistente` | `ba-modelo` y llama.cpp: unos 73 MB; y los reconocedores de voz (sherpa-onnx) |
| `pruebas` | hinchada: 22 MB |

Los demás módulos no tienen componentes propios. El Python, los modelos de rostros, ONNX Runtime,
Chrome y Craft los usa también el núcleo (`cmake/BaModulos.cmake` dice quién), así que no se sacan.

### Agregar un módulo

1. Declararlo en el catálogo (el id es para siempre: está en el archivo de la gente y en el MCP).
2. Preguntar `prendido()` donde arranca su trabajo.
3. Declarar en `cmake/BaModulos.cmake` los archivos que son solo suyos. Una vista de un módulo dentro
   de una página del núcleo va en un `Loader` por archivo.
4. `test_modulos_tabla` revisa esa tabla; `test_modulos` y `test_modulos_app` revisan que lo declarado exista.

# Versiones especializadas

Este repositorio es la base: acá se desarrollan todas las funciones. Una versión especializada
(para dar clases, para una iglesia, para un acto) es **este mismo código más un archivo** que dice
cómo se llama, con qué ventana abre, qué módulos no trae y qué plantillas ofrece.

Una versión no copia ni edita código de la base. Por eso tomar lo nuevo es cambiar contra qué
commit se compila: no hay nada que fusionar.

## El archivo

`version.json`, que se pasa al compilar:

```bash
make paquete-linux VERSION_ARCHIVO=versiones/minima/version.json
cmake -DBA_VERSION_ARCHIVO=versiones/minima/version.json …
```

Sin eso se compila `versiones/completa`, el programa de siempre.

| Clave | Qué es |
|---|---|
| `id` | minúsculas, números y «-». Separa lo que cada versión deja en la máquina: el inicio con el sistema, la copia temporal, el acceso directo |
| `nombre` | el que se ve: las ventanas, los avisos, el cartel de carga, las Propiedades del `.exe`, la `.app` |
| `identificador` | el de macOS (`io.github.quien.que`) |
| `paquete` | cómo empiezan los archivos de `dist/` |
| `repositorio` | `dueño/nombre` en GitHub: el enlace del cartel de carga |
| `interfaz` | `operador`, una de `src/app/qml/interfaces/` (`Minima`) o un `.qml` al lado del archivo (`interfaz/Clase.qml`) |
| `excluir` | ids de [módulos](../funciones/MODULOS.md) que no trae. Opcional |
| `plantillas` | ids de escenario (`assets/idiomas/es/guias/escenarios`) de las plantillas que ofrece. Opcional: todas |
| `asistente` | con qué anda el asistente: `elegir` (la persona elige la primera vez, en el inicio) o un motor de `agent/AgentViewModel.cpp` (`local`, `claude-cuenta`…). Se instala y se prende solo; la elección vale para todos los proyectos de la instalación. Opcional: lo prende uno |
| `iconos` | carpeta con los mismos nombres que `assets/icons`; lo que falte sale de ahí. Opcional |

Las plantillas propias van en `plantillas/<idioma>/<nombre>/`, al lado del archivo, con la forma
de `assets/demo`. Una clave mal escrita o un id que no existe frena la configuración.

En el código y en las traducciones el programa se llama siempre «Broadcast Appliance»:
`ba::i18n::traducir` pone el nombre de la versión al entregar cada texto.

## Lo propio de cada versión

Cada tema tiene su lugar, así se trabajan en paralelo sin pisarse. Una función nueva va en la base; lo de acá
dice cómo la usa cada oficio.

| Tema | Dónde |
|---|---|
| El flujo de trabajo y los prompts del asistente | `versiones/<id>/asistente/<idioma>/` y `cmake/version/asistente.cmake` |
| La página web del evento ([cómo se hace](../funciones/EVENTO-WEB.md#la-página-propia-de-una-versión)) | `versiones/<id>/web/` y `cmake/version/web.cmake` |
| La ventana, el inicio y los pasos | `src/app/qml/interfaces/<Oficio>.qml`, `interfaces/trabajo/` e `interfaces/inicio/<Oficio>/` |
| Los plugins propios | `versiones/<id>/plugins/<plugin>/` y `cmake/version/plugins.cmake` |
| Las plantillas propias | `versiones/<id>/plantillas/<idioma>/<nombre>/` |
| El README y las capturas públicas | `versiones/<id>/lectura.<idioma>.md` y `versiones/<id>/docs/screenshots/` |

`src/app/CMakeLists.txt` incluye solo todo lo que haya en `cmake/version/`: ese archivo mira si la carpeta existe en
`BA_VERSION_DIR` y la instala. Sin la carpeta, la versión usa lo de la base. Las pruebas de cada tema van en
`tests/test_version_<tema>.py`.

`versiones/<id>/` se copia **entera** al repositorio de esa versión, que va a ser público: ahí no va nada que no sea libre.

## La interfaz

La ventana se arma con dos piezas:

- **`qml/Marco.qml`** es lo que cualquier interfaz necesita: el cierre con su pregunta, los avisos,
  las confirmaciones, la alarma, salir al aire, los atajos, los monitores, las ventanas sueltas y
  el reinicio. No dibuja ninguna página.
- **La interfaz** es un `Marco { }` con lo suyo adentro. `qml/Main.qml` es la del operador (el riel
  y todas las páginas). `qml/interfaces/Minima.qml` es la más chica: el programa, la escena que
  sigue, grabar y transmitir.

Para hacer una, copiar `Minima.qml` y cambiarla:

```qml
import QtQuick
import BA
import ".."            // Marco
import "../controls"   // GlassButton, Panel, Toggle…

Marco {
    id: win
    GlassButton { text: qsTr("Público"); onClicked: Studio.escenas.takeScene("Público") }
}
```

- Todo sale de `Studio`, igual que en la completa. **Una regla o una función nueva va en la base**,
  no en la interfaz: así la tienen todas.
- Las tarjetas (`cards/`) y los controles (`controls/`) andan en cualquier interfaz: lo que le piden
  a la ventana está en `Marco`.
- `showPage(i)` abre la página en su propia ventana. Una interfaz con páginas adentro lo redefine,
  como `Main.qml`.
- Lo que ocupe un borde se declara en `libreIzq`, `libreDer`, `libreArr` y `libreAba`: los avisos y
  la barra de mensajes lo esquivan.

Todos los `.qml` de la carpeta de la interfaz van en el programa, en `qrc:/qml/interfaces/`.

### Por pasos

La interfaz de cada oficio es `qml/interfaces/Guiada.qml` con sus pasos: a la izquierda lo que hay
que hacer, en orden; en el medio, solo lo de ese paso; abajo, siempre a mano, avanzar, grabar y
transmitir. Lo demás del programa queda en «Avanzado». Un oficio nuevo es un archivo corto:

```qml
Guiada {
    pasos: [
        { titulo: qsTr("Preparar"), ayuda: qsTr("Sumá los materiales."),
          piezas: [ { que: "control:PanelDocumentos", titulo: qsTr("Materiales") } ] }
    ]
}
```

`que` es una pieza que ya existe: `control:<Panel>`, `tarjeta:<Nombre>`, `pagina:<id>`, `programa` o
`escenas`. `tests/test_versiones.py` revisa que cada versión traiga las que muestra.

### El inicio

Con `inicio` en la interfaz, la versión abre en una pantalla propia (`qml/interfaces/Inicio.qml`):
las plantillas de su `version.json`, los proyectos guardados y el asistente, con los colores, la
letra y la ilustración del oficio. Elegir una plantilla crea el proyecto y lo abre; la app se
reinicia con él (`--evento-elegido`) y va derecho a la pantalla de trabajo. No aparece si hay algo al aire o
si se vuelve de una caída. «Volver al inicio» la trae de nuevo.

Cada oficio trae sus `temas` (el primero es el de fábrica): nueve colores y su propia ilustración. Se
elige con los círculos del inicio o de los pasos, pinta la ventana entera (`Theme.tema`) y queda
guardado para todos los proyectos de esa instalación (`Config/interfaz-equipo.json`). La versión
completa no tiene tema: sigue con el oscuro de siempre. Por eso, en lo que comparten, un velo claro
va con `Theme.velo(…)` y la letra sobre un color con `Theme.sobre(…)`, nunca blanco a mano.

La primera vez, el inicio pide elegir con qué anda el asistente: Claude o Antigravity, cada uno con la
cuenta de la persona, y en «Avanzado» OpenCode o una clave de API. El programa instala y corre el
programa oficial de cada servicio sin modificarlo y la persona inicia sesión ahí: nunca se le piden ni
se le guardan las credenciales de su cuenta.

### La pantalla de trabajo

`trabajo` dice qué ve ese oficio mientras trabaja (`qml/interfaces/Trabajo.qml`): el programa en grande,
las piezas de los costados (`qml/interfaces/trabajo/`), el pedido al asistente y un botón principal que
hace lo que toca (empezar, pasar la lámina, repetir, cerrar la votación). Los `pasos` quedan en
«Preparar». Una pieza nueva es un archivo de esa carpeta, que solo dibuja lo de `Studio`.

Los archivos están en `qml/interfaces/inicio/` y al programa van solo los de su oficio:
`<Interfaz>/<tema>.jpg` (1040×1864 al costado, o 2560×660 arriba con `ancha: true`), una
`<Interfaz>/plantilla-<escenario>.jpg` (864×384) por plantilla más `plantilla-blanco.jpg`, y las letras
(OFL). Las imágenes de un oficio van todas en el mismo estilo, sin textos ni logos, y las portadas son
oscuras y tranquilas donde va el título (arriba, o a la izquierda si es ancha), que se escribe en blanco.
Que estén todas lo revisa `tests/test_versiones.py`.

## Las versiones que hay

Los nombres son una familia: «Our» y lo que se hace, en inglés y en una palabra. El repositorio lleva el
mismo nombre en minúsculas. La carpeta `versiones/<id>` y el código siguen con el oficio en español.

| Versión | Nombre | Para | Plantillas |
|---|---|---|---|
| `maestros` | OurClass | clases en el aula y a distancia | clase híbrida, clase grabada, taller, webinar |
| `iglesias` | OurWorship | misas, cultos, celebraciones | misa, culto, casamiento, ceremonia |
| `gobierno` | OurCouncil | sesiones, comisiones, audiencias, actos de gobierno | sesión deliberativa, comisión, audiencia pública, acto |
| `reuniones` | OurMeet | reuniones de trabajo | reunión chica, reunión híbrida, directorio, presentación a un cliente |
| `asambleas` | OurAssembly | sindicatos, clubes, cooperativas, consorcios | asamblea con votación, asamblea remota, consorcio |
| `conferencias` | OurSummit | charlas, paneles, webinars, lanzamientos | conferencia, panel, webinar, lanzamiento |
| `actos` | OurCeremony | colaciones, aniversarios, actos escolares | acto, colación |
| `creadores` | OurShow | juegos y podcasts | juegos, entrevista, charla con el chat |
| `deportes` | OurMatch | partidos y torneos | deportivo, torneo |
| `senaletica` | OurSigns | pantallas y carteles de un lugar | señalética, menú, sala de espera |

## El repositorio de una versión

Tiene README en inglés (`README.md`) y en español (`README.es.md`). El marco común está en
`versiones/plantilla/lectura.<idioma>.md` y lo propio, en `versiones/<id>/lectura.<idioma>.md`: el lema, la
bajada y el cuerpo. El nombre no se escribe: `{{nombre}}` y `{{corto}}` salen de `version.json`.

En la lectura, cada función es un renglón `- (icono) **Título.** Texto`: sale como ficha, con el icono de
`versiones/plantilla/iconos/` (de Lucide) en los colores de la versión. Los dos idiomas llevan los mismos, en el mismo
orden. La tabla de plantillas toma las ilustraciones en el orden de `version.json`. `{{trabajo}}` y `{{temas}}` dicen
dónde van esas imágenes.

Las capturas son del programa andando, no dibujos: `versiones/<id>/docs/screenshots/<idioma>/`, con `splash`
(la pantalla de carga), `start` (el inicio), `work` (trabajando), `themes` (los temas) y `page` (la página del
público), en `.jpg`. Con ellas, `tools/generar/portadas_github.py` hace las imágenes del README: el encabezado, el GIF
que recorre el programa, la pantalla en uso y los temas. No se guardan acá (pesan) sino en cada repositorio derivado,
en `docs/art/`: si cambia una captura, un lema o un color, se corre antes de `tools/derivados.py`. Si no se corre, quedan
las que había.

La página de inicio de la organización es el repositorio `.github`: sale de `versiones/portada/` con
`tools/derivados.py --portada <carpeta>`. Las frases de las tarjetas están en `versiones/portada/tarjetas.json`.

La pantalla de carga de cada versión sale sola: la imagen es `src/app/qml/interfaces/inicio/<Oficio>/carga.jpg`
(640 × 840), y los colores, las letras y el lema, los de `<Oficio>.qml` (`lema`, o si no `bajada`). Para mirarla
sin captura de pantalla: `BA_CARTEL_PNG=archivo.png`.

`versiones/plantilla/` es el repositorio entero, para copiar:

| Archivo | Qué es |
|---|---|
| `version.json`, `interfaz/` | lo de arriba |
| `BASE` | una línea: el tag, el commit o la rama de la base con la que se compila |
| `.github/workflows/build.yml` | llama a `compilar.yml` de la base (`workflow_call`): arma el `.zip` de Windows y el `.dmg` de Mac con este `version.json` |

**Nada corre solo.** Se compila a mano: Actions → Build → Run workflow, y ahí se elige Windows, Mac o los dos y
si se arma el release (`no`, `draft` o `publish`). Sin release, los archivos quedan 7 días en la página de la
corrida. La completa tiene el mismo botón en este repositorio (Actions → Compilar y publicar). Un tag que ya tiene
release no se pisa: la corrida se frena antes de compilar.

Para pasar una versión a una base nueva se cambia `BASE` (o `--base`, abajo). En la casilla «base» del botón se
puede probar otra sin cambiarla.

Los de la tabla los arma y los pone al día `tools/derivados.py` a partir de `versiones/<id>/`, todos
juntos. La carpeta de la base manda: lo que se edite en el derivado se pisa, salvo `BASE`.

```bash
tools/derivados.py --lista
tools/derivados.py --destino ../derivados --subir              # cambió versiones/<id>/ o la plantilla
tools/derivados.py --destino ../derivados --base v2.3.0 --ci v2.3.0 --subir --compilar
```

Un cambio en el código de la base llega a cada repositorio cuando se le cambia `BASE`.

La base es pública, así que no hacen falta claves entre repositorios.
**Lo que no sea libre no va en estos repositorios ni en el paquete**: son públicos y GPL-3.0.

**hinchada**, el probador del módulo `pruebas`, es otro repositorio
([broadcast-appliance/hinchada](https://github.com/broadcast-appliance/hinchada)): `make deps-*` lo compila en
el commit fijado en `mk/versiones.mk` (`HINCHADA_COMMIT`). De lo que solo usa un módulo excluido
(hinchada, llama.cpp) no se baja nada.

Para probar en la máquina propia, con el repositorio de la versión al lado de este:

```bash
make app VERSION_ARCHIVO=../mi-version/version.json BUILD_DIR=build/mi-version
```

Para Windows, desde la Mac o en la PC de pruebas, sin GitHub
([compilacion.rst](compilacion.rst)):

```bash
make versiones-windows VERSIONES=minima                      # Docker: dist/…-windows-x64-prueba.zip
BA_NOTEBOOK=usuario@ip tools/ci/compilar-en-notebook.sh versiones minima
```

Todas van en el mismo build: de una versión a la otra se vuelve a compilar solo lo que cambia.

# macOS (Apple Silicon) — cómo compilarlo y probarlo

Validado el 2026-09-30 en una Mac Apple Silicon con macOS 26.5, Xcode 26.6 y
CMake 4.4 (Homebrew): compila todo el árbol, pasan los tests (`ctest`), el
bundle portable se verifica y el sistema completo levanta (ver "Qué está
probado" al final). Cada paso deja un log; si algo sale mal, el final de ese
log dice qué fue (se indica abajo cuál).

## 1. Requisitos (una sola vez)

- macOS 13.3 o más nuevo, en una Mac con Apple Silicon (M1 en adelante).
  (13.3 lo pide el ONNX Runtime oficial de arm64.)
- **Xcode completo** (App Store; las Command Line Tools solas no alcanzan:
  libobs en macOS solo compila con el generador de Xcode). Si `xcode-select`
  sigue apuntando a las Command Line Tools, el Makefile usa
  `/Applications/Xcode.app` solo (no hace falta `sudo xcode-select -s`). La
  licencia sí hay que aceptarla una vez: `sudo xcodebuild -license accept`.
- Herramientas de build con Homebrew (solo para compilar; nada de esto viaja
  en el bundle):
  ```bash
  brew install cmake ninja meson pkg-config make
  ```
  (`make` instala `gmake`, GNU make 4: el de macOS es 3.81 y el build de los
  módulos LSP no anda con él. El Makefile del proyecto sí anda con el de macOS.)

## 2. Traer el código

```bash
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
git checkout macos-port
python3 -m venv .venv
```

## 3. Dependencias (`make deps-macos`)

```bash
make deps-macos
```

Baja (con hash) y compila en `extern/` todo lo de terceros:

| Qué | De dónde | Log si falla |
|---|---|---|
| libobs 31 + plugins (cámara, pantalla, audio, VideoToolbox, x264, RTMP...) | fuente del tag fijado + obs-deps oficiales de macOS arm64, con Xcode (`tools/deps/obs-macos.sh`) | `extern/.build-obs-macos.configure.log` / `.build.log` |
| Qt 6.8.3 (macOS) | aqtinstall en `extern/qt6-host` | la salida de make |
| libwebrtc M123 (macOS arm64) | Shiguredo, mismo tag que Linux/Windows | la salida de make |
| mbedTLS, nlohmann, libsamplerate, Argon2, lwIP, CLAP, cloudflared (darwin-arm64) | como en Linux | la salida de make |
| libmicrodns (buscar televisores por mDNS) | fuente fijado por commit (`tools/deps/ndi-src.sh`) | la salida de make |
| WordCraft, DeckCraft, GridCraft (Word, PowerPoint y planillas a PDF; su MCP) | `make deps-craft-mac`: los zip oficiales de la herramienta de línea de comandos (hash fijado), solo Apple Silicon (`lipo -thin arm64`), ~160 MB (`tools/deps/craft.sh mac`) | la salida de make |
| Tipografías de texto (gráficos y rótulos) | `make deps-fuentes-texto`: los paquetes del espejo de LibreOffice, con el sha256 de su `download.lst` (`tools/deps/fuentes-texto.sh`) | la salida de make |
| ONNX Runtime + modelos (reconocer caras), **opcional** | `make deps-rostros` (baja el de macOS arm64 solo) | la salida de make |
| Módulos LSP (rack de audio), **opcional** (con `gmake`) | fuente oficial + cairo/fontconfig/freetype estáticos (`tools/deps/lsp-macos.sh`) | `extern/.build-lsp-macos/lsp-build.log` |

La primera vez tarda (libobs ~10-20 min en un M1). Si LSP falla, `deps-macos`
sigue igual: el rack de audio funciona sin los módulos LSP (analizador y
generador sí).

## 4. Compilar y correr los tests (`make compilar`, `make probar`)

```bash
make compilar
make probar
```

Configura con Ninja, compila todo y corre `ctest` (`make macos` hace los dos). Esperado: todos los tests
pasan o se saltean (los que necesitan red o SDK externos). Si algo no compila,
las primeras líneas con `error:` de la salida dicen qué.

## 5. Bundle portable y la .app (`make app`)

```bash
make app-mac-de-cero   # release/ y dist/BroadcastAppliance.app de cero (paso suelto: release-macos)
```

Arma `release/` con el mismo layout que Linux (`BroadcastAppliance`,
`bin/64bit/`, `obs-plugins/64bit/`, `data/`) y lo verifica con
`tools/deps/check-portable-macos.sh`: cada binario solo puede depender de
macOS o de lo que viaja adentro, cada ejecutable tiene que resolver sus
`@rpath` con sus propios rpath, y todos tienen que estar firmados (ad-hoc).
Al final escribe `manifest.json` (la verificación de integridad del launcher).

### Para probar mientras se programa: `make app`

`make app-mac-de-cero` arma todo de cero (borra `release/` y la .app): unos 2,5
minutos. Para probar un cambio, `make app` hace lo mismo sin
borrar nada y tarda unos 14 segundos sin cambios (si `build/` no está configurado, por ejemplo en un worktree nuevo, lo configura primero):

- firma solo los binarios nuevos o cambiados, en paralelo
  (`tools/deps/firmar-macos.sh`, con su cache en `build/firmas-*.txt`);
- les devuelve su fecha de modificación después de firmarlos, así la
  instalación siguiente no los vuelve a copiar;
- revisa con `check-portable-macos.sh` solo lo que se acaba de firmar;
- copia a la .app solo lo que cambió (rsync);
- el manifest reusa los hashes de lo que no cambió (`build/manifest-app-macos.txt`).

Si algo se ve raro, `make app-mac-de-cero` lo rehace de cero.

## 6. Probarlo

Primero el motor solo, sin interfaz (arranca libobs, codifica y graba 4 s):

```bash
cd release && ./bin/64bit/ba-app --engine-selftest
```

Esperado: `autotest del motor: OK`. Después, la app completa:

```bash
cd release && ./BroadcastAppliance
```

La primera vez macOS pide permisos (cámara, micrófono y, si agregás una
captura de pantalla, **Grabación de pantalla** en Ajustes → Privacidad y
seguridad). Al conceder el de pantalla hay que reabrir la app.

Qué mirar:

1. Que abra la interfaz y el preview muestre video.
2. **Entradas**: que aparezcan las cámaras de la Mac (`macos-avcapture`).
3. **Audio**: micrófono (`coreaudio_input_capture`) con medidores; rack de
   audio (si compiló LSP, abrir el editor de un módulo: ventana Cocoa).
4. **Sala de invitados**: entrar desde otra máquina o el celular; video y audio
   del invitado (libwebrtc real en macOS).
5. Grabar 10 s y transmitir a un destino de prueba (VideoToolbox H.264 por
   hardware aparece como codificador).

Sin interfaz (por SSH, o para probar el gateway y el motor solos):

```bash
cd release && BA_GATEWAY_PIN=123456 ./BroadcastAppliance --no-recovery-ui --app-arg=--no-ui
```

Logs: `release/Logs/` (`launcher.log`, `app.log`, `gateway.log`) y la salida
de la terminal.

## Los datos, al lado de la .app (no adentro)

La configuración, los registros, las grabaciones, los modelos bajados y las credenciales van en
**`<carpeta de la app>/BroadcastAppliance Datos/`**, no dentro de `BroadcastAppliance.app`
(`ba::platform::dataRootFor`). Escribir adentro de la .app rompe el sello de su firma: macOS la vuelve a
verificar entera («Verificando Broadcast Appliance…», varios GB) y deja de reconocer su identidad para los
permisos de cámara y micrófono. Con los datos afuera, la .app queda sellada mientras se usa
(`codesign --verify --strict` da «valid on disk»).

- La primera vez, el launcher muda a la carpeta nueva lo que versiones anteriores dejaron adentro
  (`src/launcher/Datos.cpp`) y siembra `Graficos/` y `Extensiones/` de fábrica (sin pisar lo editado).
- Sigue siendo portable: se llevan las dos cosas juntas (la .app y su carpeta de datos).
- Windows y Linux no cambian: datos y programa en la misma carpeta portable.

**Firma con identidad fija.** `tools/firma-local.sh` crea una vez el certificado autofirmado «BA Desarrollo
local» (en el llavero, sin cuenta de Apple). Firmada con él, la identidad de la app no cambia entre
compilaciones y macOS recuerda los permisos. Sin el certificado se firma ad-hoc, como antes.

## 7. Publicar en GitHub (`make publicar`)

El CI de GitHub corre **solo a mano** (Actions → CI → Run workflow). Lo normal
es armar y subir desde una máquina propia, con un solo comando:

```bash
make publicar
```

Hace todo: chequea (sin cambios sin commitear, commit subido a GitHub), arma
Linux y Windows en Docker (`tools/ci/compilar-en-docker.sh`: Ubuntu 24.04
x86_64, con Rosetta en una Mac), el `.dmg` si es una Mac, y sube todo a un
release de GitHub verificando tamaño y sha256 (`tools/publicar.sh`).

Por partes: `make paquete-linux`, `make paquete-windows`, `make paquete-mac`
(o los tres con `make paquetes`) y `make subir`. Cada archivo de `dist/` lleva al lado su `.sha256` y un
`.commit` con el commit del que salió: `make subir` no sube nada que no sea del
commit actual. El release sale del commit (`v<versión>-<commit>`): desde
`master` queda como "Latest"; desde otra rama, como pre-release. `TAG=...` elige
otro release y `FORZAR=1` saltea los controles.

En la Mac, los tests de Windows corren bajo Wine sobre Rosetta y alguno falla
sin que el programa ande mal (en el CI pasan): `make publicar` lo avisa y sigue.

## Qué está probado (2026-09-30)

- `make macos`: compila todo (núcleo, launcher, gateway con libwebrtc real,
  `ba-app` con Qt y libobs, `ba-grafico`, `ba-sources`, `ba-mcp`) y pasan los
  67 tests de `ctest` (se saltea solo el de integración del gateway, que pide
  red). Incluye `test_webrtc_loopback` (libwebrtc real), los de procesos
  cruzados y los del rack de audio contra los módulos LSP reales.
- `make release-macos`: el bundle pasa `check-portable-macos.sh` y el manifest.
- `ba-app --engine-selftest` desde el bundle: libobs arranca, carga los
  plugins y `ba-sources`, graba 4 s; VideoToolbox (H.264/HEVC por hardware)
  aparece entre los codificadores.
- El launcher: integridad OK, lanza B y A, la sala (HTTPS 8789) y la consola
  (8788) responden, y el cierre ordenado pasa por los canales de control.
- La interfaz Qt/QML abre y dibuja (`ba-app` sin `--no-ui`).

## Qué falta o no está probado

- A mano, con cámara/micrófono reales: entradas, rack de audio con el editor
  Cocoa de LSP, invitados desde otra máquina, emisión RTMP.
- La primera vez que se ejecutan binarios recién firmados, macOS los analiza
  y el arranque puede tardar bastante más (se vio una vez: el launcher no
  encontró el canal de A y lo cerró con SIGTERM). No se volvió a reproducir.
- **NDI** apagado en macOS por ahora (falta FFmpeg de obs-deps-macos para
  libNoIDea; en Linux y Windows anda). La búsqueda de Chromecast por mDNS sí
  compila (libmicrodns desde el fuente), sin probar contra un televisor.
- Video entre procesos: se usa el camino de CPU (común a todas las
  plataformas). El de GPU sin copia (IOSurface) es una mejora posterior.
- **Firma**: ad-hoc, alcanza para correr en la Mac donde se compila. Para
  distribuir a otras Macs hace falta Developer ID + notarización (decisión D8
  del plan multiplataforma) y empaquetarlo como `.app` dentro de un `.dmg`.
- La app todavía no es un `.app`: se abre desde la terminal o con doble clic
  en `BroadcastAppliance` (abre una Terminal).
- En GitHub: Actions → Compilar y publicar (`.github/workflows/compilar.yml`), solo a
  mano: arma el `.dmg` en una Mac del servicio y, si se le pide, el release.

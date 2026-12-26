<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/icons/logo.png">
    <img alt="Broadcast Appliance" src="assets/icons/logo-claro.png" width="480">
  </picture>
</p>

[English](README.md) · **Español**

<h1 align="center">Broadcast Appliance</h1>

<p align="center">
  <strong>Un estudio de producción en vivo que manejás pidiendo lo que necesitás.</strong><br>
  Cámaras, invitados, gráficos, sonido, grabación y transmisión en un programa libre, desde una carpeta que llevás con vos.
</p>

<p align="center">
  <a href="#"><img alt="Beta" src="https://img.shields.io/badge/estado-beta-orange?style=flat-square"></a>
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/broadcast-appliance/broadcast-appliance?style=flat-square&label=release&color=ff6a2b"></a>
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/broadcast-appliance/broadcast-appliance/total?style=flat-square&label=descargas&color=2ea44f"></a>
  <a href="#licencia"><img alt="License" src="https://img.shields.io/badge/licencia-GPL--3.0-blue?style=flat-square"></a>
  <br>
  <img alt="Windows" src="https://img.shields.io/badge/Windows-0078D6?style=flat-square&logo=windows&logoColor=white">
  <img alt="macOS" src="https://img.shields.io/badge/macOS-000000?style=flat-square&logo=apple&logoColor=white">
  <img alt="Linux" src="https://img.shields.io/badge/Linux-FCC624?style=flat-square&logo=linux&logoColor=black">
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/broadcast-appliance/broadcast-appliance/actions/workflows/ci.yml/badge.svg"></a>
</p>

«Armame un evento para mañana a las 19 con dos cámaras y un invitado remoto». Escribís eso, y el asistente incluido
prepara las escenas, revisa el sonido y te acompaña mientras estás en vivo. También podés hacer cada paso a mano: es
un estudio completo, y el asistente es una persona más en los controles.

## Qué podés hacer

- **Producir con varias cámaras.** Cámaras USB, de red, NDI y PTZ, escenas con transiciones, gráficos animados,
  teleprompter, códigos QR y repeticiones.
- **Sumar invitados con un enlace.** Entran desde el navegador con cámara y micrófono. Los ves en una sala de espera
  privada y elegís cuándo pasan.
- **Sonar bien.** Un mezclador con grupos, compresores, ecualizadores y limitadores en cada fuente, medición de
  volumen y un mezclador automático para cuando hablan varios.
- **Salir en vivo y quedarte con la grabación.** YouTube, Twitch, Facebook o cualquier servidor RTMP o SRT, varios a
  la vez.
- **Llevar una asamblea.** Integrantes en la sala y a distancia, bancas, quórum, orden del día, lista de oradores y
  votación, con los resultados en PDF.
- **Hacer participar al público.** Cada evento tiene su página web, con preguntas y votos desde el celular.
- **Subtitular y traducir en vivo.** En tu propia computadora, con modelos locales.
- **Manejarlo desde cualquier lugar de la sala.** Desde una tablet o un celular, un Stream Deck, o controladores MIDI
  y OSC.

Está hecho para seguir al aire: un supervisor reinicia lo que falla sin cortar la transmisión, y después de un corte
de luz todo vuelve como estaba.

## Diez versiones, un motor

El mismo estudio viene también en diez versiones, cada una para un trabajo, con su inicio, sus plantillas y su estilo.
Están en beta, como el estudio, y sus instaladores están en camino.

<table>
  <tr>
    <td width="50%"><img alt="OurClass" src="versiones/maestros/docs/screenshots/es/start.jpg"><br><strong>OurClass</strong><br>Clases en el aula y en casa</td>
    <td width="50%"><img alt="OurMeet" src="versiones/reuniones/docs/screenshots/es/start.jpg"><br><strong>OurMeet</strong><br>Reuniones de trabajo</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurCouncil" src="versiones/gobierno/docs/screenshots/es/start.jpg"><br><strong>OurCouncil</strong><br>Concejos, legislaturas y comisiones</td>
    <td width="50%"><img alt="OurWorship" src="versiones/iglesias/docs/screenshots/es/start.jpg"><br><strong>OurWorship</strong><br>Misas, cultos y celebraciones</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurAssembly" src="versiones/asambleas/docs/screenshots/es/start.jpg"><br><strong>OurAssembly</strong><br>Asambleas con votación</td>
    <td width="50%"><img alt="OurSummit" src="versiones/conferencias/docs/screenshots/es/start.jpg"><br><strong>OurSummit</strong><br>Conferencias y charlas</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurShow" src="versiones/creadores/docs/screenshots/es/start.jpg"><br><strong>OurShow</strong><br>Podcasts, juegos y vivos</td>
    <td width="50%"><img alt="OurMatch" src="versiones/deportes/docs/screenshots/es/start.jpg"><br><strong>OurMatch</strong><br>Partidos y torneos</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurSigns" src="versiones/senaletica/docs/screenshots/es/start.jpg"><br><strong>OurSigns</strong><br>Carteles en las pantallas de un lugar</td>
    <td width="50%"><img alt="OurCeremony" src="versiones/actos/docs/screenshots/es/start.jpg"><br><strong>OurCeremony</strong><br>Actos escolares y oficiales</td>
  </tr>
</table>

## Inicio rápido

1. **Bajá** el [último release](https://github.com/broadcast-appliance/broadcast-appliance/releases/latest): `.zip` para Windows,
   `.dmg` para macOS (Apple Silicon) o `.tar.gz` para Linux.
2. **Descomprimilo y abrí `BroadcastAppliance`.** No se instala nada en el sistema. En macOS la app no está
   notarizada: la primera vez, abrila una vez y después andá a **Ajustes del Sistema → Privacidad y seguridad** y elegí
   **Abrir igualmente**.
3. **Arrancá el asistente** en la página **Asistente** (✦ en el menú lateral), con tu cuenta o con un modelo local.
4. **Pedile tu primer evento**, o seguí el [manual del operador](docs/es/manual/README.md): te lleva a un primer vivo
   en diez minutos.

> [!WARNING]
> **Es una beta.** Cambia de una versión a otra y no se probó con todos los equipos. Antes de un evento importante,
> ensayá con los mismos equipos.

## Hasta dónde llega

| | |
|---|---|
| **Invitados a distancia** | Unos 60 en una MacBook y hasta 150 en una PC mediana ([cómo se midió](docs/hardware/README.md)). Una prueba integrada da el número de tu máquina. |
| **Asistentes** | Claude, Gemini, OpenCode o pi con tu cuenta, o modelos locales con llama.cpp y MLX. Más de 700 herramientas, por MCP. |
| **Idiomas** | Español, inglés, francés, portugués, ruso y chino. |
| **Sistemas** | Windows 10 (1809) o posterior, macOS 13.3 o posterior con Apple Silicon, y Linux. |

<details>
<summary><strong>Para los que quieren los detalles</strong></summary>

- **Video.** Motor propio sobre [GStreamer](https://gstreamer.freedesktop.org/). Cada entrada tiene su cadena de
  tarjetas: croma, color, recorte, PTZ digital, mejora de imagen y cualquier elemento de GStreamer de la instalación.
  La escena que entra sale al aire entera, cuando todas sus capas tienen imagen. Multiview, superresolución y unión
  de cámaras en panorámica.
- **Audio.** Un rack de [LSP Plugins](https://lsp-plug.in/) por fuente, un VCA por grupo, matriz de mezcla, EBU R128,
  calibración de sala, PFL, AFV y sincronía con los labios.
- **Desde internet.** Un túnel incorporado le da al evento una dirección pública, con el video por su propio relé
  TURN, sin tocar el router.
- **Pantallas.** Los monitores de la computadora y los televisores de la red (Chromecast), con distribuciones
  guardadas.
- **Personas.** Reconocimiento de caras, padrón con acreditación y tótems de registro.
- **Superficies de control.** Stream Deck, MIDI (X-Touch Mini, nanoKONTROL, Launchpad), OSC (TouchOSC, Open Stage
  Control) y los aparatos de Bitfocus Companion Satellite.
- **Bosch DCN Next Generation.** Micrófonos de banca, lista de oradores, asistencia y votación. Está probado contra un
  simulador, todavía no con una central de verdad.
- **Plugins.** Lo que el programa no trae, el asistente lo puede escribir como un plugin de Python.

</details>

## Documentación

| | |
|---|---|
| [Manual del operador](docs/es/manual/README.md) | Primer vivo, invitados, audio y problemas |
| [Guía del invitado](docs/es/manual/guia-del-invitado.md) | Una página para pasarle a quien participa |
| [Capacidad y hardware](docs/hardware/README.md) | Cuántos invitados a distancia, y con qué equipo |
| [Configuración de referencia](docs/es/configuracion.md) | Lo que se puede ajustar a mano |
| [Compilar, probar y empaquetar](docs/es/compilar.md) | Para quien desarrolla |
| [Arquitectura](docs/es/arquitectura.md) | Procesos, partes, estructura del repositorio y dependencias |
| [Cómo funciona cada parte](docs/funciones/) | Un archivo por función |
| [Todo lo demás](docs/README.md) | Planes, modelos locales e historia |

## Compilar desde el código

```bash
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
make deps        # las dependencias de terceros, fijadas; nada va al sistema
make compilar    # compila
make test        # los tests que toca lo que cambió
make app         # la app, lista para abrir en esta máquina
```

La [guía para compilar](docs/es/compilar.md) tiene las herramientas que hacen falta antes, cada plataforma y el
paquete portable.

## Contribuir

Los avisos de errores y los cambios son bienvenidos. Antes de mandar un cambio tienen que pasar `make compilar` y
`make test`, y también los chequeos del repositorio (`pytest -q`, con `requirements-dev.txt`).

## Licencia

El código propio del proyecto es software libre bajo [GNU GPL-3.0](LICENSE), titular **Jorge Ortega**. Las
dependencias de terceros conservan sus licencias: ver [Arquitectura](docs/es/arquitectura.md).

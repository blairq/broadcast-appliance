<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/icons/logo.png">
    <img alt="Broadcast Appliance" src="assets/icons/logo-claro.png" width="480">
  </picture>
</p>

**English** · [Español](README.es.md)

<h1 align="center">Broadcast Appliance</h1>

<p align="center">
  <strong>A live production studio you run by asking for what you need.</strong><br>
  Cameras, guests, graphics, sound, recording and streaming in one free program, from a folder you can carry.
</p>

<p align="center">
  <a href="#"><img alt="Beta" src="https://img.shields.io/badge/status-beta-orange?style=flat-square"></a>
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/broadcast-appliance/broadcast-appliance?style=flat-square&label=release&color=ff6a2b"></a>
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/broadcast-appliance/broadcast-appliance/total?style=flat-square&label=downloads&color=2ea44f"></a>
  <a href="#license"><img alt="License" src="https://img.shields.io/badge/license-GPL--3.0-blue?style=flat-square"></a>
  <br>
  <img alt="Windows" src="https://img.shields.io/badge/Windows-0078D6?style=flat-square&logo=windows&logoColor=white">
  <img alt="macOS" src="https://img.shields.io/badge/macOS-000000?style=flat-square&logo=apple&logoColor=white">
  <img alt="Linux" src="https://img.shields.io/badge/Linux-FCC624?style=flat-square&logo=linux&logoColor=black">
  <a href="https://github.com/broadcast-appliance/broadcast-appliance/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/broadcast-appliance/broadcast-appliance/actions/workflows/ci.yml/badge.svg"></a>
</p>

"Set up an event for tomorrow at 7 pm with two cameras and a remote guest." You write that, and the built-in
assistant prepares the scenes, checks the sound and stays with you while you are live. You can also do every step
by hand: it is a complete studio, and the assistant is one more person at the controls.

## What you can do

- **Produce with several cameras.** USB, network, NDI and PTZ cameras, scenes with transitions, animated graphics,
  a teleprompter, QR codes and replays.
- **Bring in guests with a link.** They join from the browser with camera and microphone. You see them in a private
  lobby and choose when they come in.
- **Sound right.** A mixer with groups, compressors, equalizers and limiters on every source, loudness metering and
  an automatic mixer for when several people talk.
- **Go live and keep the recording.** YouTube, Twitch, Facebook or any RTMP or SRT server, several at once.
- **Run an assembly.** Members in the room and remote, seats, quorum, agenda, speakers' list and voting, with the
  results in PDF.
- **Let the audience take part.** Each event has its own web page, with questions and votes from the phone.
- **Subtitle and translate live.** On your own computer, with local models.
- **Control it from anywhere in the room.** From a tablet or a phone, a Stream Deck, or MIDI and OSC controllers.

It is built to stay on air: a supervisor restarts whatever fails without cutting the stream, and after a power cut
everything comes back as it was.

## Ten editions, one engine

The same studio also comes in ten editions, each for one job, with its own start screen, templates and look. They are
in beta, like the studio, and their installers are on the way.

<table>
  <tr>
    <td width="50%"><img alt="OurClass" src="versiones/maestros/docs/screenshots/en/start.jpg"><br><strong>OurClass</strong><br>Classes, in the room and at home</td>
    <td width="50%"><img alt="OurMeet" src="versiones/reuniones/docs/screenshots/en/start.jpg"><br><strong>OurMeet</strong><br>Work meetings</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurCouncil" src="versiones/gobierno/docs/screenshots/en/start.jpg"><br><strong>OurCouncil</strong><br>Councils, legislatures and committees</td>
    <td width="50%"><img alt="OurWorship" src="versiones/iglesias/docs/screenshots/en/start.jpg"><br><strong>OurWorship</strong><br>Services and celebrations</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurAssembly" src="versiones/asambleas/docs/screenshots/en/start.jpg"><br><strong>OurAssembly</strong><br>Members' assemblies with votes</td>
    <td width="50%"><img alt="OurSummit" src="versiones/conferencias/docs/screenshots/en/start.jpg"><br><strong>OurSummit</strong><br>Conferences and talks</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurShow" src="versiones/creadores/docs/screenshots/en/start.jpg"><br><strong>OurShow</strong><br>Podcasts, games and live shows</td>
    <td width="50%"><img alt="OurMatch" src="versiones/deportes/docs/screenshots/en/start.jpg"><br><strong>OurMatch</strong><br>Matches and tournaments</td>
  </tr>
  <tr>
    <td width="50%"><img alt="OurSigns" src="versiones/senaletica/docs/screenshots/en/start.jpg"><br><strong>OurSigns</strong><br>Signs on every screen of a place</td>
    <td width="50%"><img alt="OurCeremony" src="versiones/actos/docs/screenshots/en/start.jpg"><br><strong>OurCeremony</strong><br>School and official ceremonies</td>
  </tr>
</table>

## Quick start

1. **Download** the [latest release](https://github.com/broadcast-appliance/broadcast-appliance/releases/latest): `.zip` for
   Windows, `.dmg` for macOS (Apple Silicon) or `.tar.gz` for Linux.
2. **Unpack it and open `BroadcastAppliance`.** Nothing is installed on the system. On macOS the app is not
   notarized: the first time, open it once, then go to **System Settings → Privacy & Security** and choose
   **Open Anyway**.
3. **Start the assistant** on the **Asistente** page (✦ in the side menu), with your own account or a local model.
4. **Ask for your first event**, or follow the [operator manual](docs/en/manual/README.md): it takes you to a
   first live show in ten minutes.

> [!WARNING]
> **This is a beta.** It changes from one release to the next and has not been tested with every device. Before an
> important event, rehearse with the same equipment.

## How far it goes

| | |
|---|---|
| **Remote guests** | About 60 on a MacBook and up to 150 on a mid-range PC ([how it was measured](docs/en/capacity.md)). A built-in test gives the number for your machine. |
| **Assistants** | Claude, Gemini, OpenCode or pi with your account, or local models with llama.cpp and MLX. More than 700 tools, over MCP. |
| **Languages** | Spanish, English, French, Portuguese, Russian and Chinese. |
| **Systems** | Windows 10 (1809) or later, macOS 13.3 or later on Apple Silicon, and Linux. |

<details>
<summary><strong>For those who want the details</strong></summary>

- **Video.** Its own engine on [GStreamer](https://gstreamer.freedesktop.org/). Each input has its chain of cards:
  chroma key, color, crop, digital PTZ, image enhancement and any GStreamer element in the installation. The next
  scene goes on air whole, once every layer has a picture. Multiview, super-resolution and panoramic stitching.
- **Audio.** A rack of [LSP Plugins](https://lsp-plug.in/) per source, a VCA per group, a mixing matrix, EBU R128,
  room calibration, PFL, AFV and lip sync.
- **From the internet.** A built-in tunnel gives the event a public address, with the video over its own TURN relay,
  without touching the router.
- **Screens.** The computer's monitors and the TVs on the network (Chromecast), with saved layouts.
- **People.** Face recognition, a guest list with check-in, and registration kiosks.
- **Control surfaces.** Stream Deck, MIDI (X-Touch Mini, nanoKONTROL, Launchpad), OSC (TouchOSC, Open Stage
  Control) and Bitfocus Companion Satellite devices.
- **Bosch DCN Next Generation.** Seat microphones, speakers' list, attendance and voting. Tested against a simulator,
  not yet with a real central unit.
- **Plugins.** What the program does not include, the assistant can write as a Python plugin.

</details>

## Documentation

| | |
|---|---|
| [Operator manual](docs/en/manual/README.md) | First live show, guests, audio and troubleshooting |
| [Guest guide](docs/en/manual/guest-guide.md) | One page to send to the people who join |
| [Capacity](docs/en/capacity.md) | How many remote guests, and on which hardware |
| [Configuration reference](docs/en/configuration.md) | What can be tuned by hand |
| [Building, testing and packaging](docs/en/building.md) | For developers |
| [Architecture](docs/en/architecture.md) | Processes, parts, repository layout and dependencies |
| [How each feature works](docs/funciones/) | One file per feature, in Spanish |
| [Everything else](docs/README.md) | Plans, local models and history, in Spanish |

## Building from source

```bash
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
make deps        # third-party dependencies, pinned; nothing goes into the system
make compilar    # build
make test        # run the tests affected by what changed
make app         # the app, ready to open on this machine
```

The [build guide](docs/en/building.md) has the tools you need first, each platform and the portable package.

## Contributing

Bug reports and changes are welcome. Before sending a change, `make compilar` and `make test` must pass, and so must
the repository checks (`pytest -q`, with `requirements-dev.txt`).

## License

The project's own code is free software under the [GNU GPL-3.0](LICENSE), copyright **Jorge Ortega**. Third-party
dependencies keep their own licenses: see [Architecture](docs/en/architecture.md).

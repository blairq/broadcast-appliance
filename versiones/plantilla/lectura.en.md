**English** · [Español](README.es.md)

<h1 align="center">{{nombre}}</h1>

<p align="center">
  <strong>{{lema}}</strong><br>
  {{bajada}}
</p>

<p align="center">
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-orange">
  <img alt="Windows and macOS" src="https://img.shields.io/badge/Windows%20%C2%B7%20macOS-1d56c9">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-2ea44f"></a>
</p>

{{portada}}
{{cuerpo}}
## Try it

> [!NOTE]
> There is no installer to download yet. The first one will appear under **Releases** in this repository.
> Until then, you can build it from source.

You need Windows 10 (1809) or later, 64-bit, or a Mac with Apple Silicon and macOS 13.3 or later.
With both repositories side by side:

```bash
git clone https://github.com/{{repositorio}}.git
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
git checkout "$(cat ../{{carpeta}}/BASE)"
make deps
make app VERSION_ARCHIVO=../{{carpeta}}/version.json BUILD_DIR=build/{{carpeta}}
```

These commands are for a Mac. The
[build guide](https://github.com/broadcast-appliance/broadcast-appliance/blob/master/docs/en/building.md) lists the tools you
need first and the steps for Windows.

## Good to know

- **The interface comes in English and Spanish.** You can write to the assistant in your own language.
- **The assistant uses an account of yours:** Claude or Google Antigravity, or, under "Advanced", OpenCode or
  an API key. Everything else works without it.
- **This is a beta.** Rehearse with your own equipment and connection before anything important.

## How it is made

{{corto}} is an edition of [Broadcast Appliance](https://github.com/broadcast-appliance/broadcast-appliance), a free live
production studio. It runs on the same engine and shows only what this job needs. This repository holds the
settings of the edition; the program's code, and the place to report problems or contribute, is the main
repository. The files here are generated from it, so changes belong there.

## License

Free software under the [GPL-3.0](LICENSE).

{{encabezado}}
<p align="center">
  <strong>English</strong> · <a href="README.es.md">Español</a><br><br>
  <a href="https://github.com/{{repositorio}}/releases"><img alt="Download for Windows or Mac" src="https://img.shields.io/badge/Download-Windows%20%C2%B7%20Mac-ff6a2b?style=for-the-badge"></a>
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-555?style=for-the-badge">
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-2ea44f?style=for-the-badge"></a>
</p>

<p align="center">
  <a href="#what-you-can-do">What it does</a> ·
  <a href="#get-it">Get it</a> ·
  <a href="#good-to-know">Good to know</a> ·
  <a href="#the-family">The family</a>
</p>

**{{bajada}}** {{presentacion}}
{{recorrido}}
{{cuerpo}}
## Get it

| Your computer | What to download from [**Releases**](https://github.com/{{repositorio}}/releases) |
|---|---|
| **Windows** 10 (1809) or later, 64-bit | The Windows `.zip`. Unpack it into a folder and open it: nothing gets installed. |
| **Mac** with Apple Silicon and macOS 13.3 or later | The `.dmg`. Drag it to Applications. |

<details>
<summary><strong>The first time you open it</strong></summary>
<br>

- **Windows.** If "Windows protected your PC" shows up, choose *More info → Run anyway*. If the firewall asks, allow
  access on your network, so that phones can get in.
- **Mac.** The program is not signed with an Apple certificate. Open it once, then go to *System Settings → Privacy &
  Security → Open Anyway*. The first start can take about 40 seconds.

</details>

<details>
<summary><strong>Build it from source</strong></summary>
<br>

With both repositories side by side, on a Mac:

```bash
git clone https://github.com/{{repositorio}}.git
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
git checkout "$(cat ../{{carpeta}}/BASE)"
make deps
make app VERSION_ARCHIVO=../{{carpeta}}/version.json BUILD_DIR=build/{{carpeta}}
```

The [build guide](https://github.com/broadcast-appliance/broadcast-appliance/blob/master/docs/en/building.md) lists the tools you
need first and the steps for Windows.

</details>

## Good to know

- **This is a beta.** Rehearse with your own equipment and connection before anything important.
- **The interface comes in English and Spanish.** You can write to the assistant in your own language.
- **The assistant uses an account of yours:** Claude or Google Antigravity, or, under "Advanced", OpenCode or
  an API key. Everything else works without it.

## The family

{{corto}} is one of the ten editions of [Broadcast Appliance](https://github.com/broadcast-appliance/broadcast-appliance), a free
live production studio. They all run on the same engine, and each one shows only what its job needs.

{{familia}}
This repository holds the settings of the edition and is generated from the
[main repository](https://github.com/broadcast-appliance/broadcast-appliance): the code is there, and so is the place to report
problems or contribute.

<p align="center">
  <a href="https://github.com/broadcast-appliance">All the editions</a> ·
  <a href="docs/IMAGE-PROMPTS.md">How the illustrations were made</a> ·
  <a href="LICENSE">Free software, GPL-3.0</a>
</p>

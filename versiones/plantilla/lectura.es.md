[English](README.md) · **Español**

<h1 align="center">{{nombre}}</h1>

<p align="center">
  <strong>{{lema}}</strong><br>
  {{bajada}}
</p>

<p align="center">
  <img alt="Estado: beta" src="https://img.shields.io/badge/estado-beta-orange">
  <img alt="Windows y macOS" src="https://img.shields.io/badge/Windows%20%C2%B7%20macOS-1d56c9">
  <a href="LICENSE"><img alt="Licencia: GPL-3.0" src="https://img.shields.io/badge/licencia-GPL--3.0-2ea44f"></a>
</p>

{{portada}}
{{cuerpo}}
## Probalo

> [!NOTE]
> Todavía no hay un instalador para bajar. El primero va a aparecer en **Releases**, en este repositorio.
> Mientras tanto se puede compilar.

Necesitás Windows 10 (1809) o posterior de 64 bits, o una Mac con Apple Silicon y macOS 13.3 o posterior.
Con los dos repositorios uno al lado del otro:

```bash
git clone https://github.com/{{repositorio}}.git
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
git checkout "$(cat ../{{carpeta}}/BASE)"
make deps
make app VERSION_ARCHIVO=../{{carpeta}}/version.json BUILD_DIR=build/{{carpeta}}
```

Estos comandos son para Mac. La
[guía para compilar](https://github.com/broadcast-appliance/broadcast-appliance/blob/master/docs/es/compilar.md) dice qué
herramientas hacen falta antes y los pasos para Windows.

## Conviene saber

- **La ventana está en español y en inglés.** Al asistente le podés escribir en tu idioma.
- **El asistente usa una cuenta tuya:** Claude o Google Antigravity o, en «Avanzado», OpenCode o una clave de
  API. Todo lo demás anda sin él.
- **Es una beta.** Ensayá con tus equipos y tu conexión antes de algo importante.

## Cómo está hecho

{{corto}} es una versión de [Broadcast Appliance](https://github.com/broadcast-appliance/broadcast-appliance), un estudio
libre de producción en vivo. Usa el mismo motor y muestra solo lo que hace falta para este trabajo. Este
repositorio guarda los ajustes de la versión; el código del programa, y el lugar para avisar de problemas o
colaborar, es el repositorio principal. Los archivos de acá se generan desde ahí, así que los cambios van allá.

## Licencia

Software libre, [GPL-3.0](LICENSE).

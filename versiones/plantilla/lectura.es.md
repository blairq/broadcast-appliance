{{encabezado}}
<p align="center">
  <a href="README.md">English</a> · <strong>Español</strong><br><br>
  <a href="https://github.com/{{repositorio}}/releases"><img alt="Bajar para Windows o Mac" src="https://img.shields.io/badge/Bajar-Windows%20%C2%B7%20Mac-ff6a2b?style=for-the-badge"></a>
  <img alt="Estado: beta" src="https://img.shields.io/badge/estado-beta-555?style=for-the-badge">
  <a href="LICENSE"><img alt="Licencia: GPL-3.0" src="https://img.shields.io/badge/licencia-GPL--3.0-2ea44f?style=for-the-badge"></a>
</p>

<p align="center">
  <a href="#qué-podés-hacer">Qué hace</a> ·
  <a href="#bajalo">Bajalo</a> ·
  <a href="#conviene-saber">Conviene saber</a> ·
  <a href="#la-familia">La familia</a>
</p>

**{{bajada}}** {{presentacion}}
{{recorrido}}
{{cuerpo}}
## Bajalo

| Tu computadora | Qué bajar de [**Releases**](https://github.com/{{repositorio}}/releases) |
|---|---|
| **Windows** 10 (1809) o posterior, de 64 bits | El `.zip` de Windows. Se descomprime en una carpeta y se abre: no se instala nada. |
| **Mac** con Apple Silicon y macOS 13.3 o posterior | El `.dmg`. Se arrastra a Aplicaciones. |

<details>
<summary><strong>La primera vez que lo abrís</strong></summary>
<br>

- **Windows.** Si aparece «Windows protegió su PC», elegí *Más información → Ejecutar de todas formas*. Si pregunta el
  firewall, permití el acceso en tu red, así pueden entrar los teléfonos.
- **Mac.** El programa no está firmado con un certificado de Apple. Abrilo una vez y después andá a *Ajustes del
  Sistema → Privacidad y seguridad → Abrir igualmente*. El primer arranque puede tardar unos 40 segundos.

</details>

<details>
<summary><strong>Compilarlo desde el código</strong></summary>
<br>

Con los dos repositorios uno al lado del otro, en una Mac:

```bash
git clone https://github.com/{{repositorio}}.git
git clone https://github.com/broadcast-appliance/broadcast-appliance.git
cd broadcast-appliance
git checkout "$(cat ../{{carpeta}}/BASE)"
make deps
make app VERSION_ARCHIVO=../{{carpeta}}/version.json BUILD_DIR=build/{{carpeta}}
```

La [guía para compilar](https://github.com/broadcast-appliance/broadcast-appliance/blob/master/docs/es/compilar.md) dice qué
herramientas hacen falta antes y los pasos para Windows.

</details>

## Conviene saber

- **Es una beta.** Ensayá con tus equipos y tu conexión antes de algo importante.
- **La ventana está en español y en inglés.** Al asistente le podés escribir en tu idioma.
- **El asistente usa una cuenta tuya:** Claude o Google Antigravity o, en «Avanzado», OpenCode o una clave de
  API. Todo lo demás anda sin él.

## La familia

{{corto}} es una de las diez versiones de [Broadcast Appliance](https://github.com/broadcast-appliance/broadcast-appliance), un
estudio libre de producción en vivo. Todas usan el mismo motor y cada una muestra solo lo que hace falta para su trabajo.

{{familia}}
Este repositorio guarda los ajustes de la versión y se genera desde el
[repositorio principal](https://github.com/broadcast-appliance/broadcast-appliance): ahí está el código, y ahí se avisan los problemas
y se colabora.

<p align="center">
  <a href="https://github.com/broadcast-appliance">Todas las versiones</a> ·
  <a href="docs/IMAGE-PROMPTS.es.md">Cómo se hicieron las ilustraciones</a> ·
  <a href="LICENSE">Software libre, GPL-3.0</a>
</p>

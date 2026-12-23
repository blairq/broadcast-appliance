# Plan: los nombres de los directorios, en inglés

Los repositorios de las versiones ya están así. En este, los movimientos esperan a que se unan los pull requests
abiertos (10, 11, 12, 13, 15, 17 y 18): tocan esas carpetas o los archivos que las nombran, y renombrar antes los
pondría en conflicto. Va en un solo cambio, que no toque nada más.

| Hoy | Queda | Qué hay que ajustar |
|---|---|---|
| `versiones/` | `editions/` | `cmake/BaVersion.cmake`, `mk/`, `tools/ci/`, `tools/derivados.py`, `tests/`, `ci.yml` y el commit de `BASE` de cada versión |
| `datos/` | `data/` | CMake, `tools/entrenar/` y `src/` |
| `docs/arquitectura/`, `desarrollo/`, `funciones/`, `historia/`, `modelos/`, `planes/` | `architecture/`, `development/`, `features/`, `history/`, `models/`, `plans/` | los enlaces entre documentos, `docs/index.rst` y los comentarios de `src/` que los nombran |
| `docs/hardware/img/` | `docs/screenshots/hardware/` | los enlaces de `docs/hardware/` y `docs/en/capacity.md` |
| `tools/capturas/`, `entrenar/`, `generar/`, `caidas/`, `caos/`, `carga/` | `screenshots/`, `training/`, `generate/`, `crashes/`, `chaos/`, `load/` | las plantillas nombran a `tools/generar` en su encabezado: se vuelven a generar |

No se mueven:

- **Las carpetas de `src/`.** Son los nombres de los módulos: están en CMake, en los `#include` y en las pruebas de
  niveles. Cambiarlas no le sirve a quien usa el programa y vuelve ilegible la historia.
- **`assets/idiomas/` y `assets/demo/`.** El programa los busca por esa ruta en lo ya instalado.

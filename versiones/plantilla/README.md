# Broadcast Appliance Prueba

Una versión de [Broadcast Appliance](https://github.com/broadcast-appliance/broadcast-appliance). Acá está solo
lo que la hace distinta; el motor y las funciones son los del repositorio base.

| Archivo | Qué es |
|---|---|
| `version.json` | el nombre, qué módulos no trae y qué plantillas ofrece |
| `interfaz/` | la ventana propia (QML) |
| `BASE` | con qué versión de la base se compila |
| `.github/workflows/build.yml` | compila, prueba y publica |

Una función nueva se hace en la base, no acá: así le llega a todas las versiones.

Software libre, GPL-3.0, como la base.

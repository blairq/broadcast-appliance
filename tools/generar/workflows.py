#!/usr/bin/env python3
"""Escribe docs/funciones/WORKFLOWS.md: el flujo de trabajo de cada sistema, todos juntos para leer.

Lo que vale son los datos, versiones/<id>/asistente/<idioma>/workflow.json: se cambian ahí y se corre esto.
`tests/test_version_asistente.py` revisa que el documento esté al día.

  tools/generar/workflows.py
"""

import json
import pathlib
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
SALIDA = RAIZ / "docs/funciones/WORKFLOWS.md"
sys.path.insert(0, str(RAIZ / "tools"))
import derivados  # noqa: E402

CABEZA = """# El flujo de trabajo y el prompt de cada sistema

Lo escribe `tools/generar/workflows.py` con los datos de cada versión: no se edita acá.

| Qué | Dónde |
|---|---|
| El flujo de trabajo | `versiones/<id>/asistente/<idioma>/workflow.json` |
| El prompt del oficio | `versiones/<id>/asistente/<idioma>/prompt.md` |
| El marco que los une | `assets/idiomas/<idioma>/prompts/sistema.md` |
| El prompt general, igual para todos | `assets/idiomas/<idioma>/prompts/asistente.md` |

El asistente recibe el prompt general y, al final, el marco con el prompt del oficio, el flujo y la lista de módulos
que esa versión no trae (`src/core/programa/PromptPropio.cpp`).

En el flujo, `pantalla` es «Inicio», «Trabajo» o el título de un paso de la ventana del oficio, y `falta` es lo que la
ventana todavía no hace en ese paso: cuando se hace, se borra el campo en los dos idiomas. Los `id` no cambian.

`toca` es lo que la persona toca, con el texto que ve; `comprueba`, cómo sabe que salió bien; y `cuando`, solo en los
imprevistos, lo que se ve cuando pasa. Las etapas son «días antes», «una hora antes», «durante», «imprevistos», «cierre» y
«después». Los pasos `transmision_*` están en todos los sistemas que traen YouTube, adaptados a su oficio.
"""


def documento() -> str:
    t = [CABEZA]
    for ident, v in derivados.derivados().items():
        w = json.loads((RAIZ / f"versiones/{ident}/asistente/es/workflow.json").read_text(encoding="utf-8"))
        roles = {r["id"]: r["nombre"] for r in w["roles"]}
        t += [f"## {v['nombre']}: {w['titulo'][0].lower()}{w['titulo'][1:]}", "",
              f"{w['objetivo']} [El prompt](../../versiones/{ident}/asistente/es/prompt.md).", ""]
        t += [f"- **{r['nombre']}:** {r['que']}" for r in w["roles"]] + [""]
        faltan, n = [], 0
        for e in w["etapas"]:
            nuevas = [(c, x) for c, x in (("cuando", "Qué se ve"), ("toca", "Qué toca"), ("comprueba", "Cómo sabe que salió bien"))
                      if any(c in p for p in e["pasos"])]
            cabeza = ["Paso", "Quién", "Pantalla", "Qué se hace", "Qué queda"] + [x for _, x in nuevas]
            t += [f"### {e['nombre']}", "", f"| {' | '.join(cabeza)} |", "|---" * len(cabeza) + "|"]
            for p in e["pasos"]:
                n += 1
                celdas = [f"{n}. {p['nombre']}", ", ".join(roles[q] for q in p["quien"]), p["pantalla"], p["que"], p["resultado"]]
                t.append(f"| {' | '.join(celdas + [p.get(c, '—') for c, _ in nuevas])} |")
                if "falta" in p:
                    faltan.append(f"- **{p['nombre']}:** {p['falta']}")
            t.append("")
        t += [f"**Al final queda:** {w['resultado']}", ""]
        if faltan:
            t += ["**Lo que la ventana todavía no hace:**", "", *faltan, ""]
    return "\n".join(t)


if __name__ == "__main__":
    SALIDA.write_text(documento(), encoding="utf-8")
    print(SALIDA.relative_to(RAIZ))

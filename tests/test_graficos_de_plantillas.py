"""Las plantillas llevan su copia de cada gráfico de fábrica: tiene que ser la de ahora, en los dos idiomas."""
from __future__ import annotations

import json
from pathlib import Path


def test_las_copias_son_las_de_ahora(repo_root: Path):
    de_fabrica = {f.parent.name: f.parent for f in (repo_root / "assets/graficos").glob("*/grafico.json")}
    viejas, vistas = [], 0
    for raiz in [repo_root / "assets/demo", *(repo_root / "versiones").glob("*/plantillas")]:
        for ficha in raiz.glob("*/*/Graficos/*/grafico.json"):
            original = de_fabrica.get(ficha.parent.name)
            if original is None:
                continue
            copia = json.loads(ficha.read_text(encoding="utf-8"))
            # Los que la plantilla dibuja con su propio estilo no son copias.
            if copia.get("categoria") in ("De la plantilla", "From the template"):
                continue
            vistas += 1
            fabrica = json.loads((original / "grafico.json").read_text(encoding="utf-8"))
            claves = [[p["clave"] for p in f["parametros"]] for f in (copia, fabrica)]
            qml = [d / "grafico.qml" for d in (ficha.parent, original)]
            iguales = not qml[1].exists() or qml[0].read_text(encoding="utf-8") == qml[1].read_text(encoding="utf-8")
            if claves[0] != claves[1] or not iguales:
                viejas.append(str(ficha.parent.relative_to(repo_root)))
    assert vistas > 100
    assert not viejas, "copias viejas (tools/generar/plantillas.py): " + ", ".join(sorted(viejas))

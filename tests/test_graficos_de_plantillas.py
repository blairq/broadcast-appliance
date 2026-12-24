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


def test_cada_escena_tiene_su_grafico(repo_root: Path):
    """Un gráfico que la plantilla nombra y no trae sale vacío: solo se ve el fondo."""
    def usados(x):
        if isinstance(x, dict):
            if x.get("id") == "ba_grafico":
                yield x["settings"].get("grafico", "")
            x = list(x.values())
        if isinstance(x, list):
            for y in x:
                yield from usados(y)

    de_fabrica = {f.parent.name for f in (repo_root / "assets/graficos").glob("*/grafico.json")}
    faltan, vistos = [], 0
    for raiz in [repo_root / "assets/demo", *(repo_root / "versiones").glob("*/plantillas")]:
        for app in raiz.glob("*/*/Config/app.json"):
            plantilla = app.parent.parent
            comun = repo_root / "assets/demo" / plantilla.parent.name / plantilla.name
            for g in set(usados(json.loads(app.read_text(encoding="utf-8")))):
                vistos += 1
                # «plugin-<id>-<gráfico>»: lo pone el plugin al instalarse.
                if g and not g.startswith("plugin-") and g not in de_fabrica and not any(
                        (p / "Graficos" / g / "grafico.json").exists() for p in (plantilla, comun)):
                    faltan.append(f"{app.relative_to(repo_root)}: {g}")
    assert vistos > 100
    assert not faltan, "\n".join(sorted(faltan))


def test_la_primera_escena_no_muestra_lugares_vacios(repo_root: Path):
    """Al abrir una plantilla no hay nadie conectado: un lugar de invitado a la vista es un cuadro gris."""
    mal, vistas = [], 0
    for raiz in [repo_root / "assets/demo", *(repo_root / "versiones").glob("*/plantillas")]:
        for app in raiz.glob("*/*/Config/app.json"):
            escena = json.loads(app.read_text(encoding="utf-8"))["scenes"][0]
            vistas += 1
            for f in escena["sources"]:
                es_lugar = f["id"] == "ba_guest_video" or f["settings"].get("video_invitado")
                if es_lugar and f["visible"]:
                    mal.append(f"{app.relative_to(repo_root)}: {escena['name']} / {f['name']}")
    assert vistas > 60
    assert not mal, "\n".join(sorted(mal))

#!/usr/bin/env python3
"""Arma y actualiza los repositorios de las versiones especializadas (docs/desarrollo/VERSIONES.md).

Cada carpeta versiones/<id>/ cuyo `repositorio` es de la organización broadcast-appliance, y no es el
de la base, es un repositorio derivado. El repositorio es esa carpeta más lo común (el workflow, el README y la
licencia) y BASE, que dice con qué commit de este repositorio se compila. Todo menos BASE sale de
acá: lo que se cambia a mano en el derivado se pisa en la próxima vuelta.

  tools/derivados.py --lista
  tools/derivados.py --destino ../derivados                    # arma (o pone al día) las carpetas
  tools/derivados.py --destino ../derivados --base v2.3.0      # y además los pasa a esa base
  tools/derivados.py --destino ../derivados --subir            # clona lo que falte, commit y push
  tools/derivados.py --destino ../derivados --subir --compilar # y lanza la compilación de cada uno
  … maestros iglesias                                          # solo esos

Los repositorios tienen que existir en GitHub. --subir y --compilar usan `git` y `gh` con la cuenta
de quien lo corre. Ningún repositorio compila ni publica solo: es a mano (Actions → Build) o con --compilar, que no publica.
"""

import argparse
import json
import pathlib
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

RAIZ = pathlib.Path(__file__).resolve().parents[1]
VERSIONES = RAIZ / "versiones"
PLANTILLA = VERSIONES / "plantilla"
ORGANIZACION = "broadcast-appliance"
# El repositorio de la base está en la misma organización, pero no es un derivado.
BASE_REPO = ORGANIZACION + "/broadcast-appliance"
WORKFLOW = ".github/workflows/build.yml"


def derivados() -> dict:
    """{id: version.json} de las versiones que tienen repositorio propio."""
    out = {}
    for f in sorted(VERSIONES.glob("*/version.json")):
        v = json.loads(f.read_text(encoding="utf-8"))
        if (f.parent != PLANTILLA and v["repositorio"] != BASE_REPO
                and v["repositorio"].startswith(ORGANIZACION + "/")):
            out[v["id"]] = v
    return out


# El README de cada versión, por idioma: (archivo del repositorio, sus capturas).
IDIOMAS = {"en": ("README.md", "docs/screenshots/en"), "es": ("README.es.md", "docs/screenshots/es")}
# Las capturas del programa andando (versiones/<id>/docs/screenshots/<idioma>/<archivo>.jpg) y qué se ve en cada una.
CAPTURAS = {
    "start": {"en": "The start screen: templates, saved work and the assistant",
               "es": "La pantalla de inicio: plantillas, lo guardado y el asistente"},
    "work": {"en": "At work: what the audience sees, the scenes below and the tools for the job on the sides",
                "es": "Trabajando: lo que ve el público, las escenas abajo y lo propio del oficio a los costados"},
    "themes": {"en": "The same start screen in another theme", "es": "La misma pantalla de inicio con otro tema"},
    "page": {"en": "The page the audience opens on their phone or computer",
             "es": "La página que abre el público en su teléfono o su computadora"},
}


def _corto(v: dict) -> str:
    """El nombre sin el del programa, si lo lleva: «Broadcast Appliance Mínima» → «Mínima»."""
    return v["nombre"].removeprefix("Broadcast Appliance ").strip()


def _captura(v: dict, cual: str, idioma: str) -> str:
    """La imagen centrada: la de ese idioma o, si no está, la que haya. Vacío si no hay ninguna."""
    for carpeta in (IDIOMAS[idioma][1], IDIOMAS["es"][1]):
        if (VERSIONES / v["id"] / carpeta / f"{cual}.jpg").is_file():
            return (f'<p align="center">\n  <img alt="{CAPTURAS[cual][idioma]}" src="{carpeta}/{cual}.jpg" width="{600 if cual == 'page' else 860}">\n</p>\n')
    return ""


def readme(v: dict, idioma: str = "en") -> str:
    """El marco común (plantilla/lectura.<idioma>.md) con lo propio (<id>/lectura.<idioma>.md).

    En lo propio, la primera línea es el lema y la segunda la bajada; el resto, el cuerpo. El nombre
    nunca va escrito: sale de version.json ({{nombre}} y {{corto}}), así cambiarlo es cambiar un dato.
    Arriba va el inicio; el trabajo (con la página del público) y los temas, donde el cuerpo los pide.
    """
    lema, bajada, cuerpo = (VERSIONES / v["id"] / f"lectura.{idioma}.md").read_text(encoding="utf-8").split("\n", 2)
    datos = {
        "lema": lema, "bajada": bajada, "cuerpo": cuerpo.strip("\n") + "\n",
        "portada": _captura(v, "start", idioma),
        "trabajo": _captura(v, "work", idioma) + "\n" + _captura(v, "page", idioma),
        "temas": _captura(v, "themes", idioma),
        "nombre": v["nombre"], "corto": _corto(v), "repositorio": v["repositorio"],
        "carpeta": v["repositorio"].split("/")[1],
    }
    t = (PLANTILLA / f"lectura.{idioma}.md").read_text(encoding="utf-8")
    for _ in range(2):  # el cuerpo trae sus propias marcas
        t = re.sub(r"\{\{(\w+)\}\}", lambda m: datos[m[1]], t)
    return re.sub(r"\n{3,}", "\n\n", t)


def workflow(ci: str) -> str:
    """El de la plantilla, llamando al compilar.yml de la base en `ci`."""
    t = (PLANTILLA / WORKFLOW).read_text(encoding="utf-8")
    t, n = re.subn(r"(compilar\.yml@)\S+", rf"\g<1>{ci}", t)
    if n != 1:
        raise SystemExit(f"{WORKFLOW} de la plantilla cambió de forma: revisá tools/derivados.py")
    return t


def armar(v: dict, carpeta: pathlib.Path, base: str = "", ci: str = "") -> None:
    """Deja en `carpeta` el repositorio de `v`. Sin `base` conserva la que tenía."""
    anterior = carpeta / "BASE"
    fijada = base or (anterior.read_text(encoding="utf-8").strip() if anterior.is_file() else "master")
    viejo = carpeta / WORKFLOW
    if not ci:
        m = re.search(r"compilar\.yml@(\S+)", viejo.read_text(encoding="utf-8")) if viejo.is_file() else None
        ci = m.group(1) if m else "master"
    if carpeta.exists():
        for x in carpeta.iterdir():
            if x.name != ".git":
                shutil.rmtree(x) if x.is_dir() else x.unlink()
    shutil.copytree(VERSIONES / v["id"], carpeta, dirs_exist_ok=True, ignore=shutil.ignore_patterns("lectura.*.md", "__pycache__", "_libs"))
    shutil.copy(RAIZ / "LICENSE", carpeta / "LICENSE")
    for idioma, (archivo, _) in IDIOMAS.items():
        (carpeta / archivo).write_text(readme(v, idioma), encoding="utf-8")
    (carpeta / "BASE").write_text(fijada + "\n", encoding="utf-8")
    viejo.parent.mkdir(parents=True, exist_ok=True)
    viejo.write_text(workflow(ci), encoding="utf-8")


def _correr(*orden: str, en: pathlib.Path | None = None) -> str:
    r = subprocess.run(orden, cwd=en, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"{' '.join(orden)}: {(r.stderr or r.stdout).strip()}")
    return r.stdout.strip()


def procesar(v: dict, op: argparse.Namespace) -> str:
    carpeta = op.destino / v["id"]
    if op.subir:
        if (carpeta / ".git").is_dir():
            if _correr("git", "status", "--porcelain", en=carpeta):
                raise RuntimeError(f"{carpeta} tiene cambios sin subir")
            if _correr("git", "ls-remote", "--heads", "origin", "main", en=carpeta):
                _correr("git", "pull", "--ff-only", "-q", "origin", "main", en=carpeta)
        elif carpeta.exists():
            raise RuntimeError(f"{carpeta} existe y no es un repositorio: borrala o usá otro --destino")
        else:
            _correr("git", "clone", "-q", f"https://github.com/{v['repositorio']}", str(carpeta))
            _correr("git", "checkout", "-q", "-B", "main", en=carpeta)
    armar(v, carpeta, op.base, op.ci)
    hecho = "armado"
    if op.subir:
        _correr("git", "add", "-A", en=carpeta)
        if _correr("git", "status", "--porcelain", en=carpeta):
            base = (carpeta / "BASE").read_text(encoding="utf-8").strip()
            # Con el autor de este repositorio, no el que tenga la máquina donde se corre.
            quien = [x for c in ("user.name", "user.email") for x in ("-c", f"{c}={_correr('git', 'config', c, en=RAIZ)}")]
            _correr("git", *quien, "commit", "-q", "-m", op.mensaje or f"Al día con la base ({base[:12]})", en=carpeta)
            _correr("git", "push", "-q", "-u", "origin", "main", en=carpeta)
            hecho = "subido"
        else:
            hecho = "ya estaba al día"
    if op.compilar:
        _correr("gh", "api", "-X", "POST", f"repos/{v['repositorio']}/actions/workflows/build.yml/dispatches", "-f", "ref=main")
        hecho += ", compilando"
    return hecho


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("ids", nargs="*", help="cuáles (sin ninguno: todos)")
    p.add_argument("--lista", action="store_true", help="dice cuáles hay y termina")
    p.add_argument("--destino", type=pathlib.Path, help="la carpeta donde quedan, una por versión")
    p.add_argument("--base", default="", help="tag, commit o rama con la que se compilan (sin esto, la que tenían)")
    p.add_argument("--ci", default="", help="de qué tag, commit o rama se usa compilar.yml (sin esto, el que tenían; nuevo: master)")
    p.add_argument("--subir", action="store_true")
    p.add_argument("--compilar", action="store_true")
    p.add_argument("--mensaje", default="", help="el del commit")
    op = p.parse_args()

    todos = derivados()
    if desconocidos := set(op.ids) - set(todos):
        p.error(f"no existen: {', '.join(sorted(desconocidos))} (hay: {', '.join(todos)})")
    elegidos = [todos[i] for i in (op.ids or todos)]
    if op.lista:
        for v in elegidos:
            print(f"{v['id']:14} {v['repositorio']:36} {', '.join(v['plantillas'])}")
        return 0
    if not op.destino:
        p.error("falta --destino")
    op.destino.mkdir(parents=True, exist_ok=True)
    fallas = 0
    with ThreadPoolExecutor(4) as cola:
        for v, f in [(v, cola.submit(procesar, v, op)) for v in elegidos]:
            try:
                print(f"{v['id']}: {f.result()}")
            except (RuntimeError, OSError) as e:
                fallas += 1
                print(f"{v['id']}: FALLÓ: {e}", file=sys.stderr)
    return 1 if fallas else 0


if __name__ == "__main__":
    sys.exit(main())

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
  tools/derivados.py --portada ../.github                      # la página de inicio de la organización
  … maestros iglesias                                          # solo esos

Los repositorios tienen que existir en GitHub. --subir y --compilar usan `git` y `gh` con la cuenta
de quien lo corre. Ningún repositorio compila ni publica solo: es a mano (Actions → Build) o con --compilar, que no publica.
"""

import argparse
import html
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

RAIZ = pathlib.Path(__file__).resolve().parents[1]
VERSIONES = RAIZ / "versiones"
PLANTILLA = VERSIONES / "plantilla"
PORTADA = VERSIONES / "portada"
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


IDIOMAS = {"en": "README.md", "es": "README.es.md"}  # el README de cada versión
# Qué se ve en las imágenes que llevan capturas del programa andando.
ALT = {
    "recorrido": {"en": "The program opening, the start screen with its templates, the work screen and the four themes",
                  "es": "El programa al abrir, el inicio con sus plantillas, la pantalla de trabajo y los cuatro temas"},
    "trabajo": {"en": "At work: what the audience sees, the scenes and the tools for the job. On the right, the page the audience opens",
                "es": "Trabajando: lo que ve el público, las escenas y las herramientas del oficio. A la derecha, la página que abre el público"},
    "temas": {"en": "The start screen in its four themes", "es": "La pantalla de inicio en sus cuatro temas"},
}


def _corto(v: dict) -> str:
    """El nombre sin el del programa, si lo lleva: «Broadcast Appliance Mínima» → «Mínima»."""
    return v["nombre"].removeprefix("Broadcast Appliance ").strip()


def _imagen(archivo: str, idioma: str, alt: str) -> str:
    """Una de docs/art/<idioma>/ (las hace tools/generar/portadas_github.py), a todo el ancho."""
    return f'<p align="center">\n  <img alt="{html.escape(alt)}" src="docs/art/{idioma}/{archivo}" width="100%">\n</p>\n'


def _celda(ancho: int, *lineas: str) -> str:
    return f'    <td width="{ancho}%" valign="top">\n      ' + "\n      ".join(lineas) + "\n    </td>\n"


def _tabla(celdas: list[str], columnas: int = 2) -> str:
    if len(celdas) % columnas == 1 and columnas == 2:  # la última, sola, va a lo ancho
        celdas = [*celdas[:-1], celdas[-1].replace("<td ", '<td colspan="2" ', 1)]
    filas = ["  <tr>\n" + "".join(celdas[i:i + columnas]) + "  </tr>\n" for i in range(0, len(celdas), columnas)]
    return "<table>\n" + "".join(filas) + "</table>\n"


PUNTO = re.compile(r"^- \(([\w-]+)\) \*\*(.+?)\*\* ((?:.+)(?:\n  .+)*)\n?", re.M)


def fichas(cuerpo: str, idioma: str, iconos: str = "docs/art/icons") -> str:
    """Cada lista de «- (icono) **Título.** Texto» pasa a una tabla de fichas.

    El asistente («sparkles») queda último. Si son muchas, quedan ocho a la vista y el resto se despliega.
    """
    def una(m: re.Match) -> list[str]:
        titulo, texto = m[2].rstrip("."), " ".join(m[3].split())
        return [f'<img src="{iconos}/{m[1]}.svg" width="36" height="36" alt=""><br>', f"<strong>{titulo}</strong><br>", texto]

    def lista(bloque: re.Match) -> str:
        puntos = list(PUNTO.finditer(bloque[0]))
        cierre = [_celda(50, *una(p)) for p in puntos if p[1] == "sparkles"]
        celdas = [_celda(50, *una(p)) for p in puntos if p[1] != "sparkles"]
        corte = 8 if len(celdas) > 10 else len(celdas)
        out = _tabla(celdas[:corte] + cierre)
        if resto := celdas[corte:]:
            titulo = {"en": f"And {len(resto)} more things", "es": f"Y {len(resto)} cosas más"}[idioma]
            out += f"\n<details>\n<summary><strong>{titulo}</strong></summary>\n<br>\n\n{_tabla(resto)}\n</details>\n"
        return out

    return re.sub(f"(?:{PUNTO.pattern})+", lista, cuerpo, flags=re.M)


def _plantillas(v: dict, cuerpo: str) -> str:
    """La tabla de plantillas, con la ilustración que cada una tiene en el programa (en el orden de version.json)."""
    m = re.search(r"^\|.+\|\n\|[-|]+\|\n((?:\| \*\*.+\n)+)", cuerpo, re.M)
    if not m:
        return cuerpo
    filas = re.findall(r"^\| \*\*(.+?)\*\* \| (.+?) \|$", m[1], re.M)
    if len(filas) != len(v["plantillas"]):
        raise SystemExit(f"{v['id']}: la tabla de plantillas no tiene las de version.json")
    columnas = 3 if len(filas) == 3 else 2
    celdas = [_celda(100 // columnas, f'<img src="docs/art/templates/{p}.webp" alt="" width="100%"><br>', f"<strong>{t}</strong><br>", c)
              for p, (t, c) in zip(v["plantillas"], filas)]
    return cuerpo[:m.start()] + _tabla(celdas, columnas) + cuerpo[m.end():]


def _familia(idioma: str) -> str:
    """Las diez, de a cinco por renglón, cada una con el enlace a su README."""
    destino = {"en": "#readme", "es": "/blob/main/README.es.md"}[idioma]
    tarjetas = json.loads((PORTADA / "tarjetas.json").read_text(encoding="utf-8"))
    todas = derivados()
    enlaces = [f'  <a href="https://github.com/{todas[i]["repositorio"]}{destino}"><img alt="{todas[i]["nombre"]}: {f[idioma]["para"]}" '
               f'src="docs/art/family/{todas[i]["repositorio"].split("/")[1]}.webp" width="19%"></a>' for i, f in tarjetas.items() if i in todas]
    return '<p align="center">\n' + "\n".join(enlaces) + "\n</p>\n"


def readme(v: dict, idioma: str = "en") -> str:
    """El marco común (plantilla/lectura.<idioma>.md) con lo propio (<id>/lectura.<idioma>.md).

    En lo propio, la primera línea es el lema y la segunda la bajada; después va la presentación y, desde el primer
    título, el cuerpo. El nombre nunca va escrito: sale de version.json ({{nombre}} y {{corto}}), así cambiarlo es
    cambiar un dato. Las imágenes son las de docs/art/.
    """
    lema, bajada, texto = (VERSIONES / v["id"] / f"lectura.{idioma}.md").read_text(encoding="utf-8").split("\n", 2)
    presentacion, cuerpo = texto.split("\n## ", 1)
    cuerpo = fichas(_plantillas(v, "## " + cuerpo.strip("\n") + "\n"), idioma)
    datos = {
        "lema": lema, "bajada": bajada, "presentacion": presentacion.strip("\n") + "\n", "cuerpo": cuerpo,
        "encabezado": _imagen("hero.webp", idioma, f"{v['nombre']}. {lema}"),
        "recorrido": _imagen("tour.gif", idioma, ALT["recorrido"][idioma]),
        "trabajo": _imagen("in-use.webp", idioma, ALT["trabajo"][idioma]),
        "temas": _imagen("themes.webp", idioma, ALT["temas"][idioma]),
        "familia": _familia(idioma),
        "nombre": v["nombre"], "corto": _corto(v), "repositorio": v["repositorio"],
        "carpeta": v["repositorio"].split("/")[1],
    }
    t = (PLANTILLA / f"lectura.{idioma}.md").read_text(encoding="utf-8")
    for _ in range(2):  # el cuerpo trae sus propias marcas
        t = re.sub(r"\{\{(\w+)\}\}", lambda m: datos[m[1]], t)
    return re.sub(r"\n{3,}", "\n\n", t)


def portada(carpeta: pathlib.Path) -> None:
    """Deja en `carpeta` el repositorio .github de la organización: su página de inicio, en los dos idiomas."""
    perfil = carpeta / "profile"
    for x in ("art", "cards"):
        if (PORTADA / x).is_dir():  # si no se hicieron ahora, siguen las que había
            shutil.rmtree(perfil / x, ignore_errors=True)
            shutil.copytree(PORTADA / x, perfil / x)
    perfil.mkdir(parents=True, exist_ok=True)
    # En la página de la organización las rutas relativas no sirven: van enteras.
    crudo = f"https://raw.githubusercontent.com/{ORGANIZACION}/.github/main/profile"
    tarjetas = json.loads((PORTADA / "tarjetas.json").read_text(encoding="utf-8"))
    todas = derivados()
    for idioma, archivo in IDIOMAS.items():
        destino = {"en": "#readme", "es": "/blob/main/README.es.md"}[idioma]
        enlaces = [f'  <a href="https://github.com/{todas[i]["repositorio"]}{destino}"><img alt="{html.escape(todas[i]["nombre"] + ". " + f[idioma]["para"] + ": " + f[idioma]["que"])}" '
                   f'src="{crudo}/cards/{idioma}/{todas[i]["repositorio"].split("/")[1]}.webp" width="49%"></a>' for i, f in tarjetas.items() if i in todas]
        t = (PORTADA / f"lectura.{idioma}.md").read_text(encoding="utf-8")
        t = t.replace("{{tarjetas}}", '<p align="center">\n' + "\n".join(enlaces) + "\n</p>").replace("{{crudo}}", crudo)
        (perfil / archivo).write_text(fichas(t, idioma, f"{crudo}/art/icons"), encoding="utf-8")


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
    # Las imágenes del README no están en este repositorio: si no se hicieron ahora, siguen las que había.
    arte = VERSIONES / v["id"] / "docs/art"
    with tempfile.TemporaryDirectory() as t:
        if not arte.is_dir() and (carpeta / "docs/art").is_dir():
            arte = pathlib.Path(shutil.copytree(carpeta / "docs/art", pathlib.Path(t) / "art"))
        _escribir(v, carpeta, fijada, ci, arte)


def _escribir(v: dict, carpeta: pathlib.Path, fijada: str, ci: str, arte: pathlib.Path) -> None:
    if carpeta.exists():
        for x in carpeta.iterdir():
            if x.name != ".git":
                shutil.rmtree(x) if x.is_dir() else x.unlink()
    shutil.copytree(VERSIONES / v["id"], carpeta, dirs_exist_ok=True, ignore=shutil.ignore_patterns("lectura.*.md", "__pycache__", "_libs"))
    shutil.copy(RAIZ / "LICENSE", carpeta / "LICENSE")
    if arte.is_dir():
        shutil.copytree(arte, carpeta / "docs/art", dirs_exist_ok=True)
    shutil.copytree(PLANTILLA / "familia", carpeta / "docs/art/family", dirs_exist_ok=True)
    for idioma, archivo in IDIOMAS.items():
        (carpeta / archivo).write_text(readme(v, idioma), encoding="utf-8")
    (carpeta / "BASE").write_text(fijada + "\n", encoding="utf-8")
    viejo = carpeta / WORKFLOW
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
    p.add_argument("--portada", type=pathlib.Path, help="la carpeta del repositorio .github: escribe ahí la página de la organización y termina")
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
    if op.portada:
        portada(op.portada)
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

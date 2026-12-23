#!/usr/bin/env python3
"""Arma y actualiza los repositorios de las versiones especializadas (docs/desarrollo/VERSIONES.md).

Cada carpeta versiones/<id>/ cuyo `repositorio` es de la organización broadcast-appliance es un
repositorio derivado. El repositorio es esa carpeta más lo común (el workflow, el README y la
licencia) y BASE, que dice con qué commit de este repositorio se compila. Todo menos BASE sale de
acá: lo que se cambia a mano en el derivado se pisa en la próxima vuelta.

  tools/derivados.py --lista
  tools/derivados.py --destino ../derivados                    # arma (o pone al día) las carpetas
  tools/derivados.py --destino ../derivados --base v2.3.0      # y además los pasa a esa base
  tools/derivados.py --destino ../derivados --subir            # clona lo que falte, commit y push
  tools/derivados.py --destino ../derivados --subir --compilar # y lanza la compilación de cada uno
  … maestros iglesias                                          # solo esos

Los repositorios tienen que existir en GitHub. --subir y --compilar usan `git` y `gh` con la cuenta
de quien lo corre. Publicar un release sigue siendo a mano (Actions → Compilar → «publicar»).
"""

import argparse
import json
import pathlib
import re
import shutil
import subprocess
import sys
import zlib
from concurrent.futures import ThreadPoolExecutor

RAIZ = pathlib.Path(__file__).resolve().parents[1]
VERSIONES = RAIZ / "versiones"
PLANTILLA = VERSIONES / "plantilla"
ORGANIZACION = "broadcast-appliance"
WORKFLOW = ".github/workflows/compilar.yml"


def derivados() -> dict:
    """{id: version.json} de las versiones que tienen repositorio propio."""
    out = {}
    for f in sorted(VERSIONES.glob("*/version.json")):
        v = json.loads(f.read_text(encoding="utf-8"))
        if f.parent != PLANTILLA and v["repositorio"].startswith(ORGANIZACION + "/"):
            out[v["id"]] = v
    return out


def _titulos() -> dict:
    indice = RAIZ / "assets/idiomas/es/guias/escenarios/indice.json"
    return {e["id"]: e["titulo"] for e in json.loads(indice.read_text(encoding="utf-8"))}


def _para_que(v: dict) -> str:
    """La primera línea de su interfaz: para quién es."""
    f = RAIZ / "src/app/qml/interfaces" / f"{v['interfaz']}.qml"
    return f.read_text(encoding="utf-8").splitlines()[0].removeprefix("// ")


# Las capturas del programa andando: versiones/<id>/capturas/<archivo>.png (las que haya, en este orden).
CAPTURAS = {
    "inicio": "Al abrir: elegís una plantilla o seguís con lo guardado.",
    "trabajo": "Trabajando: lo que se ve y lo propio del oficio, en una pantalla.",
    "preparar": "Preparar, paso a paso.",
    "temas": "Los temas: se cambian con un toque.",
}


INTERFACES = RAIZ / "src/app/qml/interfaces"


def _temas(v: dict) -> list[str]:
    """Los nombres de los temas de su ventana (los de una interfaz propia, si los tiene)."""
    propia = VERSIONES / v["id"] / f"{v['interfaz']}.qml"
    qml = propia if propia.is_file() else INTERFACES / f"{v['interfaz']}.qml"
    return re.findall(r'\{ id: "\w+", nombre: qsTr\("([^"]+)"\)', qml.read_text(encoding="utf-8")) if qml.is_file() else []


def _capturas(v: dict) -> str:
    hay = [(n, que) for n, que in CAPTURAS.items() if (VERSIONES / v["id"] / "capturas" / f"{n}.png").is_file()]
    return "".join(f"\n![{que}](capturas/{n}.png)\n\n*{que}*\n" for n, que in hay)


def readme(v: dict) -> str:
    titulos = _titulos()
    lista = "\n".join(f"- {titulos[p]}" for p in v["plantillas"])
    temas = _temas(v)
    detalle = f"\nTemas para elegir con un toque: {', '.join(temas[:-1])} y {temas[-1]}.\n" if len(temas) > 1 else ""
    if v.get("asistente") == "elegir":
        detalle += ("\nTrae un asistente al que se le pide en palabras. La primera vez se elige con qué anda: Claude o\n"
                    "Antigravity con la cuenta de cada persona o, en «Avanzado», OpenCode o una clave de API.\n")
    return f"""# {v["nombre"]}

{_para_que(v)}
{_capturas(v)}
Es una versión de [Broadcast Appliance](https://github.com/blairq/broadcast-appliance): el mismo motor,
con una ventana hecha para ese trabajo y solo lo que hace falta. Trae las plantillas de:

{lista}
{detalle}
## Este repositorio

No tiene el código del programa: dice cómo se arma esta versión. Lo genera `tools/derivados.py` del
repositorio base a partir de `versiones/{v["id"]}/`, así que **los cambios se hacen allá**: lo que se
edite acá se pisa.

| Archivo | Qué es |
|---|---|
| `version.json` | el nombre, la ventana, qué módulos no trae y qué plantillas ofrece |
| `BASE` | con qué versión de la base se compila; se actualiza sola cuando sale una nueva y pasa las pruebas |
| `{WORKFLOW}` | compila y prueba para Windows y Linux; publicar es a mano |

Software libre, GPL-3.0, como la base.
"""


def workflow(v: dict, ci: str) -> str:
    """El de la plantilla, llamando al CI de la base en `ci` y a una hora propia (no todos juntos)."""
    t = (PLANTILLA / WORKFLOW).read_text(encoding="utf-8")
    n = zlib.crc32(v["id"].encode())
    t, a = re.subn(r'cron: "[^"]*"', f'cron: "{n % 60} {4 + n // 60 % 6} * * *"', t)
    t, b = re.subn(r"(ci\.yml@)\S+", rf"\g<1>{ci}", t)
    if a != 1 or b != 1:
        raise SystemExit(f"{WORKFLOW} de la plantilla cambió de forma: revisá tools/derivados.py")
    return t


def armar(v: dict, carpeta: pathlib.Path, base: str = "", ci: str = "") -> None:
    """Deja en `carpeta` el repositorio de `v`. Sin `base` conserva la que tenía."""
    anterior = carpeta / "BASE"
    fijada = base or (anterior.read_text(encoding="utf-8").strip() if anterior.is_file() else "master")
    viejo = carpeta / WORKFLOW
    if not ci:
        m = re.search(r"ci\.yml@(\S+)", viejo.read_text(encoding="utf-8")) if viejo.is_file() else None
        ci = m.group(1) if m else "master"
    if carpeta.exists():
        for x in carpeta.iterdir():
            if x.name != ".git":
                shutil.rmtree(x) if x.is_dir() else x.unlink()
    shutil.copytree(VERSIONES / v["id"], carpeta, dirs_exist_ok=True)
    shutil.copy(RAIZ / "LICENSE", carpeta / "LICENSE")
    (carpeta / "README.md").write_text(readme(v), encoding="utf-8")
    (carpeta / "BASE").write_text(fijada + "\n", encoding="utf-8")
    viejo.parent.mkdir(parents=True, exist_ok=True)
    viejo.write_text(workflow(v, ci), encoding="utf-8")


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
        _correr("gh", "api", "-X", "POST", f"repos/{v['repositorio']}/actions/workflows/compilar.yml/dispatches", "-f", "ref=main")
        hecho += ", compilando"
    return hecho


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("ids", nargs="*", help="cuáles (sin ninguno: todos)")
    p.add_argument("--lista", action="store_true", help="dice cuáles hay y termina")
    p.add_argument("--destino", type=pathlib.Path, help="la carpeta donde quedan, una por versión")
    p.add_argument("--base", default="", help="tag, commit o rama con la que se compilan (sin esto, la que tenían)")
    p.add_argument("--ci", default="", help="de qué tag, commit o rama se usa ci.yml (sin esto, el que tenían; nuevo: master)")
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

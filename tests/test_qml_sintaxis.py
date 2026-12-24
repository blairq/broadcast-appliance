"""La sintaxis de cada .qml, con el mismo qmlcachegen que lo compila en el programa: un paréntesis
mal puesto se ve acá y no a los minutos de compilar. Hace falta `pip install pyside6-essentials`
(o qmlcachegen en BA_QMLCACHEGEN); sin él se saltea."""
import importlib.util
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent


def herramienta():
    if os.environ.get("BA_QMLCACHEGEN"):
        return Path(os.environ["BA_QMLCACHEGEN"])
    spec = importlib.util.find_spec("PySide6")
    if spec is None or not spec.submodule_search_locations:
        return None
    base = Path(list(spec.submodule_search_locations)[0])
    for r in ("Qt/libexec/qmlcachegen", "qmlcachegen.exe"):
        if (base / r).exists():
            return base / r
    return None


def test_todo_el_qml_se_puede_leer(tmp_path):
    gen = herramienta()
    if gen is None:
        pytest.skip("sin qmlcachegen (pip install pyside6-essentials)")
    qmls = sorted(p for d in ("src", "versiones", "assets") for p in (RAIZ / d).rglob("*.qml"))
    assert len(qmls) > 100
    ambiente = dict(os.environ, LC_ALL="C.UTF-8")

    def leer(par):
        i, qml = par
        r = subprocess.run([str(gen), "--only-bytecode", "-o", str(tmp_path / f"{i}.qmlc"), str(qml)],
                           capture_output=True, text=True, encoding="utf-8", env=ambiente)
        return "" if r.returncode == 0 else f"{qml.relative_to(RAIZ)}: {(r.stderr or r.stdout).strip()[-400:]}"

    with ThreadPoolExecutor() as hilos:
        mal = [m for m in hilos.map(leer, enumerate(qmls)) if m]
    assert not mal, "\n".join(mal)

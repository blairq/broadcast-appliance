"""Los JSON del repositorio se leen, y ningún archivo quedó con las marcas de una unión a medias."""
import json
import pathlib
import re
import subprocess

RAIZ = pathlib.Path(__file__).resolve().parents[1]


def _archivos(*patrones):
    salida = subprocess.run(["git", "ls-files", "-z", *patrones], cwd=RAIZ, capture_output=True, text=True, check=True).stdout
    return [RAIZ / f for f in salida.split("\0") if f and (RAIZ / f).is_file()]


def test_los_json_se_leen():
    mal = []
    for f in _archivos("*.json"):
        try:
            json.loads(f.read_text(encoding="utf-8-sig"))
        except ValueError as e:
            mal.append(f"{f.relative_to(RAIZ)}: {e}")
    assert mal == []


def test_sin_marcas_de_union():
    marca = re.compile(rb"^(<{7}|>{7}) ", re.M)
    assert [str(f.relative_to(RAIZ)) for f in _archivos("src", "assets", "tools", "tests", "versiones", "cmake", "i18n", "docs")
            if f.stat().st_size < 20_000_000 and marca.search(f.read_bytes())] == []

"""Cada herramienta del asistente, con un nombre que no se repite y su caso en la prueba de la búsqueda.

Dos con el mismo nombre no dan error al compilar: una tapa a la otra, y el asistente llama a la que no es.
"""
import collections
import json
import pathlib
import re

RAIZ = pathlib.Path(__file__).resolve().parents[1]
NOMBRES = [n for f in sorted((RAIZ / "src/app").rglob("*.cpp")) if "tests" not in f.parts
           for n in re.findall(r'\bt\.name = "([a-z0-9_]+)"', f.read_text(encoding="utf-8"))]


def test_no_hay_dos_herramientas_con_el_mismo_nombre():
    assert len(NOMBRES) > 500
    assert not [n for n, veces in collections.Counter(NOMBRES).items() if veces > 1]


def test_cada_herramienta_tiene_su_caso_en_la_busqueda():
    casos = json.loads((RAIZ / "src/app/tests/datos/busqueda-catalogo.json").read_text(encoding="utf-8"))
    casos = casos if isinstance(casos, list) else next(v for v in casos.values() if isinstance(v, list))
    assert not sorted(set(NOMBRES) - {c["herramienta"] for c in casos})

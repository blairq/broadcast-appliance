"""La página de la asamblea (versiones/asambleas/web/pagina.js): con coeficiente, cada barra mide el
porcentaje que tiene escrito al lado, sobre la base de su mayoría, y dice cuál es esa base.

Antes la barra era la parte de lo votado: 20,84 % a favor y nadie en contra salía llena.
"""
import re
from pathlib import Path

PAGINA = Path(__file__).resolve().parents[1] / "versiones" / "asambleas" / "web" / "pagina.js"


def _cuenta() -> str:
    js = PAGINA.read_text(encoding="utf-8")
    m = re.search(r"function cuenta\(a\) \{(.*?)\n  \}", js, re.S)
    assert m, "pagina.js arma la cuenta de votos en cuenta(a)"
    return m.group(1)


def test_la_barra_mide_el_porcentaje_escrito():
    c = _cuenta()
    ancho = re.search(r'"--ancho": (.*?) \+ "%"', c)
    assert ancho, "cada barra lleva su ancho"
    assert "pesa ? f[2]" in ancho.group(1), "con coeficiente, el ancho es el porcentaje (f[2]), no una parte del total"
    assert "Math.min(100" in ancho.group(1)


def test_dice_sobre_que_es_el_porcentaje():
    c = _cuenta()
    for base in ("de todos los miembros, deban o no", "de los miembros que pueden votar", "de los presentes o representados"):
        assert f"Los porcentajes son del coeficiente {base}." in c

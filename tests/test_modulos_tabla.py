"""La tabla de cmake/BaModulos.cmake (qué archivos son de cada módulo) dice la verdad.

Un módulo excluido no se compila: si la tabla nombra un archivo que usa alguien más, la versión
chica no compila; si no coincide con src/core/modulos/Modulos.cpp, se excluye de más o de menos.
"""

import re
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
APP = RAIZ / "src" / "app"
QML = APP / "qml"


def _catalogo():
    t = (RAIZ / "src/core/modulos/Modulos.cpp").read_text(encoding="utf-8")
    t = t[t.index("c = {") : t.index("return c;")]
    mods = {}
    for m in re.split(r'\n        \{"', t)[1:]:
        ident = m.split('"')[0]
        listas = [re.findall(r'"([a-z_]+)"', x) for x in re.findall(r'\{((?:"[a-z_]+"(?:,\s*)?)*)\}', m)]
        assert len(listas) == 4, f"no se entiende la entrada de «{ident}»"
        mods[ident] = {"DEPENDE": listas[0], "paginas": listas[1], "herramientas": listas[3]}
    return mods


def _tabla():
    t = (RAIZ / "cmake/BaModulos.cmake").read_text(encoding="utf-8")
    mods = {}
    for cuerpo in re.findall(r"^ba_modulo\(([^)]*)\)", t, re.M):
        palabras = cuerpo.split()
        m = {"DEPENDE": [], "FUENTES": [], "VISTAS": [], "TESTS": []}
        lista = None
        for p in palabras[1:]:
            if p in m:
                lista = m[p]
            else:
                lista.append(p)
        mods[palabras[0]] = m
    return mods


CATALOGO, TABLA = _catalogo(), _tabla()


def _modulo_de(herramienta):
    for ident, m in CATALOGO.items():
        for f in m["herramientas"]:
            if herramienta.startswith(f) if f.endswith("_") else herramienta == f:
                return ident
    return ""


def _con_dependientes(ident):
    """El módulo y los que se van con él."""
    s = {ident}
    while True:
        mas = {i for i, m in CATALOGO.items() if s & set(m["DEPENDE"])} | s
        if mas == s:
            return s
        s = mas


def test_mismos_modulos_y_dependencias():
    assert list(TABLA) == list(CATALOGO)
    for ident, m in TABLA.items():
        assert m["DEPENDE"] == CATALOGO[ident]["DEPENDE"], ident


def test_los_archivos_existen_y_son_de_uno_solo():
    vistos = {}
    for ident, m in TABLA.items():
        for f in [APP / x for x in m["FUENTES"]] + [QML / x for x in m["VISTAS"]]:
            assert f.is_file(), f"{ident}: no existe {f}"
            assert f not in vistos, f"{f} está en {ident} y en {vistos[f]}"
            vistos[f] = ident


def test_las_herramientas_que_se_sacan_son_del_modulo():
    for ident, m in TABLA.items():
        for f in m["FUENTES"]:
            if not f.startswith("mcp/"):
                continue
            nombres = re.findall(r'\.name = "([a-z_0-9]+)"', (APP / f).read_text(encoding="utf-8"))
            assert nombres, f
            ajenas = [n for n in nombres if _modulo_de(n) not in _con_dependientes(ident)]
            assert not ajenas, f"{f} se saca con «{ident}» y tiene herramientas de otros: {ajenas}"


def test_ninguna_vista_que_queda_nombra_una_que_se_saca():
    """Un tipo QML que falta rompe el archivo entero que lo nombra: se cargan por archivo (Loader)."""
    for ident in TABLA:
        afuera = {v for i in _con_dependientes(ident) for v in TABLA[i]["VISTAS"]}
        tipos = {Path(v).stem for v in afuera}
        if not tipos:
            continue
        usa = re.compile(r"^[^/\n]*\b(" + "|".join(sorted(tipos)) + r")\s*\{", re.M)
        for f in QML.rglob("*.qml"):
            if str(f.relative_to(QML)).replace("\\", "/") in afuera:
                continue
            hay = usa.search(f.read_text(encoding="utf-8"))
            assert not hay, f"sin «{ident}», {f.relative_to(RAIZ)} no carga: nombra {hay.group(1)}"


def test_cada_pagina_del_modulo_esta_en_sus_vistas():
    paginas = re.search(r"readonly property var paginas: \[(.*?)\]", (QML / "Marco.qml").read_text(encoding="utf-8"), re.S)
    nombres = re.findall(r'"([A-Za-z]*)"', paginas.group(1))
    for n in nombres:
        assert n == "" or (QML / "pages" / f"{n}Page.qml").is_file(), n
    # Ninguna página queda sin figurar en la lista de la ventana.
    assert {p.stem[:-4] for p in (QML / "pages").glob("*Page.qml")} == {n for n in nombres if n}
    for ident, m in CATALOGO.items():
        propias = [v for v in TABLA[ident]["VISTAS"] if v.startswith("pages/")]
        assert len(propias) == len(m["paginas"]), f"{ident}: {propias} y {m['paginas']}"

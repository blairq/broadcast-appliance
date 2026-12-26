"""El árbol de resultados: un dibujo, un juego de temas y un plugin que lee lo que se pega."""
import importlib.util
import json
import os
import pathlib
import re
import subprocess
import sys
import types

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
CLAVES = ("fondo", "tinta", "tenue", "principal", "sobrePrincipal", "acento", "sobreAcento", "tarjeta", "linea")


def _modulo(nombre, ruta):
    espec = importlib.util.spec_from_file_location(nombre, ruta)
    m = importlib.util.module_from_spec(espec)
    espec.loader.exec_module(m)
    return m


def _plugin(monkeypatch):
    """plugin.py sin el SDK: solo interesa lo que calcula."""
    class Falso:
        def grafico(self, *_, **__):
            return lambda f: f

        def correr(self):
            pass
    monkeypatch.setitem(sys.modules, "ba_plugin", types.SimpleNamespace(Plugin=Falso))
    return _modulo("arbol_plugin", RAIZ / "assets/plugins/arbol-resultados/plugin.py")


def _temas_del_motor():
    cpp = (RAIZ / "src/app/oficio/Torneo.cpp").read_text(encoding="utf-8")
    tabla = re.search(r"kTemas\[\] = \{(.*?)\n\};", cpp, re.S)[1]
    filas = [re.findall(r'"([^"]*)"', f) for f in re.findall(r"\{(.*?)\}", tabla, re.S)]
    return {f[0]: dict(zip(CLAVES, f[1:])) for f in filas}


def test_las_copias_del_dibujo_estan_al_dia():
    viejos = [str(f.relative_to(RAIZ)) for f, t in _modulo("generar_arbol", RAIZ / "tools/generar/arbol.py").salidas()
              if f.read_text(encoding="utf-8") != t]
    assert not viejos, "correr tools/generar/arbol.py"


def test_los_temas_del_arbol_son_los_de_la_ventana(monkeypatch):
    qml = (RAIZ / "src/app/qml/interfaces/Deportes.qml").read_text(encoding="utf-8")
    ventana = {m[1]: dict(re.findall(r'(\w+): "(#\w+)"', m[2])) for m in re.finditer(r'\{ id: "(\w+)", nombre:.*?color: \{(.*?)\}', qml, re.S)}
    motor = _temas_del_motor()
    assert len(ventana) == 4 and ventana == {k: motor[k] for k in ventana}
    plugin = _plugin(monkeypatch)
    assert {k: dict(zip(CLAVES, v)) for k, v in plugin.TEMAS.items()} == motor


def test_se_pegan_los_partidos(monkeypatch):
    p = _plugin(monkeypatch)
    rondas, campeon = p.leer("Semifinales:\nUnión Sur 2 - 1 La Ribera\nEste 1 (4) - 1 (3) Oeste\n\nFinal:\nUnión Sur - Este | 18:30")
    assert [r["n"] for r in rondas] == ["Semifinales", "Final"] and campeon == ""
    a, b = rondas[0]["p"]
    assert (a["l"], a["tl"], a["tv"], a["v"], a["g"]) == ("Unión Sur", 2, 1, "La Ribera", "local")
    assert (b["pl"], b["pv"], b["g"]) == (4, 3, "local")
    assert rondas[1]["p"][0]["h"] == "18:30" and rondas[1]["p"][0]["tl"] == ""
    assert p.leer("Final:\nNorte 0 - 3 Sur")[1] == "Sur"
    assert p.leer("Final:\nNorte 0 - Sur 3")[1] == "Sur"
    # Con la primera ronda alcanza: lo que falta hasta la final queda en blanco.
    assert [len(r["p"]) for r in p.leer("A - B\nC - D\nE - F\nG - H")[0]] == [4, 2, 1]
    assert p.leer("cualquier cosa")[0] == []


def test_el_plugin_devuelve_el_dibujo_con_los_valores(monkeypatch):
    p = _plugin(monkeypatch)
    qml = p.arbol({"titulo": 'Copa "Sur"', "tema": "pizarra", "partidos": "Final:\nNorte 1 - 0 Sur", "llave": ""})["qml"]
    assert r'property string titulo: "Copa \"Sur\""' in qml and 'property string campeon: "Norte"' in qml
    assert 'property color fondo: "#16181d"' in qml


def test_la_ficha_del_plugin_esta_en_los_dos_idiomas():
    ficha = json.loads((RAIZ / "assets/plugins/arbol-resultados/plugin.json").read_text(encoding="utf-8"))
    assert "bracket" in ficha["nombre"] and "In English" in ficha["descripcion"]


NOMBRES = ["Club Social y Deportivo Defensores de Villa Luro", "Asociación Atlética Independiente Rural", "Centro Juventud Unida del Oeste",
           "Deportivo Municipal de Las Lomas", "Unión Sur", "Norte Fútbol", "Defensores del Puente", "Atlético Pinares"]
# Dibuja la llave que le pasan y cuenta qué nombres no entraron enteros. Aparte: una sola aplicación de Qt por proceso.
DIBUJAR = """
import json, sys
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
app = QGuiApplication([])
casos, salida = json.load(sys.stdin), []
def hijos(x):
    for h in x.childItems():
        yield h
        yield from hijos(h)
for v in casos:
    vista = QQuickView()
    vista.setInitialProperties(v)
    vista.setSource(QUrl.fromLocalFile(sys.argv[1]))
    vista.show()
    r = vista.rootObject()
    r.setProperty("pasa", False)
    partes, vistos, cortados = r.property("partes"), set(), set()
    for n in range(partes):
        r.setProperty("parte", n)
        app.processEvents()
        vista.grabWindow()
        for t in hijos(r):
            if t.objectName() == "nombre" and t.property("text"):
                vistos.add(t.property("text"))
                if t.property("truncated") or t.property("contentHeight") > t.height() + 1 or t.property("contentWidth") > t.width() + 1:
                    cortados.add(t.property("text"))
    salida.append({"partes": partes, "vistos": sorted(vistos), "cortados": sorted(cortados)})
    vista.close()
print(json.dumps(salida))
"""


def _llave(equipos, **mas):
    """Una llave de esa cantidad con nombres largos: la mitad jugada y la otra con hora."""
    nombres = [f"{NOMBRES[i % 8]}{' B' * (i // 8)}" for i in range(equipos)]
    rondas, n = [], equipos // 2
    while n:
        primera = not rondas
        rondas.append({"n": "Dieciseisavos de final", "p": [
            {"l": nombres[i * 2] if primera else "", "v": nombres[i * 2 + 1] if primera else "", "sl": "AAA", "sv": "BBB", "cl": "#137a3e", "cv": "#c81e2b",
             "tl": 2 if primera and i % 2 else "", "tv": 1 if primera and i % 2 else "", "g": "local" if primera and i % 2 else None, "h": "" if i % 2 else "10:30"}
            for i in range(n)]})
        n //= 2
    return dict({"titulo": "Copa de Inferiores 2026", "llave": json.dumps(rondas)}, **mas), nombres


def test_ningun_nombre_sale_cortado():
    if importlib.util.find_spec("PySide6") is None or importlib.util.find_spec("PySide6.QtQuick") is None:
        pytest.skip("sin PySide6 (pip install pyside6-essentials)")
    casos = {n: _llave(n) for n in (4, 8, 16, 32, 64)}
    casos |= {f"{n} con la final en el medio": _llave(n, forma="centro") for n in (8, 16, 32)}
    ambiente = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
    r = subprocess.run([sys.executable, "-c", DIBUJAR, str(RAIZ / "assets/plugins/arbol-resultados/arbol.qml")], capture_output=True, text=True,
                       encoding="utf-8", input=json.dumps([c[0] for c in casos.values()]), env=ambiente, timeout=120)
    assert r.returncode == 0, r.stderr[-800:]
    for (n, (_, nombres)), x in zip(casos.items(), json.loads(r.stdout.splitlines()[-1])):
        assert x["cortados"] == [], f"{n} equipos"
        assert set(nombres) <= set(x["vistos"]), f"{n} equipos: falta alguno"
        assert x["partes"] == {32: 3, 64: 5, "16 con la final en el medio": 2, "32 con la final en el medio": 3}.get(n, 1), f"{n} equipos"


def _contraste(a, b):
    def luz(c):
        x = [int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)]
        r, g, b = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in x]
        return 0.2126 * r + 0.7152 * g + 0.0722 * b
    claro, oscuro = sorted((luz(a), luz(b)), reverse=True)
    return (claro + 0.05) / (oscuro + 0.05)


def test_cada_tema_se_lee():
    for tema, c in _temas_del_motor().items():
        for letra, fondo in (("tinta", "fondo"), ("tenue", "fondo"), ("tinta", "tarjeta"), ("tenue", "tarjeta"),
                             ("sobrePrincipal", "principal"), ("sobreAcento", "acento")):
            assert _contraste(c[letra], c[fondo]) >= 4.5, f"{tema}: {letra} sobre {fondo}"

"""El árbol de resultados: un dibujo, un juego de temas y un plugin que lee lo que se pega."""
import importlib.util
import pathlib
import re
import sys
import types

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

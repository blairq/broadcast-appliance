"""El mural de egresados (assets/graficos/mural-egresados): qué nombres se ven, dónde y con qué colores."""

import json
import pathlib
import re
import shutil
import subprocess

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
CARPETA = RAIZ / "assets/graficos/mural-egresados"
QML = (CARPETA / "grafico.qml").read_text("utf-8")
con_node = pytest.mark.skipif(not shutil.which("node"), reason="sin node")


def gente(n, ya):
    return json.dumps([{"id": str(i), "n": f"Nombre Apellido {i}", "g": str(i * 2 // n), "t": f"6.º {'AB'[i * 2 // n]}", "ya": i < ya}
                       for i in range(n)])


def armar(*casos):
    """La función del gráfico, corrida tal cual está."""
    js = re.search(r"--- armar:.*?\n(.*?)\n\s*// --- fin de armar", QML, re.S).group(1)
    r = subprocess.run(["node", "-e", js + "\nconsole.log(JSON.stringify(JSON.parse(require('fs').readFileSync(0)).map(armar)))"],
                       input=json.dumps(casos), capture_output=True, text=True, timeout=30)
    assert r.returncode == 0, r.stderr
    return json.loads(r.stdout)


def textos(m, clase=None):
    return [p["texto"] for p in m["piezas"] if clase in (None, p["clase"])]


@con_node
def test_suma_a_quien_ya_paso():
    m, todos = armar({"personas": gente(10, 3), "actual": "2"}, {"personas": gente(10, 3), "actual": "2", "quienes": "todos"})
    assert textos(m, "ya") == ["Nombre Apellido 0", "Nombre Apellido 1"]
    assert textos(m, "nuevo") == ["Nombre Apellido 2"]
    assert textos(m, "curso") == ["6.º A"], "el curso que no empezó no se anuncia"
    assert len(textos(todos, "falta")) == 7 and textos(todos, "curso") == ["6.º A", "6.º B"]


@con_node
def test_no_salta_con_cada_nombre():
    antes, despues = armar(*({"personas": gente(60, n), "actual": ""} for n in (5, 6)))
    assert antes["letra"] == despues["letra"]
    assert despues["piezas"][:len(antes["piezas"])] == antes["piezas"]


@con_node
def test_entra_en_la_pantalla():
    casos = [(n, u) for n in (1, 24, 60, 110, 240, 400) for u in (0, n // 2, n - 1)]
    for (n, u), m in zip(casos, armar(*({"personas": gente(n, u + 1), "actual": str(u), "titulo": "Promoción", "quienes": "todos"}
                                        for n, u in casos)), strict=True):
        assert f"Nombre Apellido {u}" in textos(m, "nuevo"), "se ve a quien acaba de pasar"
        assert m["letra"] >= 36, "se lee desde el fondo"
        for p in m["piezas"]:
            assert p["x"] + p["ancho"] <= 1920 and p["y"] + m["letra"] * 1.4 <= 1080


@con_node
def test_al_cierre_pasan_los_doscientos():
    caso = {"personas": gente(200, 200), "titulo": "Promoción", "termino": "si"}
    hojas = armar(caso)[0]["conGente"]
    assert hojas == list(range(len(hojas))) and 2 <= len(hojas) <= 5
    vistos = [n for m in armar(*({**caso, "hoja": h} for h in hojas)) for n in textos(m, "ya")]
    assert vistos == [f"Nombre Apellido {i}" for i in range(200)], "recorriendo las hojas salen todos, una vez cada uno"
    for m in armar(*({**caso, "hoja": h} for h in hojas)):
        assert m["piezas"][0]["clase"] == "curso", "cada hoja dice de qué curso es"


@con_node
def test_un_nombre_largo_no_achica_a_los_demas():
    corto = json.loads(gente(45, 45))
    largo = [*corto[:-1], {**corto[-1], "n": "María de los Milagros Fernández Etcheverry"}]
    uno, otro = armar({"personas": json.dumps(corto)}, {"personas": json.dumps(largo)})
    assert uno["letra"] == otro["letra"] and otro["hojas"] == 1


@con_node
def test_el_titulo_de_un_curso_no_queda_solo_al_pie():
    for m in armar(*({"personas": json.dumps([{"id": str(i), "n": f"Nombre Apellido {i}", "g": str(i // k), "t": f"Curso {i // k}", "ya": True}
                                              for i in range(60)])} for k in range(3, 15))):
        for a, b in zip(m["piezas"], m["piezas"][1:], strict=False):
            assert a["clase"] != "curso" or a["x"] == b["x"]


@con_node
def test_al_terminar_nadie_queda_apagado():
    m, = armar({"personas": gente(10, 8), "quienes": "todos", "termino": "si"})
    assert not textos(m, "falta") and len(textos(m, "ya")) == 10


@con_node
def test_un_curso_y_datos_rotos():
    m, *rotos = armar({"personas": gente(10, 10), "grupo": "1", "columnas": "2"}, {}, {"personas": "{mal"},
                      {"personas": "[1, null]", "columnas": "x"})
    assert m["titulo"] == "6.º B" and len(textos(m)) == 5
    assert all(r["piezas"] == [] for r in rotos)


def test_sin_lista_no_inventa_a_nadie():
    de_fabrica = {p["clave"]: p["porDefecto"] for p in json.loads((CARPETA / "grafico.json").read_text("utf-8"))["parametros"]}
    assert de_fabrica["personas"] == "[]" and de_fabrica["titulo"] == "" and de_fabrica["actual"] == ""


def test_los_nombres_van_como_texto():
    assert QML.count("textFormat: Text.PlainText") == len(re.findall(r"\bText \{", QML))


def test_los_colores_son_los_de_la_interfaz():
    css = (RAIZ / "versiones/actos/web/tema.css").read_text("utf-8")
    temas = re.findall(r"^        (\w+): \{ (fondo: .*?) \}", QML, re.M)
    assert {t for t, _ in temas} == {"patio", "otono", "primavera", "gala"}
    for tema, colores in temas:
        regla = re.search(rf'\[data-tema="{tema}"\] {{([^}}]*)}}', css).group(1)
        for k, v in re.findall(r'(\w+): "(#\w+)"', colores):
            nombre = re.sub("([A-Z])", lambda x: "-" + x[1].lower(), k)
            assert f"--{nombre}: {v};" in regla, f"{tema}: {k}"


def test_la_ficha_y_el_dibujo_dicen_lo_mismo():
    ficha = json.loads((CARPETA / "grafico.json").read_text("utf-8"))
    propias = set(re.findall(r"^    property string (\w+)", QML, re.M))
    assert {p["clave"] for p in ficha["parametros"]} == propias

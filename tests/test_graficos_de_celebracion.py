"""Los gráficos del proyector (letra-sala, orden-celebracion y letra-coro) reciben lo que les manda el cancionero.

Un parámetro que el gráfico no declara es un error recién al dibujarlo, en la mitad de una celebración.
"""
import json
import re

import pytest

GRAFICOS = ("letra-sala", "orden-celebracion", "letra-coro")


@pytest.mark.parametrize("nombre", GRAFICOS)
def test_cada_parametro_esta_en_el_dibujo(repo_root, nombre):
    carpeta = repo_root / "assets/graficos" / nombre
    ficha = json.loads((carpeta / "grafico.json").read_text(encoding="utf-8"))
    qml = (carpeta / "grafico.qml").read_text(encoding="utf-8")
    propiedades = set(re.findall(r"^    property (?:string|color|int) (\w+)", qml, re.M))
    assert {p["clave"] for p in ficha["parametros"]} == propiedades
    # Cambian en su lugar: sin esto cada estrofa volvería a entrar desde el negro.
    assert "cambio" in ficha and "property var anteriores" in qml and "property bool sinEntrada" in qml


def test_el_cancionero_manda_solo_lo_que_existe(repo_root):
    codigo = (repo_root / "src/app/oficio/Cancionero.cpp").read_text(encoding="utf-8")
    tramo = codigo[codigo.index("json enSala = {{"):codigo.index('v["efectos"]')]
    claves = {"letra-sala": set(re.findall(r'enSala\["(\w+)"\]', tramo)) | {"texto", "titulo", "sigue"},
              "orden-celebracion": {"renglones"},
              "letra-coro": set(re.findall(r'coro\["(\w+)"\]', tramo)) | {"hora"}}
    for lista, para in re.findall(r"for \(const char\* k : \{([^}]*)\}\)\s+(.*?);", tramo, re.S):
        nombres = set(re.findall(r'"(\w+)"', lista))
        claves["letra-sala"] |= nombres
        if "orden[k]" in para:
            claves["orden-celebracion"] |= nombres
        if "coro[k]" in para:
            claves["letra-coro"] |= nombres
    for nombre, van in claves.items():
        ficha = json.loads((repo_root / "assets/graficos" / nombre / "grafico.json").read_text(encoding="utf-8"))
        assert len(van) > 4 or nombre != "letra-sala"
        assert van <= {p["clave"] for p in ficha["parametros"]}, nombre


@pytest.mark.parametrize("idioma, letra, orden", [("es", "Para la sala", "El orden de hoy"), ("en", "For the room", "Today's order")])
def test_las_plantillas_traen_las_dos_escenas(repo_root, idioma, letra, orden):
    con = 0
    for archivo in (repo_root / "assets/demo" / idioma).glob("*/Config/app.json"):
        escenas = {e["name"]: e["sources"] for e in json.loads(archivo.read_text(encoding="utf-8"))["scenes"]}
        if letra not in escenas:
            continue
        con += 1
        # Van solas al proyector: ni la bandera ni una placa encima de la letra.
        assert len(escenas[letra]) == 1 and len(escenas[orden]) == 1
        assert (archivo.parents[1] / "Graficos/letra-sala/grafico.qml").is_file()
    assert con == 4

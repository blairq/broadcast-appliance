"""OurMatch: lo que la ventana pone al aire sola, los colores de sus placas y el inglés de su página."""
import importlib.util
import json
import pathlib
import re
import xml.etree.ElementTree as ET

RAIZ = pathlib.Path(__file__).resolve().parents[1]
PLANTILLAS = RAIZ / "versiones/deportes/plantillas"
MOTOR = (RAIZ / "src/app/oficio/Torneo.cpp").read_text(encoding="utf-8")


def _que_escribe_el_motor():
    return set(re.findall(r'\{"grafico", "([\w-]+)"\}', MOTOR))


def test_las_escenas_que_se_ponen_solas_llevan_graficos_del_motor():
    """El entretiempo de «Partido» mostraba una placa que nadie escribía: «‹Local› 0 - 0 ‹Visitante›» al aire."""
    solas = {"es": {"Cancha", "Entretiempo", "Resultado"}, "en": {"Field", "Halftime", "Result"}}
    escribe = _que_escribe_el_motor() | {"placa-titulo"}  # la placa aparece solo si alguien la muestra
    vistas = 0
    for f in sorted(PLANTILLAS.glob("*/*/Config/app.json")):
        for e in json.loads(f.read_text(encoding="utf-8"))["scenes"]:
            if e["name"] not in solas[f.parts[-4]]:
                continue
            vistas += 1
            usa = {s["settings"]["grafico"] for s in e["sources"] if s["id"] == "ba_grafico"}
            assert usa and usa <= escribe, f"{f.parts[-3]}, {e['name']}: {usa - escribe}"
    assert vistas == 12


def test_las_placas_aceptan_los_colores_de_la_llave():
    placa = {"panel", "texto", "texto2", "acento", "acento2"}
    colores = {"marcador": {"panel", "texto", "acento2", "sobreAcento2"}, "resultado": placa, "goleadores": placa, "posiciones": placa, "fixture": placa}
    for f in sorted(PLANTILLAS.glob("*/*/Graficos/*/grafico.json")):
        pide = colores.get(f.parent.name)
        if not pide:
            continue
        ficha = {p["clave"] for p in json.loads(f.read_text(encoding="utf-8"))["parametros"]}
        qml = f.with_name("grafico.qml").read_text(encoding="utf-8")
        assert pide <= ficha, f"{f}: {pide - ficha}"
        assert all(re.search(rf"^    property color {k}:", qml, re.M) for k in pide), f
    for torneo in ("es/Torneo", "en/Tournament"):
        assert {c.name for c in (PLANTILLAS / torneo / "Graficos").iterdir()} >= set(colores) | {"llave"}


def test_la_pagina_y_la_planilla_estan_enteras_en_ingles():
    espec = importlib.util.spec_from_file_location("extraer", RAIZ / "tools/i18n/extraer.py")
    extraer = importlib.util.module_from_spec(espec)
    espec.loader.exec_module(extraer)
    hay = {}
    for c in ET.parse(RAIZ / "i18n/ba_en.ts").getroot().iter("context"):
        hay[c.findtext("name")] = {m.findtext("source") for m in c.iter("message")
                                   if "".join(m.find("translation").itertext()).strip()}
    for archivo, contextos in (("web/pagina.js", ("web/evento", "web/comun")), ("control/planilla/planilla.js", ("web/control", "web/comun"))):
        js = (RAIZ / "versiones/deportes" / archivo).read_text(encoding="utf-8")
        textos = {extraer.de_js(m.group(2)) for m in extraer.JS_T.finditer(js)}
        assert len(textos) > 40
        faltan = sorted(textos - set().union(*(hay.get(c, set()) for c in contextos)))
        assert not faltan, f"{archivo}, sin inglés: {faltan}"


def test_lo_que_manda_el_telefono_esta_permitido():
    """«Terminar» desde el teléfono pedía una acción que el permiso no tenía: la computadora la rechazaba en silencio."""
    js = (RAIZ / "versiones/deportes/control/planilla/planilla.js").read_text(encoding="utf-8")
    pide = set(re.findall(r'\bpedir\("(\w+)"', js))
    assert {"tanto", "terminar", "resultado", "quitar_tarjeta", "deshacer"} <= pide
    permisos = json.loads((RAIZ / "versiones/deportes/control/planilla/permisos.json").read_text(encoding="utf-8"))
    solo = set(permisos["solo"]["oficio"])
    assert pide <= solo, f"el teléfono pide y no puede: {sorted(pide - solo)}"
    acciones = set(re.findall(r'accion == "(\w+)"', MOTOR)) | {"ver", "deshacer"}  # esas dos las atiende el oficio
    assert solo <= acciones, f"permitidas que el motor no conoce: {sorted(solo - acciones)}"


def test_cada_deporte_ofrece_lo_suyo():
    """En básquet, «Resultados» ofrecía penales y el marcador tarjetas: el motor dice qué usa cada deporte."""
    for nombre in ("colores", "desempate"):
        assert re.search(rf'\{{"{nombre}", (coloresDe|desempateDe)\(dep\)\}}', MOTOR), nombre
    assert re.search(r'if \(id == "basquet"\) return \{\};', MOTOR)
    recibe = json.loads((RAIZ / "versiones/deportes/control/planilla/permisos.json").read_text(encoding="utf-8"))["recibe"]["oficio"]
    assert {"vista.privado.colores", "vista.privado.desempate"} <= set(recibe)
    js = (RAIZ / "versiones/deportes/control/planilla/planilla.js").read_text(encoding="utf-8")
    datos = (RAIZ / "src/app/qml/interfaces/trabajo/TorneoDatos.qml").read_text(encoding="utf-8")
    for texto in (js, datos):
        assert "desempate" in texto and "colores" in texto
    # Las tarjetas que se ofrecen salen de la lista del deporte, no fijas.
    assert 'colores().includes(c)' in js
    for qml in ("TorneoPartido", "TorneoResultados"):
        assert 'd.usa(' in (RAIZ / f"src/app/qml/interfaces/trabajo/{qml}.qml").read_text(encoding="utf-8"), qml


def test_las_escenas_del_torneo_se_agregan_si_la_plantilla_no_las_trae():
    """Con «Evento deportivo local» se elegía cómo se ve la llave, pero no había cómo mostrarla al público; lo
    mismo las posiciones, los goleadores y el fixture."""
    datos = (RAIZ / "src/app/qml/interfaces/trabajo/TorneoDatos.qml").read_text(encoding="utf-8")
    boton = (RAIZ / "src/app/qml/interfaces/trabajo/TorneoAlPublico.qml").read_text(encoding="utf-8")
    assert "crearConGrafico(nueva, cual)" in boton
    sin = {e["name"] for e in json.loads((PLANTILLAS / "es/Evento deportivo local/Config/app.json").read_text(encoding="utf-8"))["scenes"]}
    usa = {}
    for f in ("TorneoLlave", "TorneoTabla", "TorneoResultados"):
        for cual in re.findall(r'TorneoAlPublico \{ datos: d; cual: "(\w+)"', (RAIZ / f"src/app/qml/interfaces/trabajo/{f}.qml").read_text(encoding="utf-8")):
            usa[cual] = f
    assert set(usa) == {"llave", "posiciones", "goleadores", "fixture"}, usa
    escenas = {"es": {}, "en": {}}
    for idioma, torneo in (("es", "Torneo"), ("en", "Tournament")):
        for e in json.loads((PLANTILLAS / idioma / torneo / "Config/app.json").read_text(encoding="utf-8"))["scenes"]:
            for s in e["sources"]:
                if s["id"] == "ba_grafico":
                    escenas[idioma].setdefault(s["settings"]["grafico"], e["name"])
    for cual in usa:
        # El gráfico viaja de fábrica, solo en OurMatch, igual al de la plantilla «Torneo».
        fabrica = RAIZ / "assets/graficos" / cual
        assert json.loads((fabrica / "grafico.json").read_text(encoding="utf-8"))["versiones"] == ["deportes"], cual
        assert (fabrica / "grafico.qml").read_text(encoding="utf-8") == (PLANTILLAS / "es/Torneo/Graficos" / cual / "grafico.qml").read_text(encoding="utf-8"), cual
        # La escena nueva se llama como la que busca la ventana, en los dos idiomas, y la plantilla suelta no la trae.
        busca = re.search(rf'{cual}: \["([^"]+)", "([^"]+)"\]', datos).groups()
        assert busca == (escenas["es"][cual], escenas["en"][cual]), cual
        assert f'{cual}: qsTr("{busca[0]}")' in datos, cual
        assert busca[0] not in sin, cual  # si algún día la trae, el botón ya no ofrece agregarla

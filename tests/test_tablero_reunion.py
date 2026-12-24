"""OurMeet: el tablero (assets/graficos/tablero-reunion) usa los temas de la ventana y los nombres que le manda la
herramienta «acuerdos»; sus plantillas, el enlace y las salidas cumplen lo que promete la ventana."""
import json
import re

import pytest

GRAFICO = "assets/graficos/tablero-reunion"
VENTANA = "src/app/qml/interfaces/Reuniones.qml"
TRABAJO = "src/app/qml/interfaces/trabajo"


def _contraste(a, b):
    def luz(c):
        v = [int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)]
        r, g, z = (x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in v)
        return 0.2126 * r + 0.7152 * g + 0.0722 * z
    x, y = sorted((luz(a), luz(b)))
    return (y + 0.05) / (x + 0.05)


def test_los_temas_son_los_de_la_ventana(repo_root):
    def temas(texto, patron):
        return {m[1]: dict(re.findall(r'(\w+): "(#[0-9a-f]{6})"', m[2])) for m in re.finditer(patron, texto, re.S)}

    ventana = temas((repo_root / "src/app/qml/interfaces/Reuniones.qml").read_text(encoding="utf-8"),
                    r'\{ id: "(\w+)", nombre.*?color: \{(.*?)\}')
    tablero = temas((repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8"), r"^        (\w+): \{(.*?)\}(?:,|$)".replace("^", "(?m:^)").replace("$", "(?m:$)"))
    assert set(tablero) == set(ventana) and len(tablero) == 4
    for t, colores in tablero.items():
        for c in ("fondo", "tinta", "tenue", "linea"):
            assert colores[c] == ventana[t][c], f"{t}: {c}"
        assert colores["acento"] in (ventana[t]["acento"], ventana[t]["principal"]), t
        for c in ("tinta", "tenue", "acento", "alerta"):
            assert _contraste(colores[c], colores["fondo"]) >= 4.5, f"{t}: «{c}» no se lee"


def test_ficha_dibujo_y_datos(repo_root):
    ficha = json.loads((repo_root / GRAFICO / "grafico.json").read_text(encoding="utf-8"))
    qml = (repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8")
    claves = {p["clave"] for p in ficha["parametros"]}
    assert claves <= set(re.findall(r"^    property \w+ (\w+):", qml, re.M))
    cpp = (repo_root / "src/app/oficio/Acuerdos.cpp").read_text(encoding="utf-8")
    datos = re.search(r'json r = \{\{"ahora", ahora\}.*?;', cpp)[0]
    assert set(re.findall(r'\{"(\w+)",', datos)) <= claves
    assert ficha["cambio"] is True and "sinEntrada" in qml


def _plantillas(repo_root, idioma):
    carpetas = sorted((repo_root / "versiones/reuniones/plantillas" / idioma).iterdir())
    assert len(carpetas) == 4
    return [(c, json.loads((c / "Config/app.json").read_text(encoding="utf-8"))) for c in carpetas]


@pytest.mark.parametrize("idioma", ["es", "en"])
def test_las_plantillas_son_de_una_reunion(repo_root, idioma):
    """El tablero va donde hay caras, nunca sobre un documento; en las cuatro se puede compartir la pantalla."""
    for carpeta, app in _plantillas(repo_root, idioma):
        todo = "".join(f.read_text(encoding="utf-8") for f in carpeta.rglob("*.json"))
        assert not re.search(r"Bandera|Conducción|[Tt]eleprompter", todo), carpeta.name
        con = 0
        for e in app["scenes"]:
            tipos = [f["id"] for f in e["sources"]]
            tablero = any(f["settings"].get("grafico") == "tablero-reunion" for f in e["sources"])
            mirar = any(t in ("screen_capture", "ba_pdf", "pdf_source") or "pdf" in t for t in tipos) \
                or any("contenido" in f["name"] or "content" in f["name"] for f in e["sources"])
            assert not (tablero and mirar), f"{carpeta.name}: {e['name']}"
            con += tablero
        assert con >= 1, carpeta.name
        assert {"Tu pantalla", "Your screen"} & {e["name"] for e in app["scenes"]}, carpeta.name


@pytest.mark.parametrize("idioma", ["es", "en"])
def test_los_atajos_de_avisos_no_tapan_la_camara(repo_root, idioma):
    """Lo que tapan «Avisos de Mac» y «Avisos de Windows» no pisa la cámara chica de «Tu pantalla»."""
    qml = (repo_root / TRABAJO / "Tapar.qml").read_text(encoding="utf-8")
    atajos = [tuple(map(float, m)) for m in re.findall(r"onClicked: raiz\.tapar\(([\d.]+), ([\d.]+), ([\d.]+), ([\d.]+)\)", qml)]
    assert len(atajos) == 2
    for carpeta, app in _plantillas(repo_root, idioma):
        for e in app["scenes"]:
            if e["name"] not in ("Tu pantalla", "Your screen"):
                continue
            chicas = [f["rect"] for f in e["sources"] if f["rect"][2] < 0.5]
            for x, y, w, h in chicas:
                for a, b, c, d in atajos:
                    assert x + w <= a or a + c <= x or y + h <= b or b + d <= y, carpeta.name


def test_no_se_transmite_sin_confirmar(repo_root):
    qml = (repo_root / VENTANA).read_text(encoding="utf-8")
    avanzado = re.search(r"avanzado: \[(.*?)\]", qml, re.S)[1]
    assert not re.search(r"salidas|youtube|twitch|facebook", avanzado)
    assert re.search(r"falta: reunion\.dichos\.every", qml)
    assert "caras: true" in qml  # quien no quiere aparecer se puede tapar desde «Salir en vivo»


def test_un_solo_enlace(repo_root):
    """El enlace para entrar, con su PIN, sale de un solo lado: ninguna otra tarjeta de la ventana pide el suyo."""
    ventana = (repo_root / VENTANA).read_text(encoding="utf-8")
    propias = set(re.findall(r"trabajo:(\w+)", ventana)) | {"GenteReunion", "ChatReunion"}
    assert "requestQr(" in (repo_root / TRABAJO / "SalaReunion.qml").read_text(encoding="utf-8")
    assert {"Invitar", "PaginaReunion"} <= propias, propias
    for pieza in propias:
        archivo = repo_root / TRABAJO / f"{pieza}.qml"
        assert not archivo.is_file() or "requestQr(" not in archivo.read_text(encoding="utf-8"), pieza


def test_lo_que_se_agrega_a_la_escena_tiene_nombre(repo_root):
    """El asistente y la ventana buscan lo tapado y el tablero por tipo; el nombre es el que lee la persona."""
    for f, nombre in (("Tapar.qml", "Tapado"), ("Tablero.qml", "Tablero de la reunión")):
        assert f'qsTr("{nombre}")' in (repo_root / TRABAJO / f).read_text(encoding="utf-8"), f

"""La lámina de quien recibe su diploma (assets/graficos/lamina-egresado): colores, datos y la ruta de la foto."""

import json
import pathlib
import re
import shutil
import subprocess

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
CARPETA = RAIZ / "assets/graficos/lamina-egresado"
QML = (CARPETA / "grafico.qml").read_text("utf-8")


def test_los_colores_son_los_de_la_version():
    css = (RAIZ / "versiones/actos/web/tema.css").read_text("utf-8")
    nombres = {"fondo": "fondo", "tinta": "tinta", "tenue": "tenue", "acento": "acento", "sobreAcento": "sobre-acento", "fuerte": "fuerte"}
    for tema in ("patio", "otono", "primavera", "gala"):
        aca = dict(re.findall(r'(\w+): "(#\w{6})"', re.search(rf"{tema}: \{{(.*?)\}}", QML).group(1)))
        alla = dict(re.findall(r"--([a-z-]+): (#\w{6});", re.search(rf'data-tema="{tema}"\] \{{(.*?)\}}', css).group(1)))
        assert aca == {k: alla[v] for k, v in nombres.items()}, tema


def test_recibe_todo_lo_que_manda_la_lista():
    motor = (RAIZ / "src/app/oficio/Nombres.cpp").read_text("utf-8")
    manda = re.search(r'"lamina-egresado"\},\n(.*?)\}\}\}\}\);', motor, re.S).group(1)
    claves = set(re.findall(r'\{"(\w+)",', manda)) - {"valores"}
    declara = {p["clave"] for p in json.loads((CARPETA / "grafico.json").read_text("utf-8"))["parametros"]}
    assert claves == declara == set(re.findall(r"property string (\w+): ", QML))
    assert 'si(visto, "cuidar")' in manda, "sin permiso de imagen no hay foto"


@pytest.mark.skipif(not shutil.which("node"), reason="sin node")
def test_la_ruta_de_la_foto():
    js = re.search(r"function direccion\(ruta\) \{.*?\n    \}", QML, re.S).group(0)
    rutas = ["/Users/a/Fotos 6.º A/Acosta #1.jpg", "C:\\Fotos\\Ñandú?.png", "\\\\servidor\\fotos\\a.jpg", ""]
    r = subprocess.run(["node", "-e", js + f";console.log(JSON.stringify({json.dumps(rutas)}.map(direccion)))"], capture_output=True, text=True, timeout=30)
    assert json.loads(r.stdout) == ["file:///Users/a/Fotos%206.%C2%BA%20A/Acosta%20%231.jpg", "file:///C:/Fotos/%C3%91and%C3%BA%3F.png",
                                    "file://servidor/fotos/a.jpg", ""]


def huella(texto):
    """La de src/app/graficos/DeFabrica.cpp: FNV-1a de 64 bits sin los «\\r»."""
    h = 0xCBF29CE484222325
    for b in texto.replace(b"\r", b""):
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def test_las_plantillas_llevan_la_lamina_de_ahora():
    """Un acto nuevo se lleva la copia de su plantilla: tiene que ser la de fábrica, no una con una falla vieja."""
    copias = sorted((RAIZ / "assets/demo").glob("*/*/Graficos/lamina-egresado/grafico.qml"))
    assert copias
    for c in copias:
        assert c.read_bytes() == (CARPETA / "grafico.qml").read_bytes(), c


def test_los_actos_ya_creados_reciben_la_de_ahora():
    """La 2.1.0 dejaba la lámina en blanco al cambiar de nombre. Los actos creados con ella tienen esa copia: con
    su huella en anteriores.txt, el programa la cambia por la de ahora al abrirlos (graficos/DeFabrica)."""
    lista = (CARPETA / "anteriores.txt").read_text("utf-8")
    huellas = {r.split("#")[0].strip() for r in lista.splitlines()} - {""}
    assert "749cde755a9b225c" in huellas
    assert huella((CARPETA / "grafico.qml").read_bytes()) not in huellas

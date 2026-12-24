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

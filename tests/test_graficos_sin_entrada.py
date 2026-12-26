"""Un cambio al aire no deja un gráfico a medio entrar.

Cuando el gráfico ya está en pantalla y cambian sus valores, el renderizador (src/grafico/Renderizador.cpp) arma
el gráfico, le pone los parámetros y DESPUÉS `sinEntrada: true`. Un gráfico que arranca su entrada al recibir un
valor y la corta al llegar `sinEntrada` queda en el primer cuadro: la lámina de cada egresado salía en blanco, con
el fondo pero sin foto, nombre ni frase. Acá se arma cada gráfico de fábrica que declara `sinEntrada` en ese orden
y su cuadro quieto tiene que ser el mismo que el de una entrada terminada.
"""
import importlib.util
import json
import os
import pathlib
import subprocess
import sys

import pytest

RAIZ = pathlib.Path(__file__).resolve().parent.parent
GRAFICOS = RAIZ / "assets/graficos"

# Datos para que se vea algo: sin ellos varios gráficos quedan vacíos y no hay nada que comparar.
GENTE = json.dumps([{"id": str(i), "n": f"Nombre Apellido {i}", "g": str(i * 2 // 10), "t": "6.º A", "ya": i < 3}
                    for i in range(10)])
DATOS = {
    "lamina-egresado": {"nombre": "Ana Paz", "curso": "6.º B", "mencion": "Abanderada", "frase": "Gracias a todos"},
    "mural-egresados": {"personas": GENTE, "actual": "2"},
    "tablero-reunion": {"ahora": "Presupuesto"},
}

ARMAR = r"""
import json, os, sys
os.environ["QT_QPA_PLATFORM"] = "offscreen"
os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QElapsedTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickWindow

app = QGuiApplication([])
motor = QQmlEngine()
qml, ancho, alto, par, salida = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), json.loads(sys.argv[4]), sys.argv[5]

def cuadro(opcionales, archivo):
    c = QQmlComponent(motor, QUrl.fromLocalFile(qml))
    raiz = c.create()
    assert raiz is not None, c.errorString()
    w = QQuickWindow()
    w.resize(ancho, alto)
    raiz.setParentItem(w.contentItem())
    raiz.setWidth(ancho)
    raiz.setHeight(alto)
    w.show()
    # Como el renderizador: los parámetros primero y los opcionales al final.
    for k in sorted(par):
        raiz.setProperty(k, par[k])
    for k, v in opcionales.items():
        raiz.setProperty(k, v)
    t = QElapsedTimer()
    t.start()
    while t.elapsed() < 1500:
        app.processEvents()
    w.grabWindow().save(archivo)
    w.close()

cuadro({}, salida + "-entrada.png")
cuadro({"sinEntrada": True}, salida + "-cambio.png")
"""


def con_sin_entrada():
    return sorted(d.name for d in GRAFICOS.iterdir()
                  if (d / "grafico.qml").exists() and "property bool sinEntrada" in (d / "grafico.qml").read_text("utf-8"))


def test_estan_los_que_se_cambian_al_aire():
    assert "lamina-egresado" in con_sin_entrada()


@pytest.mark.parametrize("grafico", con_sin_entrada())
def test_un_cambio_queda_igual_que_una_entrada_terminada(grafico, tmp_path):
    if importlib.util.find_spec("PySide6") is None:
        pytest.skip("sin PySide6")
    Image = pytest.importorskip("PIL.Image")
    ImageChops = pytest.importorskip("PIL.ImageChops")
    ficha = json.loads((GRAFICOS / grafico / "grafico.json").read_text("utf-8"))
    par = {}
    for p in ficha.get("parametros", []):
        v = p.get("ejemplo", p.get("porDefecto"))
        if v is not None and p["clave"] != "salidaEn":
            par[p["clave"]] = json.dumps(v) if isinstance(v, (list, dict)) else v
    par.update(DATOS.get(grafico, {}))
    guion = tmp_path / "armar.py"
    guion.write_text(ARMAR, encoding="utf-8")
    salida = str(tmp_path / grafico)
    r = subprocess.run([sys.executable, "-I", str(guion), str(GRAFICOS / grafico / "grafico.qml"), str(ficha.get("ancho", 1920)),
                        str(ficha.get("alto", 1080)), json.dumps(par), salida],
                       capture_output=True, text=True, encoding="utf-8", timeout=120, env={**os.environ})
    if r.returncode != 0 and ("No module" in r.stderr or "libEGL" in r.stderr):
        pytest.skip(r.stderr[-200:])
    assert r.returncode == 0, r.stderr[-1500:]
    entrada = Image.open(salida + "-entrada.png").convert("RGB")
    cambio = Image.open(salida + "-cambio.png").convert("RGB")
    assert entrada.size == cambio.size
    # Los bordes del texto pueden caer medio píxel corridos; un gráfico a medio entrar difiere en todo.
    peor = max(hasta for _, hasta in ImageChops.difference(entrada, cambio).getextrema())
    assert peor <= 60, f"{grafico}: con «sinEntrada» no queda como una entrada terminada (diferencia {peor})"

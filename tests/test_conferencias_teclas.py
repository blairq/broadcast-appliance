"""OurSummit: el pasador que el orador tiene en la mano pasa láminas y nada más, también con el desplegable
de «Láminas» abierto o enfocado y después de mandar un mensaje. Manda teclas y clics de verdad a la
ventana (tools/dev/ver-interfaz.py); sin PySide6 se saltea."""
import importlib.util
import json
import subprocess
import sys
import time
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
# Corre en otro proceso: ver-interfaz.py arma la ventana y, donde evaluaría «--ejecutar», entra `prueba`.
GUION = r'''
import importlib.util, json, sys
import PySide6.QtQml as Qml
from PySide6.QtCore import QMetaObject, QPointF, Qt
from PySide6.QtTest import QTest

TECLAS = {"Space": 1, "Right": 1, "Down": 1, "PageDown": 1, "Left": -1, "Up": -1, "PageUp": -1, "Home": 0, "End": 0, "Return": 0, "C": 0}

def prueba(win, js):
    def items(o, pasa):
        return [x for h in o.childItems() if h.isVisible() for x in ([h] if pasa(h) else []) + items(h, pasa)]
    def uno(pasa):
        return items(win.contentItem(), pasa)[0]
    def toca(o):
        QTest.mouseClick(win, Qt.LeftButton, Qt.NoModifier, o.mapToScene(QPointF(o.width() / 2, o.height() / 2)).toPoint())
        QTest.qWait(400)
    def tecla(n):
        js("Studio.hecho = []")
        QTest.keyClick(win, getattr(Qt, "Key_" + n))
        QTest.qWait(60)
        return json.loads(js("JSON.stringify(Studio.hecho.filter(h => /^(pdf|oficio):/.test(h)))"))
    def lista():
        return items(js("Overlay.overlay"), lambda x: x.property("highlighted") is not None and x.property("text") == "Uno")
    def combo():
        return uno(lambda x: x.property("displayText") is not None and x.property("currentIndex") is not None)
    salen = {}
    def ronda(nombre, antes=lambda: None):
        salen[nombre] = {}
        for n in TECLAS:
            antes()
            salen[nombre][n] = tecla(n)
    QTest.qWait(400)
    ronda("al entrar")
    toca(combo())
    salen["se abrió"] = len(lista())
    ronda("abierto")
    js("Studio.hecho = []")
    toca(lista()[0])
    salen["la misma"] = json.loads(js("JSON.stringify(Studio.hecho)"))
    ronda("después de elegir")
    toca(combo())
    tecla("Escape")
    QTest.qWait(300)
    salen["quedó abierto"] = len(lista())
    ronda("después de Esc")
    ronda("enfocado", lambda: QMetaObject.invokeMethod(combo(), "forceActiveFocus"))
    toca(uno(lambda x: x.property("text") == "Mensaje en su reloj"))
    toca(uno(lambda x: x.property("placeholderText") == "Otro mensaje, y Enter"))
    QTest.keyClick(win, Qt.Key_A)
    salen["mensaje"] = tecla("Return")
    ronda("después del mensaje")
    return json.dumps(salen)

class Expresion(Qml.QQmlExpression):
    def __init__(self, ctx, win, codigo):
        super().__init__(ctx, win, codigo)
        self.partes = ctx, win, codigo
    def evaluate(self):
        ctx, win, codigo = self.partes
        if codigo != "TECLAS":
            return super().evaluate()
        def js(c):
            v = Qml.QQmlExpression(ctx, win, c).evaluate()
            return v[0] if isinstance(v, tuple) else v
        return prueba(win, js)

Qml.QQmlExpression = Expresion
spec = importlib.util.spec_from_file_location("ver_interfaz", sys.argv.pop(1))
ver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ver)
sys.exit(ver.main())
'''


def charla(id, ahora, desde, quien, documento, **mas):
    minuto = 60000
    return {"id": id, "dia": "2027-05-14", "hora": "10:00", "horaEstimada": "10:00", "sala": "Auditorio", "titulo": "Charla de " + quien, "quien": quien,
            "nombres": [quien], "cargo": "", "tipo": "charla", "estado": "pendiente", "documento": documento, "video": "", "separado": "", "grabaArchivo": "",
            "contacto": "", "nota": "", "prueba": "ok", "laminas": "probada", "minutos": 30, "inicioMs": ahora + desde * minuto,
            "terminaMs": ahora + (desde + 30) * minuto, "preguntasMs": 0, "empezoMs": 0, "terminoMs": 0, **mas}


def test_el_pasador_solo_pasa_laminas(tmp_path):
    if importlib.util.find_spec("PySide6") is None or importlib.util.find_spec("PySide6.QtTest") is None:
        pytest.skip("sin PySide6")
    ahora = int(time.time() * 1000)
    fila = {"sala": "Auditorio", "dia": "2027-05-14", "hoy": True, "paso": False, "actual": "c1", "sigue": "c2", "atrasoMin": 0,
            "finMs": ahora + 3600000, "finAnunciadoMs": ahora + 3600000}
    datos = {"oficio.vista": {"privado": {"charlas": [charla("c1", ahora, -5, "Ana", "d1", estado="actual", empezoMs=ahora - 300000),
                                                      charla("c2", ahora, 25, "Beto", "d2")],
                                          "enCurso": fila, "porSala": {"Auditorio": fila}, "filas": [fila], "avisos": {}}},
             "pdfEscena.documentos": [{"id": "d1", "titulo": "Uno", "paginas": 24}, {"id": "d2", "titulo": "Dos", "paginas": 9}],
             "pdfEscena.fuentes": [{"nombre": "PDF", "documento": "d1", "titulo": "Uno", "pagina": 6, "paginas": 24, "alAire": True}]}
    (tmp_path / "datos.json").write_text(json.dumps(datos), encoding="utf-8")
    (tmp_path / "guion.py").write_text(GUION, encoding="utf-8")
    r = subprocess.run([sys.executable, str(tmp_path / "guion.py"), str(RAIZ / "tools/dev/ver-interfaz.py"), "Conferencias", "--pantalla", "trabajo",
                        "--salida", str(tmp_path), "--datos", str(tmp_path / "datos.json"), "--ejecutar", "TECLAS"],
                       capture_output=True, text=True, encoding="utf-8", timeout=180)
    dijo = next((x[2:] for x in r.stdout.splitlines() if x.startswith("→ ")), None)
    if dijo is None and "No module" in r.stderr:
        pytest.skip(r.stderr[-200:])
    assert dijo, r.stdout[-1500:] + r.stderr[-1500:]
    salen = json.loads(dijo)
    assert salen.pop("se abrió") == 1 and salen.pop("quedó abierto") == 0
    assert salen.pop("la misma") == [], "elegir la que ya está puesta no la vuelve a la página 1"
    assert salen.pop("mensaje") == ['oficio:avisar:{"sala":"Auditorio","texto":"a"}']
    pasa = {"Space": 1, "Right": 1, "Down": 1, "PageDown": 1, "Left": -1, "Up": -1, "PageUp": -1, "Home": 0, "End": 0, "Return": 0, "C": 0}
    for momento, teclas in salen.items():
        assert teclas == {t: [f"pdf:{d}"] if d else [] for t, d in pasa.items()}, momento

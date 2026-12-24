"""Tapar las caras solo mientras pasa quien no tiene permiso (interfaces/trabajo/CarasDelActo.qml)."""

import json
import os
import pathlib
import subprocess
import sys

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
STUDIO = """pragma Singleton
import QtQuick
QtObject {
    property var oficio: ({ vista: { privado: {} } })
    property QtObject salidas: QtObject {
        property var filasLista: [{ id: "principal", cuidado: {}, transmitiendo: false }]
        property var pedidos: []
        function cuidar(id, c) { pedidos.push(c.modo || c.quienes); filasLista = filasLista.map(s => Object.assign({}, s, { cuidado: Object.assign({}, s.cuidado, c) })) } // uno para todas
        function vivo(si) { filasLista = filasLista.map(s => Object.assign({}, s, { transmitiendo: si })) }
    }
}
"""
CASOS = """import QtQuick
import BA
import "%s"
QtObject {
    property CarasDelActo caras: CarasDelActo { }
    function entrega(tapar, cuidar, esperando) {
        Studio.oficio = { vista: { privado: { opciones: { taparCaras: tapar }, esperando: esperando, actual: { seLlama: true, cuidar: cuidar } } } }
    }
    function pedidos() { const p = Studio.salidas.pedidos; Studio.salidas.pedidos = []; return p }
    Component.onCompleted: {
        const r = {}, s = Studio.salidas
        entrega(false, true, false); r.sinPedirlo = pedidos()
        entrega(true, false, false); r.antesDeSalir = pedidos()
        s.vivo(true)
        entrega(true, true, false); r.pasa = pedidos(); r.tapando = caras.tapando
        entrega(true, false, true); r.baja = pedidos()
        entrega(true, false, false); r.bajo = pedidos()
        s.cuidar("principal", { modo: "tapar" }); pedidos()
        entrega(true, true, false); entrega(true, false, false); r.loPrendioAlguien = pedidos()
        s.cuidar("principal", { modo: "apagado" }); pedidos()
        entrega(true, true, false); r.noCorta = pedidos(); r.tarde = caras.tarde
        s.filasLista = [{ id: "principal", cuidado: {}, transmitiendo: true }, { id: "vertical", cuidado: {}, transmitiendo: false }]
        entrega(true, false, false); r.otraSinTransmitir = pedidos()
        s.cuidar("principal", { modo: "listo" }); pedidos()
        entrega(true, true, false); r.dosPasa = pedidos()
        entrega(true, false, false); r.dosBajo = pedidos()
        entrega(false, false, false); r.yaNoLoPide = pedidos()
        s.cuidar("principal", { modo: "listo", quienes: "chicos" }); pedidos()
        entrega(false, true, false); r.chicosSinPedirlo = pedidos()
        entrega(true, true, false); r.chicos = pedidos(); r.quienes = s.filasLista.map(x => x.cuidado.quienes + " " + x.cuidado.modo)
        console.log("R" + JSON.stringify(r)); Qt.exit(0)
    }
}
"""


def test_tapa_y_destapa_solo_lo_suyo(tmp_path):
    pytest.importorskip("PySide6", reason="sin PySide6 (pip install pyside6-essentials)")
    (tmp_path / "BA").mkdir()
    (tmp_path / "BA/qmldir").write_text("module BA\nsingleton Studio 1.0 Studio.qml\n", encoding="utf-8")
    (tmp_path / "BA/Studio.qml").write_text(STUDIO, encoding="utf-8")
    (tmp_path / "caso.qml").write_text(CASOS % (RAIZ / "src/app/qml/interfaces/trabajo").as_uri(), encoding="utf-8")
    programa = ("import sys\nfrom PySide6.QtCore import QCoreApplication, QUrl\nfrom PySide6.QtQml import QQmlApplicationEngine\n"
                "a = QCoreApplication([])\ne = QQmlApplicationEngine()\ne.exit.connect(lambda n: a.exit(n))\n"
                "e.addImportPath(sys.argv[1])\ne.load(QUrl.fromLocalFile(sys.argv[1] + '/caso.qml'))\n"
                "from PySide6.QtCore import QTimer\nQTimer.singleShot(3000, lambda: a.exit(3))\na.exec()\n")
    r = subprocess.run([sys.executable, "-c", programa, str(tmp_path)], capture_output=True, text=True, timeout=60,
                       env={**os.environ, "QT_QPA_PLATFORM": "offscreen"})
    linea = next((x for x in (r.stderr + r.stdout).splitlines() if "R{" in x), None)
    assert linea, r.stderr[-2000:]
    v = json.loads(linea[linea.index("R{") + 1:])
    assert v["sinPedirlo"] == [], "si la escuela no lo eligió, no se toca nada"
    assert v["antesDeSalir"] == ["listo"], "queda listo para no cortar la transmisión"
    assert v["pasa"] == ["tapar"] and v["tapando"] and v["baja"] == [] and v["bajo"] == ["listo"], "hasta que baja"
    assert v["loPrendioAlguien"] == [], "lo que prendió una persona no se destapa solo"
    assert v["noCorta"] == [] and v["tarde"], "en vivo no corta la transmisión: lo dice"
    assert v["otraSinTransmitir"] == [], "prenderlo en la que no transmite cortaría la que sí"
    assert "tapar" in v["dosPasa"] and v["dosBajo"] and set(v["dosBajo"]) == {"listo"}, "con dos salidas también tapa y destapa"
    assert v["yaNoLoPide"] == [], "apagar el detector en vivo tampoco"
    assert v["chicosSinPedirlo"] == [], "si la escuela no lo eligió, no se toca nada"
    assert v["chicos"][0] == "todos" and set(v["quienes"]) == {"todos tapar"}, "por la edad puede escaparse quien no tiene permiso"

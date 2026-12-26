"""La ventana de OurClass (Maestros.qml y sus piezas Clase*.qml): lo que se puede probar sin abrirla. Las funciones de
leer temas y nombres se corren en el motor de QML de verdad (PySide6), que no conoce \\p{L}; sin PySide6, se saltea."""
import os
import re

import pytest

QML = "src/app/qml/interfaces/"


def funcion(texto, nombre):
    i = texto.index("    function %s(" % nombre)
    return texto[i:texto.index("\n    }\n", i) + 6]


@pytest.fixture(scope="module")
def motor(repo_root):
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    qtqml = pytest.importorskip("PySide6.QtQml")
    pytest.importorskip("PySide6.QtGui")
    from PySide6.QtGui import QGuiApplication
    # La misma que usan las otras pruebas con QML: en un proceso hay una sola, y tiene que ser de interfaz.
    app = QGuiApplication.instance() or QGuiApplication([])
    e = qtqml.QJSEngine()
    for archivo, nombre in (("trabajo/ClaseTemas.qml", "leer"), ("trabajo/ClaseAsistencia.qml", "leerLista"), ("Maestros.qml", "mismoNombre")):
        r = e.evaluate(funcion((repo_root / QML / archivo).read_text(encoding="utf-8"), nombre) + "\nthis.%s = %s" % (nombre, nombre))
        assert not r.isError(), r.toString()

    def correr(codigo):
        r = e.evaluate("JSON.stringify(%s)" % codigo)
        assert not r.isError(), r.toString()
        import json
        return json.loads(r.toString())
    correr.app = app
    return correr


@pytest.mark.parametrize("renglon,titulo,minutos", [
    ("Segunda Guerra Mundial 1939-45", "Segunda Guerra Mundial 1939-45", 0),
    ("Ejercicios 1 - 12", "Ejercicios 1 - 12", 0),
    ("2-metilpropano", "2-metilpropano", 0),
    ("1810-1816", "1810-1816", 0),
    ("La célula; 15", "La célula", 15),
    ("Unidad 3, 20 min", "Unidad 3", 20),
    ("La célula - 15 min", "La célula", 15),
    ("La célula 15'", "La célula", 15),
    ("1. Repaso; 5", "Repaso", 5),
    ("Tema 1 (10 min)", "Tema 1", 10),
    ("3 - Cierre", "Cierre", 0),
])
def test_un_numero_del_titulo_no_son_minutos(motor, renglon, titulo, minutos):
    assert motor("leer(%r)" % renglon) == {"titulo": titulo, "minutos": minutos}


def test_nombres_de_cualquier_alfabeto(motor):
    lista = "Acosta, Lucía\n李雷\nМария Иванова\nمحمد علي\n김민준\nO'Brien, Ana\nŁukasz Kowalski\n2. 3ro B"
    leida = motor("leerLista(%r)" % lista)
    assert leida["nombres"] == ["Acosta, Lucía", "李雷", "Мария Иванова", "محمد علي", "김민준", "O'Brien, Ana", "Łukasz Kowalski"]
    assert leida["descartados"] == ["2. 3ro B"], "lo que no se lee como nombre se dice"
    for a, b in (("李雷", "李雷"), ("Мария Иванова", "Иванова, Мария"), ("محمد علي", "علي محمد"), ("Łukasz Kowalski", "kowalski, łukasz"),
                 ("Benítez, Tomás", "tomas benitez")):
        assert motor("mismoNombre(%r)" % a) == motor("mismoNombre(%r)" % b) != ""


def test_tapar_siempre_tapa(repo_root):
    """Ctrl+T y F9 solo tapan, sin repetir; destapar es el botón y no vale enseguida."""
    v = (repo_root / QML / "Maestros.qml").read_text(encoding="utf-8")
    atajo = re.search(r'Shortcut \{ sequences: \["Ctrl\+T", "F9"\];[^\n]*', v)[0]
    assert "autoRepeat: false" in atajo and "win.tapar()" in atajo
    # En todas las salidas: una clase tapada no puede seguir saliendo por la que no está a la vista.
    assert "ftbTodasUi(true" in funcion(v, "tapar") and "ftbTodasUi(false" in funcion(v, "destapar")
    assert ".ftbUi(" not in v
    assert "destaparRecienMs" in funcion(v, "destapar")
    boton = (repo_root / QML / "trabajo/BotonTapar.qml").read_text(encoding="utf-8")
    assert "ventana.tapar()" not in boton and boton.count("tocarTapar()") == 3 and "isAutoRepeat" in boton


def test_la_ventana_usa_acciones_que_existen(repo_root):
    """`reiniciar` con una clave que el oficio no conoce borraba en silencio a quién no se muestra (conLista)."""
    clase = (repo_root / "src/app/oficio/Clase.cpp").read_text(encoding="utf-8")
    acciones = set(re.findall(r'accion == "(\w+)"', clase))
    for p in [repo_root / QML / "Maestros.qml"] + sorted((repo_root / QML / "trabajo").glob("Clase*.qml")):
        t = p.read_text(encoding="utf-8")
        for a in re.findall(r'(?:oficio\.hacer|enLaClase)\("(\w+)"', t):
            assert a in acciones, (p.name, a)
        assert "conLista" not in t, p.name


def test_cerrar_la_pregunta_no_empieza_la_clase(repo_root, motor, tmp_path):
    """«¿Las familias saben…?»: el «no» empieza la clase sin grabar. Solo con su botón: ni Esc ni salir del programa."""
    v = (repo_root / QML / "Maestros.qml").read_text(encoding="utf-8")
    assert "soloConBoton: true" in funcion(v, "empezar")

    from PySide6.QtCore import QUrl
    from PySide6.QtQml import QQmlApplicationEngine
    dialogo = (repo_root / "src/app/qml/controls/ConfirmDialog.qml").read_text(encoding="utf-8")
    ba = tmp_path / "BA"
    ba.mkdir()
    (ba / "qmldir").write_text("module BA\nsingleton Theme 1.0 Theme.qml\n", encoding="utf-8")
    colores = sorted(set(re.findall(r"Theme\.(\w+)", dialogo)))
    (ba / "Theme.qml").write_text("pragma Singleton\nimport QtQuick\nQtObject {\n%s}\n" % "".join(
        "    property var %s: %s\n" % (c, '"sans"' if "font" in c.lower() else "8" if c.startswith(("radius", "fs", "dur")) else '"gray"')
        for c in colores), encoding="utf-8")
    (tmp_path / "ConfirmDialog.qml").write_text(dialogo, encoding="utf-8")
    (tmp_path / "Main.qml").write_text("""import QtQuick
import QtQuick.Controls
ApplicationWindow {
    id: w
    width: 800; height: 600; visible: true
    property string paso: ""
    function preguntar(solo) { paso = ""; d.ask({ title: "t", text: "x", soloConBoton: solo, action: () => { paso += "si" }, cancelar: () => { paso += "no" } }) }
    function cerrar() { d.close() }
    function contestar(ok) { d.finish(ok) }
    function otra() { d.ask({ title: "otra" }); d.close() }
    ConfirmDialog { id: d; enter: null; exit: null }
}
""", encoding="utf-8")
    e = QQmlApplicationEngine()
    e.addImportPath(str(tmp_path))
    e.load(QUrl.fromLocalFile(str(tmp_path / "Main.qml")))
    assert e.rootObjects(), "no cargó la ventana de la prueba"
    w = e.rootObjects()[0]

    def probar(solo, hacer, *a):
        w.preguntar(solo)
        motor.app.processEvents()
        getattr(w, hacer)(*a)
        motor.app.processEvents()
        return w.property("paso")
    assert probar(True, "cerrar") == ""
    assert probar(True, "otra") == ""
    assert probar(True, "contestar", False) == "no"
    assert probar(True, "contestar", True) == "si"
    # Las demás preguntas siguen igual: cerrarlas es un «no».
    assert probar(False, "cerrar") == "no"
    assert probar(False, "otra") == "no"
    w.close()


GUION_FALSO = """
var guionVm = { guion: { bloques: [] }, guardado: 0,
    agregarBloque(n) { this.guion.bloques.push({ nombre: n, cues: [] }) },
    agregarCue(i, tipo) { this.guion.bloques[i].cues.push({ tipo: tipo, texto: "", duracionSeg: 0 }) },
    editarCue(i, j, c) { Object.assign(this.guion.bloques[i].cues[j], c) },
    guardar() { this.guardado++ } };
var Studio = { evento: { guionVm: guionVm } };
var qsTr = (t) => t;
Object.defineProperty(this, "temas", { get: () => guionVm.guion.bloques });
"""


def test_un_tema_sumado_no_traba_empezar_la_clase(repo_root, motor):  # motor: la QGuiApplication
    """En la 2.1.0, «Sumar a los temas» dejaba un paso «nota» sin texto: la revisión del guion lo toma como problema
    grave (Cue::queLeFalta) y «Empezar la clase» no arrancaba. La nota lleva el título del tema; y las clases guardadas
    así se completan al empezar."""
    evento = (repo_root / "src/app/evento/Evento.cpp").read_text(encoding="utf-8")
    assert re.search(r"case Tipo::Nota:.*?if \(texto\.empty\(\)\) return", evento, re.S), "la regla que esto cuida cambió"
    temas = (repo_root / QML / "trabajo/ClaseTemas.qml").read_text(encoding="utf-8")
    ventana = (repo_root / QML / "Maestros.qml").read_text(encoding="utf-8")
    codigo = GUION_FALSO + funcion(temas, "leer") + funcion(temas, "sumar") + funcion(temas, "ponerMinutos") + funcion(ventana, "completarNotas")
    from PySide6.QtQml import QJSEngine
    e = QJSEngine()
    e.installExtensions(QJSEngine.Extension.AllExtensions)
    r = e.evaluate(codigo)
    assert not r.isError(), r.toString()

    def notas():
        import json
        return json.loads(e.evaluate("JSON.stringify(guionVm.guion.bloques)").toString())
    assert not e.evaluate('sumar("La célula; 15\\nRepaso")').isError()
    assert [[c["texto"] for c in b["cues"]] for b in notas()] == [["La célula"], ["Repaso"]]
    assert notas()[0]["cues"][0]["duracionSeg"] == 900
    # Un tema sin pasos que recibe minutos.
    e.evaluate('guionVm.agregarBloque("Cierre"); ponerMinutos(2, 5)')
    assert notas()[2]["cues"] == [{"tipo": "nota", "texto": "Cierre", "duracionSeg": 300}]
    # Una clase guardada con la 2.1.0: la nota vacía toma el nombre del tema al empezar.
    e.evaluate('guionVm.agregarBloque("‹Tema 4›"); guionVm.agregarCue(3, "nota"); guionVm.agregarCue(0, "espera"); completarNotas()')
    assert notas()[3]["cues"][0]["texto"] == "Tema 4" and notas()[0]["cues"][1]["texto"] == "La célula"
    assert e.evaluate("guionVm.guardado").toInt() >= 2
    assert all(c["texto"].strip() for b in notas() for c in b["cues"] if c["tipo"] in ("nota", "espera"))


def test_si_la_clase_no_arranca_no_queda_grabando(repo_root):
    """La grabación se pide después de que la clase arrancó; si no arranca, se dice en palabras del aula."""
    v = (repo_root / QML / "Maestros.qml").read_text(encoding="utf-8")
    arrancar = funcion(v, "arrancar")
    assert "toggleRecording" not in arrancar and arrancar.index("completarNotas()") < arrancar.index("corridaVm.go()")
    tras = funcion(v, "trasEmpezar")
    assert tras.index('corridaVm.estado === "corriendo"') < tras.index("grabarAlEmpezarLaClase") and "arrancarUi(true)" in tras
    assert "toggleRecording" in funcion(v, "grabarAlEmpezarLaClase")
    # Lo que ya se sabe que no arranca se pregunta sin llamar a la línea (y sin su aviso técnico).
    assert arrancar.index("pasosIncompletos().length > 0") < arrancar.index("corridaVm.go()")
    # «La clase empezó sin grabar» solo sale de grabarAlEmpezarLaClase, que corre con la clase ya en marcha.
    assert v.count('"La clase empezó sin grabar."') == 1 and "La clase empezó sin grabar" in funcion(v, "grabarAlEmpezarLaClase")


def test_volver_a_ponerlo_pasa_por_sumar(repo_root):
    """«Volver a ponerlo» agrega el tema por `sumar`, el mismo camino que «Sumar a los temas»: su nota lleva el título."""
    temas = (repo_root / QML / "trabajo/ClaseTemas.qml").read_text(encoding="utf-8")
    boton = re.search(r'qsTr\("Volver a ponerlo"\); onClicked: \{([^}]*)\}', temas)[1]
    assert "raiz.sumar(" in boton and "agregarCue" not in boton
    assert temas.count("agregarCue(") == 2 and temas.count("texto:") >= 2

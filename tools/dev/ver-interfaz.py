#!/usr/bin/env python3
"""La ventana de cada versión sin compilar el programa: la carga con datos de mentira y saca capturas.

Para mirar cómo queda una pantalla con cada tema, o que una pieza nueva cargue. No prueba el programa:
los datos salen de tools/dev/interfaz/Studio.qml y de --datos.

  pip install PySide6            (la misma versión de Qt del programa; en Linux sin pantalla anda igual)
  tools/dev/ver-interfaz.py Maestros                       inicio, trabajo y cada paso, con el primer tema
  tools/dev/ver-interfaz.py Deportes --tema todos --pantalla trabajo
  tools/dev/ver-interfaz.py Actos --pantalla 2 --datos datos.json --salida /tmp/capturas

`--datos`: {"oficio.vista": {…}, "aire.recording": true}. Escribe <Interfaz>-<tema>-<pantalla>.png y, al
final, los avisos de QML de los archivos de la interfaz (una propiedad que no existe, un tipo que falta).
"""
import argparse
import json
import os
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
QML = RAIZ / "src/app/qml"


def tipos_de_mentira():
    """{tipo: QML} de lo que GuiMode.cpp registra de C++: las propiedades salen de sus Q_PROPERTY."""
    clases = {}
    for h in (RAIZ / "src/app").rglob("*.hpp"):
        t = h.read_text(encoding="utf-8")
        for m in re.finditer(r"class (\w+)[^;{]*: public (\w+)[^{]*\{(.*?)\n\};", t, re.S):
            clases[m[1]] = (m[2], re.findall(r"Q_PROPERTY\(([\w:<>*]+)\s*\*?\s*(\w+)", m[3]), re.findall(r"enum (\w+) \{([^}]*)\}", m[3]))
    simples = {"bool": "bool", "int": "int", "double": "real", "qreal": "real", "QString": "string", "QColor": "color"}
    out = {}
    registro = (RAIZ / "src/app/arranque/GuiMode.cpp").read_text(encoding="utf-8")
    for clase, nombre in re.findall(r'qmlRegisterType<([\w:]+)>\("BA", 1, 0, "(\w+)"\)', registro):
        base, props, enums = clases.get(clase.split("::")[-1], ("QObject", [], []))
        lista = "Model" in base or base == "ListaConClave"
        raiz = "Rectangle" if nombre in ("VideoItem", "ImagenViva") else "ListModel" if lista else "Item" if "QQuick" in base else "QtObject"
        de_la_raiz = {"count", "color", "width", "height"}
        cuerpo = [f"property {simples.get(t, 'var')} {n}" for t, n in props if n not in de_la_raiz]
        cuerpo += [f"enum {n} {{ {', '.join(v.split('=')[0].strip() for v in vs.split(','))} }}" for n, vs in enums]
        if raiz == "Rectangle":
            cuerpo.append("color: '#1d2733'")
        out[nombre] = raiz + " {\n    " + "\n    ".join(cuerpo) + "\n}"
    return out


def traducciones(idioma, extra, carpeta):
    """El .qm de i18n/ba_<idioma>.ts con la lista aparte sumada. Un QTranslator de Python se cuelga: QML traduce desde otro hilo."""
    import subprocess
    import xml.etree.ElementTree as ET
    arbol = ET.parse(next((RAIZ / "i18n").glob(f"ba_{idioma}*.ts")))
    contextos = {c.findtext("name"): c for c in arbol.iter("context")}
    for x in json.loads(extra.read_text(encoding="utf-8")) if extra else []:
        # Los que tienen plural traen una lista de formas.
        formas = [x.get(f"{idioma}_formas"), x.get(idioma)]
        formas = next((f for f in formas if isinstance(f, list)), None)
        if not formas and not x.get(idioma):
            continue
        if x["contexto"] not in contextos:
            contextos[x["contexto"]] = ET.SubElement(arbol.getroot(), "context")
            ET.SubElement(contextos[x["contexto"]], "name").text = x["contexto"]
        m = ET.SubElement(contextos[x["contexto"]], "message")
        ET.SubElement(m, "source").text = x.get("fuente") or (x["es"][0] if isinstance(x["es"], list) else x["es"])
        t = ET.SubElement(m, "translation")
        if formas:
            m.set("numerus", "yes")
            for f in formas:
                ET.SubElement(t, "numerusform").text = f
        else:
            t.text = x[idioma]
    arbol.write(carpeta / "textos.ts", encoding="utf-8")
    subprocess.run([pathlib.Path(sys.executable).with_name("pyside6-lrelease"), "-silent", carpeta / "textos.ts", "-qm", carpeta / "textos.qm"], check=True)
    return str(carpeta / "textos.qm")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("interfaz")
    p.add_argument("--tema", default="", help="el id de un tema, o «todos»")
    p.add_argument("--pantalla", default="", help="inicio, trabajo, preparar o el número de un paso")
    p.add_argument("--datos", type=pathlib.Path)
    p.add_argument("--studio", type=pathlib.Path, default=RAIZ / "tools/dev/interfaz/Studio.qml", help="otro Studio de mentira")
    p.add_argument("--salida", type=pathlib.Path, default=pathlib.Path("capturas-interfaz"))
    p.add_argument("--ancho", type=int, default=1360)
    p.add_argument("--alto", type=int, default=820)
    p.add_argument("--ejecutar", default="", help="JavaScript que corre sobre la ventana antes de la captura (si devuelve algo, se escribe): confirm({title: '¿Cortar?'})")
    p.add_argument("--idioma", default="", help="en, pt o fr: con los textos de i18n/ (lo que falta sale en español)")
    p.add_argument("--textos", type=pathlib.Path, help='textos que todavía no están en i18n/: [{"contexto": "…", "es": "…", "en": "…"}]')
    a = p.parse_args()
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    os.environ.setdefault("QT_QUICK_BACKEND", "software")
    from PySide6.QtCore import QElapsedTimer, QObject, QTranslator, QUrl, qInstallMessageHandler
    from PySide6.QtGui import QFont, QFontDatabase, QGuiApplication
    from PySide6 import QtQuick  # noqa: F401  (así la ventana llega con grabWindow)
    from PySide6.QtQuickControls2 import QQuickStyle
    from PySide6.QtQml import QJSValue, QQmlApplicationEngine, QQmlExpression, qmlRegisterSingletonType, qmlRegisterType

    avisos = {}
    QQuickStyle.setStyle("Forma")
    QQuickStyle.setFallbackStyle("Basic")
    app = QGuiApplication(sys.argv[:1])
    # QtMultimedia avisa algo al cargarse. Si lo carga el hilo que lee los QML, el aviso espera a Python, que está
    # esperando a ese hilo: se carga antes de escuchar los avisos.
    previo = QQmlApplicationEngine()
    previo.loadData(b"import QtQuick\nimport QtMultimedia\nItem { MediaPlayer {} }")
    qInstallMessageHandler(lambda tipo, ctx, texto: avisos.setdefault(texto, len(avisos)))
    for f in (RAIZ / "data/fonts").rglob("*.?tf"):
        QFontDatabase.addApplicationFont(str(f))
    a.salida.mkdir(parents=True, exist_ok=True)
    falsos = a.salida / ".falsos"
    falsos.mkdir(exist_ok=True)
    if a.idioma:
        traductor = QTranslator()
        traductor.load(traducciones(a.idioma, a.textos, falsos))
        app.installTranslator(traductor)
    (falsos / "Reloj.qml").write_text("import QtQuick\nQtObject { property real ahora: Date.now() }\n", encoding="utf-8")
    for nombre, cuerpo in tipos_de_mentira().items():
        (falsos / f"{nombre}.qml").write_text(f"import QtQuick\n{cuerpo}\n", encoding="utf-8")
        qmlRegisterType(QUrl.fromLocalFile(str((falsos / f"{nombre}.qml").resolve())), "BA", 1, 0, nombre)
    for nombre, archivo in (("Theme", QML / "Theme.qml"), ("Studio", a.studio), ("Reloj", (falsos / "Reloj.qml").resolve())):
        # Como en el programa: un singleton es un archivo con «pragma Singleton».
        texto = archivo.read_text(encoding="utf-8")
        copia = falsos.resolve() / f"S{nombre}.qml"
        copia.write_text(texto if "pragma Singleton" in texto else "pragma Singleton\n" + texto, encoding="utf-8")
        qmlRegisterSingletonType(QUrl.fromLocalFile(str(copia)), "BA", 1, 0, nombre)

    def esperar(ms):
        t = QElapsedTimer()
        t.start()
        while t.elapsed() < ms:
            app.processEvents()

    texto = (QML / f"interfaces/{a.interfaz}.qml").read_text(encoding="utf-8")
    temas = re.findall(r'\{ id: "(\w+)",(?: forma: [\d.]+,)? nombre:', texto)
    temas = temas if a.tema == "todos" else [a.tema or temas[0]]
    engine = QQmlApplicationEngine()
    engine.addImportPath(str(QML / "estilo"))
    letra = QML / "interfaces/inicio" / (re.search(r'texto: "([\w-]+)"', texto)[1] + "-Regular.ttf")
    if (n := QFontDatabase.addApplicationFont(str(letra))) >= 0:  # como arranque/CartelDeCarga
        app.setFont(QFont(QFontDatabase.applicationFontFamilies(n)[0]))
    engine.load(QUrl.fromLocalFile(str(QML / f"interfaces/{a.interfaz}.qml")))
    if not engine.rootObjects():
        print("\n".join(avisos), file=sys.stderr)
        return 1
    win = engine.rootObjects()[0]
    ctx = engine.contextForObject(win)

    def js(codigo):
        e = QQmlExpression(ctx, win, codigo)
        v = e.evaluate()
        if e.hasError():
            print("error:", e.error().toString(), file=sys.stderr)
        return v[0] if isinstance(v, tuple) else v

    win.setProperty("width", a.ancho)
    win.setProperty("height", a.alto)
    for clave, valor in (json.loads(a.datos.read_text(encoding="utf-8")) if a.datos else {}).items():
        o = engine.singletonInstance("BA", "Studio")
        *camino, ultima = clave.split(".")
        for c in camino:
            o = o.property(c)
        o.setProperty(ultima, engine.toScriptValue(valor) if isinstance(valor, (list, dict)) and isinstance(o, QJSValue) else valor)
    pasos = win.property("pasos").toVariant() if hasattr(win.property("pasos"), "toVariant") else win.property("pasos")
    pantallas = [a.pantalla] if a.pantalla else ["inicio", "trabajo", *(str(i + 1) for i in range(len(pasos or [])))]
    for tema in temas:
        js(f"temaElegido = '{tema}'")
        for donde in pantallas:
            if hay := js(f"irA('{donde}')"):
                print(f"no hay una pantalla «{donde}»: {hay}", file=sys.stderr)
                return 1
            if a.ejecutar and (v := js(a.ejecutar)) is not None:
                print("→", v)
            esperar(500)
            nombre = a.salida / f"{a.interfaz}-{tema}-{donde}.png"
            win.grabWindow().save(str(nombre))
            print(nombre)
    # Un dato que el Studio de mentira no trae no es un error de la ventana: esos se cuentan nomás.
    faltan = [t for t in avisos if re.search(r"undefined|QML Connections|QJSValue to QObject", t)]
    propios = [t for t in avisos if t not in faltan and re.search("/interfaces/|/controls/|/cards/", t)]
    print(f"\n{len(faltan)} datos que tools/dev/interfaz/Studio.qml no trae", end="")
    print(f"\n{len(propios)} avisos de QML:" if propios else "\nsin avisos de QML")
    print("\n".join(propios[:60]))
    del engine
    return 0


if __name__ == "__main__":
    sys.exit(main())

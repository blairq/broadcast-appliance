#!/usr/bin/env python3
"""El dibujo del árbol de resultados, a los lugares que lo usan.

Se edita uno solo, assets/plugins/arbol-resultados/arbol.qml. De ahí salen la pieza de la ventana de
OurMatch y el gráfico «llave» de sus plantillas, con su ficha, y el de fábrica (assets/graficos/llave), que
la ventana pone en una escena nueva cuando la plantilla no la trae. tests/test_arbol_de_resultados.py revisa que
estén al día.

Uso: tools/generar/arbol.py            escribe los que cambiaron
     tools/generar/arbol.py --revisar  no escribe; sale con 1 si alguno no está al día
"""
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
DIBUJO = RAIZ / "assets/plugins/arbol-resultados/arbol.qml"
VENTANA = RAIZ / "src/app/qml/interfaces/trabajo/ArbolDeResultados.qml"
PLANTILLAS = {"es": RAIZ / "versiones/deportes/plantillas/es/Torneo/Graficos/llave",
              "en": RAIZ / "versiones/deportes/plantillas/en/Tournament/Graficos/llave"}
FABRICA = RAIZ / "assets/graficos/llave"
ESCRIBE = {"es": "Lo escribe el programa con el torneo cargado.", "en": "The program writes it from the loaded tournament."}
FICHA = {
    "es": ("Llave", "El árbol del torneo, ronda por ronda, hasta el campeón. Lo escribe el programa.", "De la plantilla"),
    "en": ("Bracket", "The tournament tree, round by round, up to the champion. The program fills it in.", "From the template"),
}
TITULOS = {
    "titulo": ("Título", "Title"), "llave": ("Partidos", "Matches"), "campeon": ("Campeón", "Champion"),
    "escudoCampeon": ("Escudo del campeón", "Champion's crest"), "tercero": ("Tercer puesto", "Third place"),
    "forma": ("Forma", "Layout"), "siglas": ("Nombres cortos: «si»", "Short names: “si”"), "carpeta": ("Carpeta de los escudos", "Crest folder"),
    "textoCampeon": ("Cómo se dice campeón", "Word for champion"), "textoTercero": ("Cómo se dice tercer puesto", "Words for third place"),
    "fondo": ("Color del fondo", "Background color"), "tinta": ("Color de los nombres", "Name color"), "tenue": ("Color de lo secundario", "Secondary color"),
    "principal": ("Color de la franja", "Header color"), "sobrePrincipal": ("Color del título", "Title color"), "acento": ("Color del campeón", "Champion color"),
    "sobreAcento": ("Letra del campeón", "Champion text color"), "tarjeta": ("Color de las cajas", "Box color"), "linea": ("Color de las líneas", "Line color"),
    "fuerte": ("Color de los tantos", "Score color"),
}
POR_DEFECTO = {"titulo": ("‹Torneo›", "‹Tournament›"), "textoCampeon": ("Campeón", "Champion"), "textoTercero": ("Tercer puesto", "Third place")}


def ficha(idioma, qml, fabrica=False):
    i = ("es", "en").index(idioma)
    nombre, descripcion, categoria = FICHA[idioma]
    if fabrica:
        categoria = "Deportes"
    ps = []
    for tipo, clave, valor in re.findall(r'^    property (string|color) (\w+): "([^"]*)"', qml, re.M):
        ps.append({"clave": clave, "titulo": TITULOS[clave][i], "tipo": "color" if tipo == "color" else "texto",
                   "porDefecto": POR_DEFECTO.get(clave, (valor, valor))[i], "ayuda": ESCRIBE[idioma] if clave != "titulo" else ""})
    ps.append({"clave": "salidaEn", "titulo": ("Cuándo se va", "When it leaves")[i], "tipo": "ms", "porDefecto": 0, "minimo": 0, "maximo": 60000,
               "ayuda": ("Milisegundos desde que apareció. 0 = se queda hasta que lo saquen.", "Milliseconds since it appeared. 0 = stays until removed.")[i]})
    f = {"nombre": nombre, **({"versiones": ["deportes"]} if fabrica else {}), "descripcion": descripcion, "categoria": categoria, "ancho": 1920, "alto": 1080, "duracionMs": 1000, "parametros": ps}
    return json.dumps(f, ensure_ascii=False, indent=2) + "\n"


def salidas():
    qml = DIBUJO.read_text(encoding="utf-8")
    yield VENTANA, qml
    for idioma, carpeta in PLANTILLAS.items():
        yield carpeta / "grafico.qml", qml
        yield carpeta / "grafico.json", ficha(idioma, qml)
    yield FABRICA / "grafico.qml", qml
    yield FABRICA / "grafico.json", ficha("es", qml, fabrica=True)


def main():
    viejos = [(f, t) for f, t in salidas() if not f.exists() or f.read_text(encoding="utf-8") != t]
    for f, t in viejos:
        print(f.relative_to(RAIZ))
        if "--revisar" not in sys.argv:
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text(t, encoding="utf-8")
    return 1 if viejos and "--revisar" in sys.argv else 0


if __name__ == "__main__":
    sys.exit(main())

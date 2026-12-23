"""Las ventanas de las versiones toman los colores, la letra y la forma del tema que eligió la persona.

Un color escrito a mano queda bien en el tema con el que se hizo y mal en los otros tres. Acá se siguen
las piezas que usan las interfaces (qml/interfaces/) y se marca cada color fijo: van en Theme.qml.
La tabla de deuda solo baja. Lo que es así a propósito (la tarjeta roja, el color de una camiseta, el
color con el que se nombra un QR) lleva al final de la línea `// color fijo: por qué`.
"""
import pathlib
import re

import pytest

QML = pathlib.Path(__file__).resolve().parents[1] / "src/app/qml"
ARCHIVOS = {f.stem: f for f in QML.rglob("*.qml") if "estilo" not in f.parts}
NOMBRES = "white|black|red|green|blue|yellow|gray|grey|orange|purple|pink"
FIJO = re.compile(r'"#[0-9a-fA-F]{3,8}"|"(?:' + NOMBRES + r')"|Qt\.(?:rgba|hsla|hsva)\(\s*[\d.]')
FAMILIA = re.compile(r'family:\s*"')

# {pieza: cuántas líneas}. Bajar está bien (y hay que anotarlo acá); subir, no.
DEUDA = {}


def usadas():
    """Las interfaces y todo lo que nombran, de una en otra."""
    vistas, faltan = set(), [f.stem for f in (QML / "interfaces").glob("*.qml")]
    while faltan:
        pieza = faltan.pop()
        if pieza in vistas:
            continue
        vistas.add(pieza)
        texto = re.sub(r"(^|\s)//.*", "", ARCHIVOS[pieza].read_text(encoding="utf-8"))
        nombres = set(re.findall(r"\b([A-Z]\w+)\b", texto)) | {f"{n}Content" for n in re.findall(r"tarjeta:(\w+)", texto)}
        faltan += [n for n in nombres if n in ARCHIVOS and n not in vistas and n not in ("Theme", "Main")]
    return sorted(vistas)


def sin_la_tabla_de_temas(texto):
    """Los colores de cada tema se escriben en su interfaz (inicio.temas): esos no cuentan."""
    return re.sub(r"color: \{ fondo:.*?\}", lambda m: "\n" * m[0].count("\n"), texto, flags=re.S)


def fijos(texto):
    lineas = sin_la_tabla_de_temas(texto).split("\n")
    return [f"{i}: {linea.strip()[:120]}" for i, linea in enumerate(lineas, 1)
            if "// color fijo: " not in linea and (FIJO.search(sin := re.sub(r"(^|\s)//.*", "", linea)) or FAMILIA.search(sin))]


@pytest.mark.parametrize("pieza", usadas())
def test_sin_colores_ni_letras_escritos_a_mano(pieza):
    hay = fijos(ARCHIVOS[pieza].read_text(encoding="utf-8"))
    assert len(hay) <= DEUDA.get(pieza, 0), f"{ARCHIVOS[pieza].relative_to(QML)}: usá un color de Theme.qml\n" + "\n".join(hay)
    assert len(hay) >= DEUDA.get(pieza, 0), f"{pieza} mejoró: bajá su deuda a {len(hay)}"


def test_la_prueba_ve_un_color_fijo():
    assert fijos('color: "white"') and fijos("color: Qt.rgba(0.1, 0.1, 0.1, 1)") and fijos('font { family: "Arial" }')
    assert not fijos('temas: [{ id: "a", nombre: "x",\n color: { fondo: "#fff",\n tinta: "#000" } }]')
    assert not fijos('color: "#c00" // color fijo: la tarjeta roja') and not fijos("color: Theme.accent")

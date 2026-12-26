#!/usr/bin/env python3
"""Los temas de cada oficio, de su ventana a su página web.

La ventana de cada versión (src/app/qml/interfaces/<Oficio>.qml) trae sus temas: colores, letra,
forma (cuánto se redondea) e ilustración. La página del evento usa los mismos, así que salen de ahí y no se copian a mano:
escribe versiones/<id>/web/tema.css. tests/test_version_web.py revisa que esté al día.

Uso: tools/web/temas.py            escribe los que cambiaron
     tools/web/temas.py --revisar  no escribe; sale con 1 si alguno no está al día
"""
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
INTERFACES = RAIZ / "src/app/qml/interfaces"
COLORES = ("fondo", "tinta", "tenue", "principal", "sobrePrincipal", "acento", "sobreAcento", "tarjeta", "linea")


def luz(color):
    c = [int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    r, g, b = (x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in c)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contraste(a, b):
    x, y = sorted((luz(a), luz(b)), reverse=True)
    return (x + 0.05) / (y + 0.05)


def versiones():
    """{id: nombre de la interfaz}, las que tienen página propia."""
    out = {}
    for v in sorted((RAIZ / "versiones").glob("*/version.json")):
        if (v.parent / "web/portada.html").is_file():
            out[v.parent.name] = json.loads(v.read_text(encoding="utf-8"))["interfaz"]
    return out


def leer(interfaz):
    """(letra de los títulos, letra del texto, [(id, forma, {color: valor})]) de la ventana."""
    t = (INTERFACES / f"{interfaz}.qml").read_text(encoding="utf-8")
    letra = re.search(r'\bletra: "([^"]+)"', t).group(1)
    texto = re.search(r'\btexto: "([^"]+)"', t).group(1)
    temas = []
    for i, medio, c in re.findall(r'\{ id: "([\w-]+)"(.*?)color: \{(.*?)\}', t, re.S):
        forma = re.search(r"\bforma: ([\d.]+)", medio)
        temas.append((i, forma.group(1) if forma else "1", dict(re.findall(r'(\w+): "(#[0-9a-fA-F]{6})"', c))))
    return letra, texto, temas


def fuerte(c):
    """El color del oficio que se lee como letra sobre el fondo y las tarjetas."""
    for k in ("principal", "acento"):
        if min(contraste(c[k], c["fondo"]), contraste(c[k], c["tarjeta"])) >= 4.5:
            return c[k]
    return c["tinta"]


def hoja(interfaz):
    letra, texto, temas = leer(interfaz)
    guion = lambda k: re.sub(r"[A-Z]", lambda m: "-" + m.group().lower(), k)  # noqa: E731
    s = [f"/* Lo escribe tools/web/temas.py con los temas de {interfaz}.qml: no se edita. */"]
    peso = 400 if letra.endswith("-Regular") else 700
    s += [f'@font-face {{ font-family: "Titulo"; src: url("letras/{letra}.ttf"); font-weight: 1 999; font-display: swap; }}',
          f'@font-face {{ font-family: "Texto"; src: url("letras/{texto}-Regular.ttf"); font-weight: 400; font-display: swap; }}',
          f'@font-face {{ font-family: "Texto"; src: url("letras/{texto}-Bold.ttf"); font-weight: 700; font-display: swap; }}',
          f":root {{ --peso-titulo: {peso}; }}"]
    for n, (i, forma, c) in enumerate(temas):
        assert set(COLORES) <= set(c), f"{interfaz}: al tema {i} le faltan colores"
        sel = (":root, " if n == 0 else "") + f'html[data-tema="{i}"]'
        vals = " ".join(f"--{guion(k)}: {c[k]};" for k in COLORES)
        esquema = "dark" if luz(c["fondo"]) < 0.2 else "light"
        s.append(f'{sel} {{ {vals} --fuerte: {fuerte(c)}; --forma: {forma}; --ilustracion: url("img/{i}.jpg"); color-scheme: {esquema}; }}')
    return "\n".join(s) + "\n"


def main():
    revisar = "--revisar" in sys.argv[1:]
    viejos = []
    for v, interfaz in versiones().items():
        f = RAIZ / "versiones" / v / "web/tema.css"
        nuevo = hoja(interfaz)
        if f.is_file() and f.read_text(encoding="utf-8") == nuevo:
            continue
        viejos.append(v)
        if not revisar:
            f.write_text(nuevo, encoding="utf-8")
    if viejos:
        print(("no están al día: " if revisar else "escritos: ") + ", ".join(viejos))
    return 1 if revisar and viejos else 0


if __name__ == "__main__":
    sys.exit(main())

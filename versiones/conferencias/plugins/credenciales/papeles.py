"""Las credenciales y los certificados: qué va en cada hoja. Sin el SDK: se prueba solo."""
import re
import unicodedata
from pathlib import Path

from pdf import Letra, Pdf

TINTA, TENUE = "#1a1d24", "#5c6370"
COLOR = re.compile(r"#[0-9a-fA-F]{6}")
AQUI = Path(__file__).parent
_letras: dict = {}


def letras() -> dict:
    if not _letras:
        _letras.update(R=Letra(AQUI / "letra" / "SourceSans3-Regular.ttf"), B=Letra(AQUI / "letra" / "SourceSans3-Bold.ttf"))
    return _letras


def ordenadas(personas: list) -> list:
    """Por nombre, sin que los acentos ni las mayúsculas cambien el lugar."""
    con_nombre = [p for p in personas if str(p.get("nombre") or "").strip()]
    return sorted(con_nombre, key=lambda p: unicodedata.normalize("NFKD", p["nombre"]).encode("ascii", "ignore").lower() or p["nombre"].encode())


def color_de(pedido: str) -> str:
    return pedido if COLOR.fullmatch(str(pedido or "")) else "#243170"


def renglones(texto: str, letra: str, puntos: float, ancho: float) -> list:
    """Corta por palabras. Una palabra más larga que el renglón queda sola."""
    salen = [""]
    for palabra in texto.split():
        junto = (salen[-1] + " " + palabra).strip()
        if salen[-1] and letras()[letra].ancho(junto, puntos) > ancho:
            salen.append(palabra)
        else:
            salen[-1] = junto
    return salen


def entra(texto: str, letra: str, puntos: float, minimo: float, ancho: float, cuantos: int) -> tuple:
    """El tamaño más grande en el que `texto` entra en `cuantos` renglones: (renglones, puntos)."""
    while True:
        r = renglones(texto, letra, puntos, ancho)
        if puntos <= minimo or (len(r) <= cuantos and all(letras()[letra].ancho(x, puntos) <= ancho for x in r)):
            break
        puntos -= 1
    r = r[:cuantos]
    for i, x in enumerate(r):
        while x and letras()[letra].ancho(x, puntos) > ancho:
            x = x[:-2].rstrip() + "…"
        r[i] = x
    return r, puntos


def se_puede(persona: dict) -> bool:
    """Si esta tipografía tiene todas las letras del nombre: con una que falte saldría un cuadrado."""
    return not letras()["B"].faltan(persona["nombre"])


def credenciales(archivo: Path, personas: list, evento: str, papeles: dict, color: str = "", logo: str = "") -> int:
    """Ocho por hoja A4, de 90 × 65 mm, con las marcas para cortar. Devuelve cuántas hojas."""
    ancho, alto, x0, y0 = 90, 65, 15, 18.5
    color, claro = color_de(color), "#ffffff"
    pdf, hojas = Pdf(archivo, 210, 297, letras()), 0
    for i, p in enumerate(personas):
        lugar = i % 8
        x, y = x0 + (lugar % 2) * ancho, y0 + (lugar // 2) * alto
        pdf.caja(x, y, ancho, 15, color)
        titulo, tam = entra(evento, "B", 12, 8, ancho - (32 if logo else 12), 1)
        pdf.texto(x + 6, y + 9.2, titulo[0], "B", tam, claro)
        if logo:
            pdf.caja(x + ancho - 24, y + 2, 20, 11, "#ffffff")
            pdf.imagen(logo, x + ancho - 23, y + 2.7, 18, 9.6)
        nombre, tam = entra(p["nombre"], "B", 27, 14, ancho - 12, 2)
        base = y + 36 - (len(nombre) - 1) * tam * 0.2
        for n, r in enumerate(nombre):
            pdf.texto(x + ancho / 2, base + n * tam * 0.4, r, "B", tam, TINTA, centrado=True)
        papel = papeles.get(p.get("papel") or "", "")
        if papel:
            pdf.texto(x + ancho / 2, y + 57, papel, "R", 13, TENUE, centrado=True)
        for cx, cy in ((x, y), (x + ancho, y), (x, y + alto), (x + ancho, y + alto)):
            for sx, sy in ((3, 0), (-3, 0), (0, 3), (0, -3)):  # las cruces de corte
                pdf.linea(cx, cy, cx + sx, cy + sy, "#a0a4ad", 0.1)
        if lugar == 7 or i == len(personas) - 1:
            pdf.pagina()
            hojas += 1
    pdf.cerrar()
    return hojas


def hoja_certificado(pdf: Pdf, persona: dict, datos: dict):
    """Una A4 acostada. `datos`: titulo, texto, textoOrador, evento, fecha, firma, cargo, color, logo."""
    color = color_de(datos.get("color"))
    pdf.caja(0, 0, 297, 9, color)
    pdf.caja(0, 201, 297, 9, color)
    if datos.get("logo"):
        pdf.imagen(datos["logo"], 118.5, 19, 60, 24)
    pdf.texto(148.5, 62, datos["titulo"], "R", 27, color, centrado=True)
    nombre, tam = entra(persona["nombre"], "B", 44, 22, 235, 2)
    for i, r in enumerate(nombre):
        pdf.texto(148.5, 90 + i * tam * 0.4, r, "B", tam, TINTA, centrado=True)
    habla = persona.get("papel") in ("orador", "panelista")
    cuerpo = datos["textoOrador"] if habla else datos["texto"]
    y = 104 + (len(nombre) - 1) * tam * 0.4
    pdf.texto(148.5, y, entra(cuerpo, "R", 18, 12, 225, 1)[0][0], "R", 18, TINTA, centrado=True)
    evento, tam = entra(datos["evento"], "B", 24, 15, 225, 2)
    y += 5
    for r in evento:
        y += tam * 0.42
        pdf.texto(148.5, y, r, "B", tam, TINTA, centrado=True)
    if datos.get("fecha"):
        pdf.texto(148.5, y + 9, datos["fecha"], "R", 15, TENUE, centrado=True)
    if datos.get("firma"):
        pdf.linea(103.5, 174, 193.5, 174, TENUE, 0.25)
        pdf.texto(148.5, 181, entra(datos["firma"], "B", 13, 9, 88, 1)[0][0], "B", 13, TINTA, centrado=True)
        if datos.get("cargo"):
            pdf.texto(148.5, 187, entra(datos["cargo"], "R", 11, 8, 110, 1)[0][0], "R", 11, TENUE, centrado=True)
    pdf.pagina()


def nombre_de_archivo(nombre: str) -> str:
    limpio = re.sub(r'[\\/:*?"<>|\x00-\x1f]', " ", nombre)
    return " ".join(limpio.split())[:80].rstrip(". ") or "-"


def certificados(carpeta: Path, personas: list, datos: dict, todos: str, avance=lambda hechos: None) -> None:
    """Uno por persona, para mandar, y uno con todos, para imprimir."""
    carpeta.mkdir(parents=True, exist_ok=True)
    junto, usados = Pdf(carpeta / f"{nombre_de_archivo(todos)}.pdf", 297, 210, letras()), {nombre_de_archivo(todos).lower()}
    for i, p in enumerate(personas, 1):
        base = nombre = nombre_de_archivo(p["nombre"])
        n = 1
        while nombre.lower() in usados:  # dos personas que se llaman igual
            n += 1
            nombre = f"{base} ({n})"
        usados.add(nombre.lower())
        uno = Pdf(carpeta / f"{nombre}.pdf", 297, 210, letras())
        hoja_certificado(uno, p, datos)
        uno.cerrar()
        hoja_certificado(junto, p, datos)
        avance(i)
    junto.cerrar()

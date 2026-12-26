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
    """Por nombre, sin que los acentos ni las mayúsculas cambien el lugar. Con los acentos sueltos (como
    llegan de un PDF o de un archivo de Mac) unidos a su letra, y sin los lugares por llenar de una
    plantilla: «‹Orador 1›» no viene a retirar su credencial."""
    con_nombre = [{**p, "nombre": n} for p in personas if (n := unido(p.get("nombre"))) and "‹" not in n]
    return sorted(con_nombre, key=lambda p: unicodedata.normalize("NFKD", p["nombre"]).encode("ascii", "ignore").lower() or p["nombre"].encode())


def unido(texto) -> str:
    return " ".join(unicodedata.normalize("NFC", str(texto or "")).split())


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
    """El tamaño más grande en el que `texto` entra entero en `cuantos` renglones: (renglones, puntos).
    Si ni a `minimo` entra, se suma un renglón y se sigue achicando: nunca se pierde un apellido."""
    texto, tope, lugar = unido(texto), puntos, cuantos
    while True:
        r = renglones(texto, letra, puntos, ancho)
        if len(r) <= lugar and all(letras()[letra].ancho(x, puntos) <= ancho for x in r):
            return r, puntos
        if puntos > minimo:
            puntos -= 1
        elif lugar == cuantos:
            lugar, puntos = cuantos + 1, min(tope, minimo + 2)
        elif puntos > 1:
            puntos -= 0.5
        else:
            return r, puntos


def tinta_sobre(color: str) -> str:
    """Blanco, o casi negro si el color es claro."""
    r, g, b = (int(color[i:i + 2], 16) / 255 for i in (1, 3, 5))
    luz = sum(p * (v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4) for p, v in ((0.2126, r), (0.7152, g), (0.0722, b)))
    return "#ffffff" if 1.05 / (luz + 0.05) >= 4.5 else TINTA


def se_puede(persona: dict) -> bool:
    """Si esta tipografía tiene todas las letras del nombre: con una que falte saldría un cuadrado."""
    return not letras()["B"].faltan(persona["nombre"])


MEDIDAS = {"chica": (86, 54), "mediana": (90, 65), "grande": (100, 140)}  # las de los portacredenciales
HOJAS = {"a4": (210, 297), "carta": (215.9, 279.4)}
MINIMO = 14  # el nombre más chico que se lee de parado


def credenciales(archivo: Path, personas: list, evento: str, papeles: dict, color: str = "", logo: str = "",
                 medida: str = "mediana", hoja: str = "a4", apoyo: list = ()) -> dict:
    """Las que entren por hoja, con las marcas para cortar. Devuelve cuántas hojas y a quiénes, por su
    lugar en la lista, les quedó el nombre más chico de lo que se lee de parado."""
    ancho, alto = MEDIDAS.get(medida, MEDIDAS["mediana"])
    hoja_w, hoja_h = HOJAS.get(hoja, HOJAS["a4"])
    columnas, filas = int(hoja_w // ancho), int(hoja_h // alto)
    por_hoja, x0, y0 = columnas * filas, (hoja_w - columnas * ancho) / 2, (hoja_h - filas * alto) / 2
    k = min(ancho / 90, alto / 65)
    grande = alto > ancho  # parada, el nombre tiene más lugar para abajo
    color = color_de(color)
    claro, franja = tinta_sobre(color), 15 * k * (2 if grande else 1)
    logo_w = (20 if not grande else 30) * k
    titulo, tam_titulo = entra(evento, "B", 12 * k * (1.3 if grande else 1), 9, ancho - (logo_w + 14 if logo else 12), 2 if not grande else 3)
    pdf, hojas, chicos = Pdf(archivo, hoja_w, hoja_h, letras()), 0, []
    for i, p in enumerate(personas):
        lugar = i % por_hoja
        x, y = x0 + (lugar % columnas) * ancho, y0 + (lugar // columnas) * alto
        pdf.caja(x, y, ancho, franja, color)
        paso = tam_titulo * 0.4
        for n, r in enumerate(titulo):
            pdf.texto(x + 6, y + franja / 2 + tam_titulo * 0.12 + (n - (len(titulo) - 1) / 2) * paso, r, "B", tam_titulo, claro)
        if logo:
            pdf.caja(x + ancho - logo_w - 4, y + franja * 0.13, logo_w, franja * 0.74, "#ffffff")
            pdf.imagen(logo, x + ancho - logo_w - 3, y + franja * 0.18, logo_w - 2, franja * 0.64)
        nombre, tam = entra(p["nombre"], "B", 34 if grande else 27 * k, MINIMO, ancho - 12, 3 if grande else 2)
        if tam < MINIMO:
            chicos.append(i)
        papel = papeles.get(p.get("papel") or "", "")
        fila = 7 * k * (1.6 if grande else 1) if apoyo else 0  # los auspiciantes, al pie
        if apoyo:
            en_fila(pdf, apoyo, x + 6, y + alto - fila - 3, ancho - 12, fila)
        abajo = alto - 8 * k - fila
        medio = (franja + (abajo - 5 if papel else alto - 3 - fila)) / 2
        for n, r in enumerate(nombre):
            pdf.texto(x + ancho / 2, y + medio + tam * 0.12 + (n - (len(nombre) - 1) / 2) * tam * 0.4, r, "B", tam, TINTA, centrado=True)
        if papel:
            pdf.texto(x + ancho / 2, y + abajo, papel, "R", 13 * max(k, 0.85), TENUE, centrado=True)
        for cx, cy in ((x, y), (x + ancho, y), (x, y + alto), (x + ancho, y + alto)):
            for sx, sy in ((3, 0), (-3, 0), (0, 3), (0, -3)):  # las cruces de corte
                pdf.linea(cx, cy, cx + sx, cy + sy, "#a0a4ad", 0.1)
        if lugar == por_hoja - 1 or i == len(personas) - 1:
            pdf.pagina()
            hojas += 1
    pdf.cerrar()
    return {"hojas": hojas, "chicos": chicos}


def en_fila(pdf: Pdf, logos: list, x: float, y: float, ancho: float, alto: float):
    """Los logos uno al lado del otro, del mismo lugar cada uno y centrados."""
    lugar = min(alto * 3, ancho / len(logos))
    x += (ancho - lugar * len(logos)) / 2
    for i, logo in enumerate(logos):
        pdf.imagen(logo, x + i * lugar + lugar * 0.06, y, lugar * 0.88, alto)


def cuerpo_certificado(persona: dict, datos: dict, k: float):
    """Del título al detalle, con las letras y los espacios por `k`: los renglones y dónde termina el último."""
    y, salen = 62 if datos.get("logo") else 50, []

    def poner(texto, letra, tope, piso, lugar, lineas, antes, tinta=TINTA):
        nonlocal y
        partes, tam = entra(texto, letra, tope * k, min(piso, tope * k), lugar, lineas)
        for n, r in enumerate(partes):
            y += antes * k if n == 0 else tam * 0.42
            salen.append((y, r, letra, tam, tinta))

    poner(datos["titulo"], "R", 27, 14, 235, 1, 0, None)
    poner(persona["nombre"], "B", 44, 22, 235, 2, 28)
    habla = persona.get("papel") in ("orador", "panelista")
    poner(datos["textoOrador"] if habla else datos.get("textoDistancia") or datos["texto"] if persona.get("canal") == "online" else datos["texto"],
          "R", 18, 12, 225, 1, 14)
    poner(datos["evento"], "B", 24, 15, 225, 2, 15)
    if fecha := persona.get("fecha") or datos.get("fecha"):
        poner(fecha, "R", 15, 9, 225, 1, 9, TENUE)
    if datos.get("detalle"):
        poner(datos["detalle"], "R", 13, 9, 225, 1, 8, TENUE)
    return salen, y


def hoja_certificado(pdf: Pdf, persona: dict, datos: dict):
    """Una A4 (o carta) acostada. `datos`: titulo, texto, textoOrador, textoDistancia, evento, fecha, detalle, firma, cargo,
    color, logo, apoyo (logos al pie). La `fecha` de la persona, si tiene, va antes que la del evento."""
    color, ancho, alto = color_de(datos.get("color")), pdf.ancho, pdf.alto
    medio = ancho / 2
    pdf.caja(0, 0, ancho, 9, color)
    pdf.caja(0, alto - 9, ancho, 9, color)
    if datos.get("logo"):
        pdf.imagen(datos["logo"], medio - 30, 19, 60, 24)
    pie = 12 if datos.get("apoyo") else 0
    fondo = alto - 36 - pie - 12 if datos.get("firma") else alto - 15 - pie
    for k in (1, 0.9, 0.8, 0.7, 0.6):  # con todo largo a la vez, se achica entero antes que pisar la firma
        renglones, y = cuerpo_certificado(persona, datos, k)
        if y <= fondo:
            break
    for y, r, letra, tam, tinta in renglones:
        pdf.texto(medio, y, r, letra, tam, tinta or (color if tinta_sobre(color) == "#ffffff" else TINTA), centrado=True)
    if pie:
        en_fila(pdf, datos["apoyo"], 20, alto - 23, ancho - 40, 11)
    if datos.get("firma"):
        pdf.linea(medio - 45, alto - 36 - pie, medio + 45, alto - 36 - pie, TENUE, 0.25)
        y = alto - 29 - pie
        for clave, letra, tope, piso, lugar, tinta in (("firma", "B", 13, 9, 88, TINTA), ("cargo", "R", 11, 8, 110, TENUE)):
            for r in (partes := entra(datos.get(clave), letra, tope, piso, lugar, 1))[0]:
                pdf.texto(medio, y, r, letra, partes[1], tinta, centrado=True)
                y += 5.5
    pdf.pagina()


def nombre_de_archivo(nombre: str) -> str:
    limpio = re.sub(r'[\\/:*?"<>|\x00-\x1f]', " ", nombre)
    return " ".join(limpio.split())[:80].rstrip(". ") or "-"


def certificados(carpeta: Path, personas: list, datos: dict, todos: str, avance=lambda hechos: None, hoja: str = "a4") -> None:
    """Uno por persona, para mandar, y uno con todos, para imprimir."""
    carpeta.mkdir(parents=True, exist_ok=True)
    alto, ancho = HOJAS.get(hoja, HOJAS["a4"])
    junto, usados = Pdf(carpeta / f"{nombre_de_archivo(todos)}.pdf", ancho, alto, letras()), {nombre_de_archivo(todos).lower()}
    for i, p in enumerate(personas, 1):
        base = nombre = nombre_de_archivo(p["nombre"])
        n = 1
        while nombre.lower() in usados:  # dos personas que se llaman igual
            n += 1
            nombre = f"{base} ({n})"
        usados.add(nombre.lower())
        uno = Pdf(carpeta / f"{nombre}.pdf", ancho, alto, letras())
        hoja_certificado(uno, p, datos)
        uno.cerrar()
        hoja_certificado(junto, p, datos)
        avance(i)
    junto.cerrar()

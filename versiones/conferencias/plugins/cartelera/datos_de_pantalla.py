"""Del texto que escribe la agenda a lo que dibuja el QML. Sin el SDK: se prueba solo."""
import json
import re
from pathlib import Path

# Los mismos cuatro de la ventana (Conferencias.qml, `temas`): una prueba mira que no se separen.
TEMAS = {
    "escenario": dict(fondo="#05262c", tinta="#eefafa", tenue="#a5c6ca", acento="#ff8fb1", sobreAcento="#2a0714", tarjeta="#0c3a42", linea="#1e535c"),
    "auditorio": dict(fondo="#fbfbfd", tinta="#171c38", tenue="#575d7a", acento="#ff8261", sobreAcento="#2a0d05", tarjeta="#f0f2fa", linea="#d8dcee"),
    "neon": dict(fondo="#0c0a16", tinta="#f3f0ff", tenue="#aaa3c8", acento="#5ef0c0", sobreAcento="#05241a", tarjeta="#171230", linea="#332957"),
    "papel": dict(fondo="#fdf8f0", tinta="#22333b", tenue="#5d6a70", acento="#22333b", sobreAcento="#fdf8f0", tarjeta="#f7eddd", linea="#e6d6bf"),
}
COLOR = re.compile(r"#[0-9a-fA-F]{6}")


def colores(valores: dict) -> dict:
    """Los del tema, con lo que se haya elegido aparte. Un color mal escrito se ignora."""
    c = dict(TEMAS.get(str(valores.get("tema") or ""), TEMAS["escenario"]))
    destacado, fondo = (str(valores.get(k) or "").strip() for k in ("destacado", "fondo"))
    if COLOR.fullmatch(destacado):
        c["acento"], c["sobreAcento"] = destacado, legible(destacado)
    if COLOR.fullmatch(fondo):
        tinta = legible(fondo)
        c.update(fondo=fondo, tinta=tinta, tenue=mezcla(tinta, fondo, 0.72), tarjeta=mezcla(tinta, fondo, 0.09), linea=mezcla(tinta, fondo, 0.22))
    return c


def _rgb(color: str) -> list:
    return [int(color[i:i + 2], 16) for i in (1, 3, 5)]


def _luz(color: str) -> float:
    r, g, b = ((v / 255 / 12.92 if v / 255 <= 0.03928 else ((v / 255 + 0.055) / 1.055) ** 2.4) for v in _rgb(color))
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contraste(a: str, b: str) -> float:
    x, y = sorted((_luz(a), _luz(b)))
    return (y + 0.05) / (x + 0.05)


def legible(fondo: str) -> str:
    """Tinta clara u oscura, la que más se lea sobre `fondo`."""
    return max("#ffffff", "#000000", key=lambda t: contraste(t, fondo))


def mezcla(a: str, b: str, cuanto: float) -> str:
    return "#" + "".join(f"{round(x * cuanto + y * (1 - cuanto)):02x}" for x, y in zip(_rgb(a), _rgb(b)))


def renglones(texto: str) -> list:
    """Uno por línea: «09:30 | Título | Quién habla | ahora». Lo último: ahora, pausa, cancelada o nada."""
    salen = []
    for linea in str(texto or "").splitlines():
        c = [x.strip() for x in linea.split("|")] + [""] * 4
        if c[1]:
            salen.append({"hora": c[0], "titulo": c[1], "quien": c[2], "estado": c[3]})
    return salen


def cuantos(valores: dict) -> int:
    try:
        return max(2, min(10, int(float(valores.get("cuantas") or 7))))
    except (TypeError, ValueError):
        return 7


def logos(texto: str, tope: int = 8) -> list:
    """Uno por línea, como los escribe la agenda; los que ya no están se saltean."""
    salen = []
    for linea in str(texto or "").splitlines():
        p = Path(linea.strip())
        if linea.strip() and p.is_file():
            salen.append(p.resolve().as_uri())
    return salen[:tope]


def armar(plantilla: str, datos: dict) -> str:
    """El QML con sus datos adentro. JSON es JavaScript; el separador de línea de Unicode, no en todos lados."""
    literal = json.dumps(datos, ensure_ascii=False).replace("\u2028", " ").replace("\u2029", " ")
    return plantilla.replace("({}) /*DATOS*/", f"({literal})", 1)

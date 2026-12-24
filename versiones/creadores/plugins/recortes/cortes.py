"""De un momento marcado a su recorte vertical: qué archivo, desde qué segundo y con qué forma.

La grabación se guarda en tramos (``ba-<fecha>-00000.mkv``, ``-00001.mkv``…), seguidos y sin hueco. Un
momento guarda su segundo desde que se empezó a grabar y uno de esos archivos: con las duraciones se sabe
en cuál cae, y un recorte puede empezar en un tramo y terminar en el que sigue.

Acá no se habla con el programa: ``plugin.py`` hace eso.
"""
from __future__ import annotations

import re
import time
from pathlib import Path

TRAMO = re.compile(r"^(?P<base>.+?)(?:-parte(?P<parte>\d+))?-(?P<n>\d{5})$")
VIDEOS = {".mkv", ".mp4", ".mov", ".flv"}
ANCHO, ALTO = 1080, 1920


def tramos(archivo: Path) -> list[Path]:
    """Todos los tramos de la misma grabación, en orden. Si se pasó a MP4, los MP4."""
    m = TRAMO.match(archivo.stem)
    if not m:
        return [archivo] if archivo.is_file() else []
    por: dict[tuple[int, int], Path] = {}
    for f in sorted(archivo.parent.iterdir()):
        x = TRAMO.match(f.stem)
        if not x or x["base"] != m["base"] or f.suffix.lower() not in VIDEOS:
            continue
        k = (int(x["parte"] or 1), int(x["n"]))
        if k not in por or f.suffix.lower() != ".mkv":
            por[k] = f
    # Tras un corte la grabación sigue en otra «parte» y no se sabe cuánto duró el hueco: el segundo del
    # momento ya no dice dónde está. Se usa solo la parte en la que se marcó.
    parte = int(m["parte"] or 1)
    return [por[k] for k in sorted(por) if k[0] == parte]


def carpeta_de(archivo: Path) -> str:
    """«2026-12-23 21.30»: cuándo se empezó a grabar, que va en el nombre (``ba-<segundos>``)."""
    m = TRAMO.match(archivo.stem)
    base = m["base"] if m else archivo.stem
    seg = re.search(r"-(\d{10})$", base)
    return time.strftime("%Y-%m-%d %H.%M", time.localtime(int(seg[1]))) if seg else base


def tramo_de(duraciones: list[float], desde: float, hasta: float) -> list[tuple[int, float, float]]:
    """[(índice del archivo, desde, hasta)] que cubren ese rato, en segundos de cada archivo."""
    fin_total = sum(duraciones)
    desde, hasta = max(0.0, desde), min(hasta, fin_total)
    r, ini = [], 0.0
    for i, d in enumerate(duraciones):
        a, b = max(desde, ini), min(hasta, ini + d)
        if b - a > 0.05:
            r.append((i, round(a - ini, 3), round(b - ini, 3)))
        ini += d
    return r


def nombre_de(n: int, titulo: str) -> str:
    """«03 El salto imposible»: sirve de nombre de archivo en los tres sistemas."""
    limpio = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "", titulo or "")
    limpio = re.sub(r"\s+", " ", limpio).strip(" .")[:60].strip(" .")
    return f"{n:02d} {limpio}".strip()


def filtro(camara: list[float] | None) -> str:
    """La forma vertical. Con el lugar de la cámara: la cara arriba y el juego abajo. Sin eso: la imagen
    entera en el medio, sobre ella misma desenfocada, así no se corta a nadie."""
    if camara:
        x, y, w, h = (float(v) for v in camara)
        arriba = 608  # la cámara; lo demás, el juego
        abajo = ALTO - arriba
        return (
            "[v]split=2[a][b];"
            f"[a]crop=iw*{w}:ih*{h}:iw*{x}:ih*{y},scale={ANCHO}:{arriba}:force_original_aspect_ratio=increase,crop={ANCHO}:{arriba}[cara];"
            f"[b]crop='min(iw,ih*{ANCHO}/{abajo})':ih,scale={ANCHO}:{abajo}:force_original_aspect_ratio=increase,crop={ANCHO}:{abajo}[juego];"
            "[cara][juego]vstack,setsar=1,format=yuv420p[fv]"
        )
    return (
        "[v]split=2[a][b];"
        f"[a]scale=270:480:force_original_aspect_ratio=increase,crop=270:480,boxblur=12:2,scale={ANCHO}:{ALTO},eq=brightness=-0.12[fondo];"
        f"[b]scale={ANCHO}:-2[entera];"
        "[fondo][entera]overlay=0:(H-h)/2,setsar=1,format=yuv420p[fv]"
    )


def orden(archivos: list[Path], partes: list[tuple[int, float, float]], camara, codificador: list[str], salida: Path,
          con_audio: bool = True) -> list[str]:
    """Los argumentos de ffmpeg para un recorte."""
    a: list[str] = ["-y", "-hide_banner", "-loglevel", "error"]
    for i, desde, hasta in partes:
        a += ["-ss", str(desde), "-t", str(round(hasta - desde, 3)), "-i", str(archivos[i])]
    n = len(partes)
    if con_audio:
        cadena = "".join(f"[{k}:v:0][{k}:a:0]" for k in range(n)) + f"concat=n={n}:v=1:a=1[v][fa];"
    else:
        cadena = "".join(f"[{k}:v:0]" for k in range(n)) + f"concat=n={n}:v=1:a=0[v];"
    a += ["-filter_complex", cadena + filtro(camara), "-map", "[fv]"]
    if con_audio:
        a += ["-map", "[fa]", "-c:a", "aac", "-b:a", "160k"]
    return a + ["-c:v", *codificador, "-movflags", "+faststart", str(salida)]

"""ffmpeg, ffprobe, yt-dlp y gst-launch del programa (vienen incluidos).

El programa los pone primeros en el PATH de cada plugin, así que
``subprocess.run(["ffmpeg", ...])`` ya usa los suyos. Esto es para quien quiera
la ruta exacta o correrlos sin pensar en eso::

    from ba_plugin import herramientas
    info = herramientas.probar("/ruta/video.mp4")          # ffprobe en JSON
    herramientas.correr("ffmpeg", "-i", src, "-c", "copy", dst)

No bajes ffmpeg ni instales nada: ya está.
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import shutil
import subprocess

_VARS = {"ffmpeg": "BA_FFMPEG", "ffprobe": "BA_FFPROBE", "yt-dlp": "BA_YTDLP", "gst-launch-1.0": "BA_GST_LAUNCH"}


def ruta(nombre: str) -> str:
    """Ruta completa de una herramienta del programa («ffmpeg», «yt-dlp»…)."""
    var = _VARS.get(nombre)
    if var and os.environ.get(var) and os.path.isfile(os.environ[var]):
        return os.environ[var]
    carpeta = os.environ.get("BA_HERRAMIENTAS", "")
    for n in (nombre, nombre + ".exe"):
        p = os.path.join(carpeta, n)
        if carpeta and os.path.isfile(p):
            return p
    encontrada = shutil.which(nombre)
    if encontrada:
        return encontrada
    raise FileNotFoundError(f"{nombre}: no está en el programa (¿falta make deps-herramientas?)")


def correr(nombre: str, *args: str, tope: float | None = None, **kw) -> subprocess.CompletedProcess:
    """Corre la herramienta; devuelve el CompletedProcess (texto en stdout/stderr)."""
    return subprocess.run([ruta(nombre), *map(str, args)], capture_output=True, text=True, timeout=tope, **kw)


def probar(archivo: str) -> dict:
    """ffprobe de un archivo: {format, streams} en JSON."""
    r = correr("ffprobe", "-v", "error", "-print_format", "json", "-show_format", "-show_streams", archivo, tope=60)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.strip() or f"ffprobe falló ({r.returncode})")
    return json.loads(r.stdout)


def duracion(archivo: str) -> float:
    """Cuánto dura, en segundos (0 si no lo dice)."""
    return float(probar(str(archivo))["format"].get("duration") or 0)


def tramos(archivo: str) -> list[tuple[str, float, float]]:
    """La grabación de `archivo`, que el programa parte en varios: [(ruta, en qué segundo empieza, cuánto dura)].

    Quien anota «esto pasó en el segundo 1500» cuenta desde el principio de la grabación y nombra uno
    cualquiera de sus archivos. Si al terminar se pasó a MP4 y el .mkv ya no está, se usa el MP4. Vacía si no
    está, o si falta uno del medio."""
    ruta = pathlib.Path(archivo)
    m = re.match(r"(.+)-(\d{5})$", ruta.stem)

    def buscar(nombre):
        hay = (ruta.with_name(nombre + e) for e in (ruta.suffix, ".mp4", ".mov", ".mkv"))
        return next((str(f) for f in hay if f.is_file()), None)

    if not m:
        solo = buscar(ruta.stem)
        return [(solo, 0.0, duracion(solo))] if solo else []
    todos, desde = [], 0.0
    while uno := buscar(f"{m[1]}-{len(todos):05d}"):
        dura = duracion(uno)
        todos.append((uno, desde, dura))
        desde += dura
    return todos if len(todos) > int(m[2]) else []


def en_tramo(archivo: str, desde: float, hasta: float) -> tuple[str, float, float]:
    """El archivo donde cae ese rato y los segundos contados ahí. Si cruza de uno a otro, el que tiene más."""
    todos = tramos(archivo)
    if not todos:
        raise FileNotFoundError(archivo)
    ruta, ini, dura = max(todos, key=lambda t: min(hasta, t[1] + t[2]) - max(desde, t[1]))
    return ruta, max(0.0, desde - ini), min(dura, hasta - ini)

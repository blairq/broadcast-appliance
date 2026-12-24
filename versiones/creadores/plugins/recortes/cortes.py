"""De un momento marcado a su recorte vertical: qué archivo, desde qué segundo y con qué forma.

La grabación se guarda en tramos (``ba-<fecha>-00000.mkv``, ``-00001.mkv``…), seguidos y sin hueco. Un
momento guarda su segundo desde que se empezó a grabar y uno de esos archivos: con las duraciones se sabe
en cuál cae, y un recorte puede empezar en un tramo y terminar en el que sigue.

Acá no se habla con el programa: ``plugin.py`` hace eso.
"""
from __future__ import annotations

import json
import re
import time
from pathlib import Path

TRAMO = re.compile(r"^(?P<base>.+?)(?:-parte(?P<parte>\d+))?-(?P<n>\d{5})$")
VIDEOS = {".mkv", ".mp4", ".mov", ".flv"}
ANCHO, ALTO = 1080, 1920
ENTERO = "entero"  # en vez de la cámara: la imagen completa, sin pasarla a vertical
HECHOS = ".recortes.json"  # con qué se cortó cada uno, en la misma carpeta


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


def nombre_de(seg: float, titulo: str) -> str:
    """«00.12.34 El salto imposible»: el minuto de la grabación ordena la carpeta y no cambia si se saca otro
    momento. Sirve de nombre de archivo en los tres sistemas."""
    limpio = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "", titulo or "")
    limpio = re.sub(r"\s+", " ", limpio).strip(" .")[:60].strip(" .")
    s = int(seg)
    return f"{s // 3600:02d}.{s // 60 % 60:02d}.{s % 60:02d} {limpio}".strip()


def _hechos(carpeta: Path) -> dict:
    try:
        return json.loads((carpeta / HECHOS).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def anotar(carpeta: Path, clave: str, forma: list, salida: Path) -> None:
    """Deja anotado con qué se cortó. Si ese momento tenía otro recorte, lo reemplaza: se borra el viejo solo
    si sigue como salió de acá, porque quien edita puede haber guardado encima."""
    todo = _hechos(carpeta)
    viejo = todo.get(clave)
    if viejo and viejo["archivo"] != salida.name:
        f = carpeta / viejo["archivo"]
        if f.is_file() and f.stat().st_size == viejo["pesa"]:
            f.unlink()
    todo[clave] = {"archivo": salida.name, "forma": forma, "pesa": salida.stat().st_size}
    (carpeta / HECHOS).write_text(json.dumps(todo, ensure_ascii=False), encoding="utf-8")


def ya_estaba(carpeta: Path, clave: str, forma: list, salida: Path) -> bool:
    """Ese pedazo ya está cortado así. Si cambió el nombre del momento, cambia el del archivo."""
    x = _hechos(carpeta).get(clave)
    if not x or x["forma"] != forma or not (carpeta / x["archivo"]).is_file():
        return False
    if x["archivo"] != salida.name:
        (carpeta / x["archivo"]).replace(salida)
        anotar(carpeta, clave, forma, salida)
    return True


def filtro(camara: list[float] | str | None) -> str:
    """La forma vertical, salvo con ENTERO. Con el lugar de la cámara: la cara arriba y el juego abajo. Sin eso: la imagen
    entera en el medio, sobre ella misma desenfocada, así no se corta a nadie."""
    if camara == ENTERO:
        return "[v]setsar=1,format=yuv420p[fv]"
    if camara:
        x, y, w, h = (float(v) for v in camara)
        arriba = 608  # la cámara; lo demás, el juego
        abajo = ALTO - arriba
        # El juego va centrado, corrido lo justo para que no asome la cámara en el borde.
        medio = "(iw-ow)/2"
        corre = f"min(iw-ow,max({medio},iw*{round(x + w, 4)}))" if x + w / 2 < 0.5 else f"max(0,min({medio},iw*{x}-ow))"
        return (
            "[v]split=2[a][b];"
            f"[a]crop=iw*{w}:ih*{h}:iw*{x}:ih*{y},scale={ANCHO}:{arriba}:force_original_aspect_ratio=increase,crop={ANCHO}:{arriba}[cara];"
            f"[b]crop='min(iw,ih*{ANCHO}/{abajo})':ih:'{corre}':0,scale={ANCHO}:{abajo}:force_original_aspect_ratio=increase,crop={ANCHO}:{abajo}[juego];"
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


# --- Lo que se tapó --------------------------------------------------------------------------------------
# El programa anota lo tapado en segundos de la grabación (``tapados``) y marca los momentos que lo pisan
# (``cuidado``); solo una persona, mirándolo, los aprueba (``revisado``). El que pide un recorte puede no
# saberlo, o armar un momento propio: se compara con lo que dice el programa, no con lo que dice el pedido.

def grabacion(archivo) -> str:
    """La grabación de un archivo, sin la extensión ni el número de tramo: como la cuenta el programa."""
    a = str(archivo or "")
    punto = a.rfind(".")
    if punto >= 0 and not re.search(r"[/\\]", a[punto:]):
        a = a[:punto]
    return re.sub(r"-\d+$", "", a)


def pisa(m: dict, tapados: list) -> bool:
    """Ese rato de la grabación tiene algo que se tapó."""
    try:
        desde = float(m.get("desdeSeg", -1))
        hasta = desde + float(m.get("dura") or 33)
    except (TypeError, ValueError):
        return True
    if desde < 0:
        return False
    for t in tapados or []:
        if not isinstance(t, dict) or grabacion(t.get("archivo")) != grabacion(m.get("archivo")):
            continue
        if float(t.get("desdeSeg") or 0) < hasta and float(t.get("hastaSeg") or 0) > desde:
            return True
    return False


def _mismo_rato(a: dict, b: dict) -> bool:
    return (grabacion(a.get("archivo")) == grabacion(b.get("archivo")) and float(a.get("desdeSeg", -1)) == float(b.get("desdeSeg", -1))
            and float(a.get("dura") or 33) == float(b.get("dura") or 33))


def falta_mirarlo(m: dict, programa: dict | None) -> str:
    """Por qué no se puede cortar todavía ("" si se puede). `programa`: lo que el programa ve (``vista.privado``),
    con ``momentos`` y ``tapados``; None si no se pudo leer, y entonces no se corta nada que pueda tener algo."""
    if programa is None:
        return "no se pudo comprobar con el programa si ahí se tapó algo"
    suyo = next((k for k in programa.get("momentos") or [] if isinstance(k, dict) and k.get("id") and k.get("id") == m.get("id")), None)
    aprobado = suyo is not None and _mismo_rato(suyo, m) and suyo.get("revisado") is True
    if aprobado:
        return ""
    if suyo is not None and _mismo_rato(suyo, m) and suyo.get("cuidado") is True:
        return "ahí se tapó algo: primero lo tiene que mirar una persona"
    if m.get("cuidado") is True or pisa(m, programa.get("tapados") or []):
        return "ahí se tapó algo: primero lo tiene que mirar una persona"
    return ""


APARTADOS = "Apartados"


def apartar(carpeta: Path, siguen: set[str]) -> list[str]:
    """Los recortes de esta carpeta cuyo momento ya no está, o pasó a pedir «Revisar», van a «Apartados»: la
    carpeta de recortes es la que se sube. Solo los de momentos del programa (su clave es la hora en que se
    marcó); los que se cortaron de un rato elegido a mano quedan. Devuelve los nombres que se movieron."""
    todo = _hechos(carpeta)
    movidos = []
    for clave, x in list(todo.items()):
        if clave in siguen or not re.fullmatch(r"\d{12,}", clave):
            continue
        f = carpeta / x["archivo"]
        if f.is_file():
            (carpeta / APARTADOS).mkdir(exist_ok=True)
            f.replace(carpeta / APARTADOS / f.name)
            movidos.append(f.name)
        del todo[clave]
    if movidos or len(todo) != len(_hechos(carpeta)):
        (carpeta / HECHOS).write_text(json.dumps(todo, ensure_ascii=False), encoding="utf-8")
    return movidos

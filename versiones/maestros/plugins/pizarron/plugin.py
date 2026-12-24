"""La foto del pizarrón, para el que faltó: se saca sola en unos segundos y se suma al tema que se está dando.

Nada se publica solo: la foto queda en esta computadora hasta que el docente la mira y la suma.
"""
import base64
import json
import subprocess
import threading
import time
from pathlib import Path

import ba_plugin as ba
import numpy as np
from ba_plugin import herramientas

import limpiar

plugin = ba.Plugin()
_uno = threading.Lock()
_foto: dict = {}  # la última: estado, archivo (la arreglada), cruda, error, sumada, tema
TOMAS, CADA = 7, 0.6
FOTOS = plugin.dir / "datos" / "fotos"
AJUSTES = plugin.dir / "datos" / "ajustes.json"
GUARDADAS = 12  # las que no se sumaron: después se borran las más viejas


class Falta(Exception):
    """Un motivo que la ventana sabe decir en su idioma: camara, imagen, foto, esquinas."""


def ajustes() -> dict:
    try:
        a = json.loads(AJUSTES.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        a = {}
    return {"camara": "", "esquinas": limpiar.ENTERO, "modo": "claro", **(a if isinstance(a, dict) else {})}


def guardar(cambios: dict) -> dict:
    a = {**ajustes(), **{k: v for k, v in cambios.items() if k in ("camara", "esquinas", "modo") and v not in (None, "")}}
    try:
        a["esquinas"] = limpiar.esquinas_validas(a["esquinas"])
    except (TypeError, ValueError) as e:
        raise Falta("esquinas") from e
    if a["modo"] not in limpiar.MODOS:
        a["modo"] = "claro"
    AJUSTES.parent.mkdir(parents=True, exist_ok=True)
    AJUSTES.write_text(json.dumps(a, ensure_ascii=False), encoding="utf-8")
    plugin.mostrar("ajustes", a)
    return a


def leer(datos: bytes) -> np.ndarray:
    """Un JPG o PNG a (alto, ancho, 3)."""
    r = subprocess.run([herramientas.ruta("ffmpeg"), "-v", "error", "-i", "-", "-frames:v", "1", "-f", "image2pipe", "-c:v", "ppm", "-"],
                       input=datos, capture_output=True, timeout=30)
    partes = r.stdout.split(b"\n", 3)
    if r.returncode != 0 or len(partes) < 4 or partes[0] != b"P6":
        raise Falta("imagen")
    ancho, alto = map(int, partes[1].split())
    return np.frombuffer(partes[3], np.uint8, ancho * alto * 3).reshape(alto, ancho, 3)


def escribir(foto: np.ndarray, archivo: Path) -> None:
    alto, ancho = foto.shape[:2]
    archivo.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([herramientas.ruta("ffmpeg"), "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{ancho}x{alto}", "-i", "-",
                        "-frames:v", "1", "-update", "1", "-q:v", "2", str(archivo)], input=foto.tobytes(), capture_output=True, timeout=30)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.decode(errors="replace")[-300:])


def toma(camara: str) -> np.ndarray:
    r = plugin.llamar("foto_fuente", {"name": camara, "maxWidth": 1920, "quality": 95})
    if isinstance(r, dict) and r.get("imagen"):
        return leer(base64.b64decode(r["imagen"]))
    if isinstance(r, dict) and r.get("capturas"):
        archivo = Path(r["capturas"][-1])
        try:
            return leer(archivo.read_bytes())
        finally:
            archivo.unlink(missing_ok=True)
    raise Falta("imagen")


def rehacer(crudo: Path, a: dict) -> Path:
    foto = limpiar.limpiar(limpiar.enderezar(leer(crudo.read_bytes()), a["esquinas"]), a["modo"])
    archivo = FOTOS / f"pizarron-{time.time_ns() // 1_000_000}.jpg"  # otro nombre cada vez: la ventana no muestra la vieja
    escribir(foto, archivo)
    return archivo


def ordenar() -> None:
    for patron in ("pizarron-*.jpg", "toma-*.jpg"):
        for f in sorted(FOTOS.glob(patron))[:-GUARDADAS]:
            f.unlink(missing_ok=True)


def mostrar(**cambios) -> None:
    _foto.update(cambios)
    plugin.mostrar("foto", dict(_foto))


def trabajar(hacer) -> dict:
    """Contesta enseguida; cómo va y cómo terminó queda en ``foto``."""
    if not _uno.acquire(blocking=False):
        raise RuntimeError("todavía está con la foto anterior")

    def correr():
        try:
            hacer()
        except Falta as e:
            mostrar(estado="error", error=str(e))
        except Exception as e:  # noqa: BLE001 — lo que sea, se cuenta
            plugin.log(repr(e))
            mostrar(estado="error", error="otro", detalle=str(e))
        finally:
            _uno.release()

    threading.Thread(target=correr, daemon=True).start()
    return {"empezo": True, "como_va": "el valor `foto` de plugin_panel: estado (sacando, lista, sumada, error), archivo y tema"}


def tema_de_ahora(pedido: str) -> dict:
    """El tema que se está dando (o el último que se dio), para que la foto quede donde se la busca."""
    r = plugin.llamar("oficio", {"accion": "ver"})
    r = r if isinstance(r, dict) else {}
    momentos = (r.get("vista") or r).get("momentos") or []
    if pedido:
        return next((m for m in momentos if pedido in (m.get("clave"), m.get("id"), m.get("titulo"))), {})
    dados = [m for m in momentos if m.get("estado") == "hecho"]
    return next((m for m in momentos if m.get("estado") == "actual"), dados[-1] if dados else {})


COMUNES = {"camara": {"type": "string", "description": "la cámara que mira el pizarrón; se recuerda"},
           "esquinas": {"type": "array", "description": "las cuatro esquinas del pizarrón en la imagen, de 0 a 1, desde arriba a la izquierda como el reloj; se recuerdan"},
           "modo": {"type": "string", "enum": list(limpiar.MODOS), "description": "claro: luz pareja; papel: fondo blanco, para imprimir; original"}}


@plugin.control("sacar", "Saca la foto del pizarrón (unos 5 segundos: borra a quien pase por delante) y la deja para mirar. No la publica.", COMUNES)
def sacar(args):
    def hacer():
        mostrar(estado="sacando", error="", archivo="", sumada="", detalle="")
        a = guardar(args)
        if not a["camara"]:
            raise Falta("camara")
        tomas = []
        for n in range(TOMAS):
            if n:
                time.sleep(CADA)
            try:
                tomas.append(toma(a["camara"]))
            except (RuntimeError, Falta) as e:  # una que falla no arruina la foto
                plugin.log(repr(e))
        tomas = [t for t in tomas if t.shape == tomas[-1].shape]
        if not tomas:
            raise Falta("imagen")
        crudo = FOTOS / f"toma-{time.time_ns() // 1_000_000}.jpg"
        escribir(limpiar.sin_gente(tomas), crudo)
        archivo = rehacer(crudo, a)
        mostrar(estado="lista", archivo=str(archivo), cruda=str(crudo))
        ordenar()

    return trabajar(hacer)


@plugin.control("ajustar", "Vuelve a hacer la última foto con otras esquinas u otro modo, sin sacarla de nuevo.", {k: COMUNES[k] for k in ("esquinas", "modo")})
def ajustar(args):
    def hacer():
        a = guardar(args)
        crudo = Path(_foto.get("cruda") or "")
        if not crudo.is_file():
            raise Falta("foto")
        mostrar(estado="lista", error="", sumada="", archivo=str(rehacer(crudo, a)))

    return trabajar(hacer)


@plugin.control("sumar", "Suma la última foto a los materiales de la clase, en el tema que se está dando. La página la muestra: antes, que el docente la mire.",
                {"titulo": {"type": "string"}, "tema": {"type": "string", "description": "el título o el id del tema; si no, el que se está dando"},
                 "publico": {"type": "boolean", "description": "si se ve en la página (de fábrica, sí)"}})
def sumar(args):
    def hacer():
        archivo = _foto.get("archivo")
        if not archivo or not Path(archivo).is_file():
            raise Falta("foto")
        tema = tema_de_ahora(str(args.get("tema") or ""))
        base = str(args.get("titulo") or "Pizarrón")
        titulo = f"{base}: {tema['titulo']}" if tema.get("titulo") else base
        datos = {"archivo": archivo, "titulo": titulo, "publico": args.get("publico") is not False}
        if tema.get("clave"):
            datos["secciones"] = [tema["clave"]]
        plugin.llamar("documento_agregar", datos, timeout=60)
        mostrar(estado="sumada", error="", sumada=titulo, tema=tema.get("titulo") or "")

    return trabajar(hacer)


@plugin.al_iniciar
def empezar():
    plugin.mostrar("ajustes", ajustes())
    plugin.mostrar("foto", {"estado": ""})


plugin.correr()

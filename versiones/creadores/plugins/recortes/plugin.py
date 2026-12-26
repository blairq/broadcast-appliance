"""Recortes verticales: un video 9:16 de cada momento marcado, sacado de lo que se grabó acá.

La ventana le pide los momentos (``recortar``) y mira cómo va en ``plugin.mostrar``. De cada pedido vale el ``id``:
qué pedazo es, y si alguien lo tiene que mirar antes, lo dice el programa, que sabe cuándo se tapó algo. Corta de a uno, con
la prioridad más baja que da el sistema: puede haber otro programa al aire.
"""
import os
import subprocess
import threading
from pathlib import Path

import ba_plugin as ba
from ba_plugin import herramientas

import cortes

plugin = ba.Plugin()
_trabajando = threading.Lock()

# El primero que ande en esta computadora. Los de placa van después: con el programa abierto ya los usa él.
CODIFICADORES = [
    ["libx264", "-preset", "veryfast", "-crf", "20"],
    ["libopenh264", "-b:v", "8M"],
    ["h264_videotoolbox", "-b:v", "8M"],
    ["h264_mf", "-b:v", "8M"],
    ["h264_nvenc", "-b:v", "8M"],
]
_codificador: list[str] = []
# Windows no tiene os.nice (abajo): la prioridad se pide al lanzar cada ffmpeg.
SIN_APURO = {"creationflags": subprocess.BELOW_NORMAL_PRIORITY_CLASS} if os.name == "nt" else {}


def codificador() -> list[str]:
    if not _codificador:
        for c in CODIFICADORES:
            r = herramientas.correr("ffmpeg", "-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i", "color=s=1080x1920:d=0.2",
                                    "-c:v", *c, "-f", "null", "-", tope=30)
            if r.returncode == 0:
                _codificador.extend(c)
                break
        else:
            raise RuntimeError("no hay con qué hacer un MP4 en esta computadora")
    return _codificador


class NoSalio(RuntimeError):
    """Por qué no salió uno: el motivo es una palabra fija, que la ventana dice en el idioma de quien la usa."""

    def __init__(self, motivo: str, texto: str):
        super().__init__(texto)
        self.motivo = motivo


def mostrar(estado: str, hechos: int, total: int, fallo: dict | None = None, carpeta: str = "") -> None:
    fallo = fallo or {}
    plugin.mostrar("estado", estado)  # cortando | listo | error
    plugin.mostrar("hechos", hechos)
    plugin.mostrar("total", total)
    plugin.mostrar("motivo", fallo.get("motivo", ""))  # sin_archivo | sin_grabar | revisar | ajeno | ffmpeg
    plugin.mostrar("cual", fallo.get("titulo", ""))
    plugin.mostrar("error", f"{fallo.get('titulo', '')}: {fallo['por']}".lstrip(": ") if fallo else "")
    plugin.mostrar("carpeta", carpeta)


def camara_de(m: dict):
    """Dónde estaba la cara: lo que guardó el momento al marcarlo (vacío = en ningún rincón) o, si no se sabe,
    el lugar que trae la plantilla para esa escena."""
    if isinstance(m.get("camara"), list):
        return m["camara"] if len(m["camara"]) == 4 else None
    return (plugin.config.get("camara_en_escena") or {}).get(str(m.get("escena") or ""))


_duran: dict[tuple, tuple[float, bool, bool]] = {}  # (archivo, cuánto pesa) → cuánto dura, si tiene sonido y si quedó cortado


def leer_hasta_el_final(archivo: Path) -> float:
    """Cuánto dura un archivo que no lo dice (se cortó la luz o se colgó el programa y no se cerró): hasta el
    último cuadro que se puede leer, sin decodificar nada."""
    r = herramientas.correr("ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "packet=pts_time,duration_time",
                            "-of", "csv=p=0", str(archivo), tope=600)
    fin = 0.0
    for linea in r.stdout.splitlines():
        try:
            pts, *dura = (x for x in linea.strip().split(",") if x and x != "N/A")
            fin = max(fin, float(pts) + (float(dura[0]) if dura else 0))
        except ValueError:
            continue
    return fin


def medir(archivo: Path) -> tuple[float, bool, bool]:
    clave = (str(archivo), archivo.stat().st_size)
    if clave not in _duran:
        try:
            d = herramientas.probar(str(archivo))
        except RuntimeError:  # sin el principio escrito: se cortó apenas empezó
            _duran[clave] = (0.0, True, True)
            return _duran[clave]
        dura, cortado = float(d["format"].get("duration") or 0), False
        if dura <= 0:
            dura, cortado = leer_hasta_el_final(archivo), True
        _duran[clave] = (dura, any(s.get("codec_type") == "audio" for s in d["streams"]), cortado)
    return _duran[clave]


def donde_esta(m: dict, antes: float = 0, despues: float = 0) -> tuple[Path, list[Path], list[tuple[int, float, float]], bool]:
    """La grabación de un momento, sus tramos, los pedazos que lo cubren y si todos tienen sonido."""
    origen, seg = Path(str(m.get("archivo") or "")), float(m.get("desdeSeg", -1))
    if seg < 0:
        raise NoSalio("sin_grabar", "ese momento no quedó grabado")
    lista = cortes.tramos(origen) if origen.name else []
    if not lista:
        raise NoSalio("sin_archivo", "no está la grabación")
    medidas = [medir(f) for f in lista]
    partes = cortes.tramo_de([d for d, _, _ in medidas], seg - antes, seg + float(m.get("dura") or 33) + despues)
    if not partes:
        if any(c for _, _, c in medidas):
            raise NoSalio("cortada", "la grabación quedó cortada y ese pedazo no se puede leer")
        raise NoSalio("sin_grabar", "ese momento no quedó grabado")
    return origen, lista, partes, all(a for d, a, _ in medidas if d > 0)


_SIN_LEER = object()


def del_programa() -> dict | None:
    """Lo que el programa sabe de los momentos y de lo tapado (``vista.privado`` del oficio), o None."""
    try:
        r = plugin.llamar("oficio", {"accion": "ver"}, timeout=15)
    except Exception as e:  # sin programa no se puede comprobar: no se corta nada dudoso
        plugin.log("no se pudo leer el programa:", e)
        return None
    v = r.get("vista") if isinstance(r, dict) else None
    p = v.get("privado") if isinstance(v, dict) else None
    return p if isinstance(p, dict) else None


def el_del_programa(pedido: dict, programa: dict | None) -> dict:
    """El momento como lo tiene el programa ahora, por su `id`: los datos no los dicta quien pide."""
    if programa is None:
        raise NoSalio("revisar", cortes.falta_mirarlo(pedido, None))
    de = str(pedido.get("id") or "")
    m = next((k for k in programa.get("momentos") or [] if isinstance(k, dict) and de and str(k.get("id")) == de), None)
    if m is None:
        raise NoSalio("ajeno", "no está entre los momentos del programa: sumalo con `oficio` (`marcar`, con `desdeSeg`) y pedilo por su `id`")
    return m


def cortar_uno(pedido: dict, entero: bool = False, programa=_SIN_LEER) -> Path:
    """Un video de ese momento: el recorte vertical o, con `entero`, la imagen completa tal como salió. El que
    ya estaba cortado igual no se corta de nuevo; si solo cambió el nombre, se renombra. Los segundos y lo que
    se tapó son los que dice el programa (`programa`), no los del pedido."""
    if programa is _SIN_LEER:
        programa = del_programa()
    m = el_del_programa(pedido, programa)
    if por := cortes.falta_mirarlo(m, programa):
        raise NoSalio("revisar", por)
    origen, lista, partes, con_audio = donde_esta(m)
    seg, dura = float(m["desdeSeg"]), float(m.get("dura") or 33)
    camara = cortes.ENTERO if entero else camara_de(m)
    carpeta = origen.parent / "Recortes" / cortes.carpeta_de(origen) / ("Menciones" if entero else "")
    salida = carpeta / (cortes.nombre_de(seg, str(m.get("titulo") or "")) + ".mp4")
    clave, forma = str(m.get("ms") or f"{seg}"), [seg, dura, camara]
    if cortes.ya_estaba(carpeta, clave, forma, salida):
        return salida
    carpeta.mkdir(parents=True, exist_ok=True)
    parcial = salida.with_suffix(".parcial.mp4")
    r = herramientas.correr("ffmpeg", *cortes.orden(lista, partes, camara, codificador(), parcial, con_audio), tope=900, **SIN_APURO)
    if r.returncode != 0:
        parcial.unlink(missing_ok=True)
        raise RuntimeError((r.stderr.strip().splitlines() or ["ffmpeg falló"])[-1][:200])
    os.replace(parcial, salida)  # nunca queda uno a medias con el nombre bueno
    cortes.anotar(carpeta, clave, forma, salida)
    return salida


def cortar(momentos: list[dict]) -> dict:
    """Corta todos y devuelve {carpeta, hechos: [archivo], fallaron: [{titulo, motivo, por}], apartados}."""
    hechos, fallaron, carpeta, rutas = [], [], "", {}
    mostrar("cortando", 0, len(momentos))
    programa = del_programa()
    suyos = {str(k.get("id")): k for k in (programa or {}).get("momentos") or [] if isinstance(k, dict)}
    momentos = [suyos.get(str(m.get("id") or ""), m) for m in momentos]
    for n, m in enumerate(momentos, 1):
        titulo = str(m.get("titulo") or "")
        try:
            salida = cortar_uno(m, programa=programa)
            carpeta = str(salida.parent)
            hechos.append(str(salida))
            rutas[str(m["id"])] = str(salida)
        except Exception as e:  # uno que falla no frena a los demás
            plugin.log(f"recorte {n} «{titulo}»: {e}")
            fallaron.append({"titulo": titulo, "motivo": getattr(e, "motivo", "ffmpeg"), "por": str(e)})
        plugin.mostrar("rutas", dict(rutas))
        mostrar("cortando", len(hechos), len(momentos), carpeta=carpeta)
    apartados = apartar(momentos, programa)
    mostrar("listo" if hechos else "error", len(hechos), len(momentos), fallaron[0] if fallaron else None, carpeta)
    plugin.mostrar("apartados", len(apartados))
    return {"carpeta": carpeta, "hechos": hechos, "fallaron": fallaron, "apartados": apartados}


def apartar(momentos: list[dict], programa: dict | None) -> list[str]:
    """Lo cortado antes de un momento que ya no está, o que ahora pide «Revisar», sale de la carpeta que se
    sube y va a «Apartados». Sin saber qué dice el programa, no se mueve nada."""
    if programa is None:
        return []
    siguen = {str(k.get("ms")) for k in programa.get("momentos") or [] if isinstance(k, dict) and not cortes.falta_mirarlo(k, programa)}
    movidos = []
    for origen in {Path(str(m.get("archivo") or "")) for m in momentos if m.get("archivo")}:
        base = origen.parent / "Recortes" / cortes.carpeta_de(origen)
        for c in (base, base / "Menciones"):
            if c.is_dir():
                movidos += cortes.apartar(c, siguen)
    if movidos:
        plugin.log("apartados, ya no corresponden:", ", ".join(movidos))
    return movidos


def aparte(hacer, al_fallar) -> None:
    """Un corte por vez, sin hacer esperar a quien lo pidió."""
    if not _trabajando.acquire(blocking=False):
        raise RuntimeError("ya se está cortando")

    def ir():
        try:
            hacer()
        except Exception as e:
            plugin.log("al cortar:", e)
            al_fallar(e)
        finally:
            _trabajando.release()

    threading.Thread(target=ir, daemon=True).start()


EJEMPLO = {"id": "k1", "titulo": "El salto", "desdeSeg": 754, "dura": 33, "archivo": "/…/ba-…-00000.mkv", "escena": "Juego",
           "camara": [0.02, 0.71, 0.26, 0.26]}


@plugin.control("recortar", descripcion="Corta un video vertical de cada momento del programa, por su id. Vuelve enseguida: el avance está en el panel.",
                parametros={"momentos": [{"id": "k1"}], "idioma": "es"})
def recortar(args):
    momentos = [m for m in (args.get("momentos") or []) if isinstance(m, dict)]
    if not momentos:
        raise RuntimeError("no hay momentos para cortar")
    hablar(args.get("idioma"))
    aparte(lambda: cortar(momentos), lambda e: mostrar("error", 0, len(momentos), {"motivo": "ffmpeg", "por": str(e)}))
    return {"empezo": len(momentos)}


@plugin.control("mencion", descripcion="Un video apaisado de la mención entera, tal como salió, para mandárselo a la marca.",
                parametros={"momento": {"id": "k1"}})
def mencion(args):
    m = args.get("momento")
    if not isinstance(m, dict):
        raise RuntimeError("falta el momento")
    de = str(m.get("id") or "")

    def hacer():
        plugin.mostrar("mencion", {"id": de, "estado": "cortando"})
        plugin.mostrar("mencion", {"id": de, "estado": "listo", "ruta": str(cortar_uno(m, entero=True))})

    aparte(hacer, lambda e: plugin.mostrar("mencion", {"id": de, "estado": "error", "motivo": getattr(e, "motivo", "ffmpeg")}))
    return {"empezo": 1}


@plugin.control("ubicar", descripcion="En qué archivos y segundos está un momento, para mirarlo antes de cortarlo.",
                parametros={"momento": EJEMPLO})
def ubicar(args):
    m = args.get("momento")
    if not isinstance(m, dict):
        raise RuntimeError("falta el momento")
    try:
        _, lista, partes, _ = donde_esta(m)
    except NoSalio as e:
        return {"id": m.get("id"), "motivo": e.motivo, "partes": []}
    return {"id": m.get("id"), "motivo": "", "partes": [{"archivo": str(lista[i]), "desde": a, "hasta": b} for i, a, b in partes]}


# El panel de «Complementos». La ventana dice en qué idioma está; se guarda para la próxima.
TEXTOS = {
    "es": ("Recortes verticales", "Cómo va", "Hechos", "De", "Quedan en", "Si algo falló"),
    "en": ("Vertical clips", "Progress", "Done", "Out of", "Saved in", "If something failed"),
}
_guardado = plugin.datos / "idioma.txt"


def hablar(idioma) -> None:
    cual = str(idioma or "")[:2].lower()
    if cual not in TEXTOS or cual == _habla[0]:
        return
    _habla[0] = cual
    try:
        _guardado.write_text(cual, encoding="utf-8")
    except OSError:
        pass  # la próxima vez se lo dicen de nuevo
    pintar()


def pintar() -> None:
    titulo, *t = TEXTOS[_habla[0]]
    plugin.panel([ba.seccion(titulo)] + [ba.indicador(c, x) for c, x in zip(("estado", "hechos", "total", "carpeta", "error"), t)])


@plugin.control("idioma", descripcion="El idioma del panel: es o en.", parametros={"idioma": "es"})
def idioma(args):
    hablar(args.get("idioma"))
    return {"idioma": _habla[0]}


_habla = [_guardado.read_text(encoding="utf-8").strip() if _guardado.is_file() else "es"]
if _habla[0] not in TEXTOS:
    _habla[0] = "es"
pintar()

if __name__ == "__main__":
    try:
        os.nice(15)
    except (AttributeError, OSError):
        pass  # Windows no lo tiene
    plugin.estado("esperando momentos")
    plugin.correr()

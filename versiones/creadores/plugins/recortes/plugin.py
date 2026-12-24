"""Recortes verticales: un video 9:16 de cada momento marcado, sacado de lo que se grabó acá.

La ventana le pasa los momentos (``recortar``) y mira cómo va en ``plugin.mostrar``. Corta de a uno, con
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
    plugin.mostrar("motivo", fallo.get("motivo", ""))  # sin_archivo | sin_grabar | ffmpeg
    plugin.mostrar("cual", fallo.get("titulo", ""))
    plugin.mostrar("error", f"{fallo.get('titulo', '')}: {fallo['por']}".lstrip(": ") if fallo else "")
    plugin.mostrar("carpeta", carpeta)


def camara_de(m: dict):
    """Dónde estaba la cara: lo que guardó el momento al marcarlo (vacío = en ningún rincón) o, si no se sabe,
    el lugar que trae la plantilla para esa escena."""
    if isinstance(m.get("camara"), list):
        return m["camara"] if len(m["camara"]) == 4 else None
    return (plugin.config.get("camara_en_escena") or {}).get(str(m.get("escena") or ""))


def cortar(momentos: list[dict]) -> dict:
    """Corta todos y devuelve {carpeta, hechos: [archivo], fallaron: [{titulo, motivo, por}]}. El que ya
    estaba cortado igual no se corta de nuevo; si solo cambió el nombre, se renombra."""
    hechos, fallaron, carpeta, medidos = [], [], None, {}
    mostrar("cortando", 0, len(momentos))
    for n, m in enumerate(momentos, 1):
        titulo = str(m.get("titulo") or "")
        try:
            origen = Path(str(m.get("archivo") or ""))
            seg = float(m.get("desdeSeg", -1))
            if seg < 0:
                raise NoSalio("sin_grabar", "ese momento no quedó grabado")
            lista = cortes.tramos(origen) if origen.name else []
            if not lista:
                raise NoSalio("sin_archivo", "no está la grabación")
            carpeta = origen.parent / "Recortes" / cortes.carpeta_de(origen)
            dura, camara = float(m.get("dura") or 33), camara_de(m)
            salida = carpeta / (cortes.nombre_de(seg, titulo) + ".mp4")
            clave, forma = str(m.get("ms") or f"{seg}"), [seg, dura, camara]
            if not cortes.ya_estaba(carpeta, clave, forma, salida):
                tramos = tuple(lista)
                if tramos not in medidos:
                    datos = [herramientas.probar(str(f)) for f in lista]
                    medidos[tramos] = ([float(d["format"].get("duration") or 0) for d in datos],
                                       all(any(s.get("codec_type") == "audio" for s in d["streams"]) for d in datos))
                duran, con_audio = medidos[tramos]
                partes = cortes.tramo_de(duran, seg, seg + dura)
                if not partes:
                    raise NoSalio("sin_grabar", "ese momento no quedó grabado")
                carpeta.mkdir(parents=True, exist_ok=True)
                parcial = salida.with_suffix(".parcial.mp4")
                r = herramientas.correr("ffmpeg", *cortes.orden(lista, partes, camara, codificador(), parcial, con_audio), tope=900, **SIN_APURO)
                if r.returncode != 0:
                    parcial.unlink(missing_ok=True)
                    raise RuntimeError((r.stderr.strip().splitlines() or ["ffmpeg falló"])[-1][:200])
                os.replace(parcial, salida)  # nunca queda uno a medias con el nombre bueno
                cortes.anotar(carpeta, clave, forma, salida)
            hechos.append(str(salida))
        except Exception as e:  # uno que falla no frena a los demás
            plugin.log(f"recorte {n} «{titulo}»: {e}")
            fallaron.append({"titulo": titulo, "motivo": getattr(e, "motivo", "ffmpeg"), "por": str(e)})
        mostrar("cortando", len(hechos), len(momentos), carpeta=str(carpeta or ""))
    mostrar("listo" if hechos else "error", len(hechos), len(momentos), fallaron[0] if fallaron else None, str(carpeta or ""))
    return {"carpeta": str(carpeta or ""), "hechos": hechos, "fallaron": fallaron}


@plugin.control("recortar", descripcion="Corta un video vertical de cada momento. Vuelve enseguida: el avance está en el panel.",
                parametros={"momentos": [{"titulo": "El salto", "desdeSeg": 754, "dura": 33, "archivo": "/…/ba-…-00000.mkv", "escena": "Juego",
                                             "camara": [0.02, 0.71, 0.26, 0.26]}]})
def recortar(args):
    momentos = [m for m in (args.get("momentos") or []) if isinstance(m, dict)]
    if not momentos:
        raise RuntimeError("no hay momentos para cortar")
    if not _trabajando.acquire(blocking=False):
        raise RuntimeError("ya se están cortando")

    def ir():
        try:
            cortar(momentos)
        except Exception as e:
            plugin.log("recortar:", e)
            mostrar("error", 0, len(momentos), {"motivo": "ffmpeg", "por": str(e)})
        finally:
            _trabajando.release()

    threading.Thread(target=ir, daemon=True).start()
    return {"empezo": len(momentos)}


plugin.panel([
    ba.seccion("Recortes verticales"),
    ba.indicador("estado", "Cómo va"),
    ba.indicador("hechos", "Hechos"),
    ba.indicador("total", "De"),
    ba.indicador("carpeta", "Quedan en"),
    ba.indicador("error", "Si algo falló"),
])

if __name__ == "__main__":
    try:
        os.nice(15)
    except (AttributeError, OSError):
        pass  # Windows no lo tiene
    plugin.estado("esperando momentos")
    plugin.correr()

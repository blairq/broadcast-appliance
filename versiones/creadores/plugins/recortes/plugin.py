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


def mostrar(estado: str, hechos: int, total: int, error: str = "", carpeta: str = "") -> None:
    plugin.mostrar("estado", estado)  # cortando | listo | error
    plugin.mostrar("hechos", hechos)
    plugin.mostrar("total", total)
    plugin.mostrar("error", error)
    plugin.mostrar("carpeta", carpeta)


def cortar(momentos: list[dict]) -> dict:
    """Corta todos y devuelve {carpeta, hechos: [archivo], fallaron: [{titulo, por}]}."""
    camaras = plugin.config.get("camara_en_escena") or {}
    hechos, fallaron, carpeta, medidos = [], [], None, {}
    mostrar("cortando", 0, len(momentos))
    for n, m in enumerate(momentos, 1):
        titulo = str(m.get("titulo") or "")
        try:
            origen = Path(str(m.get("archivo") or ""))
            lista = cortes.tramos(origen) if origen.name else []
            if not lista:
                raise RuntimeError("no está la grabación")
            clave = tuple(lista)
            if clave not in medidos:
                datos = [herramientas.probar(str(f)) for f in lista]
                medidos[clave] = ([float(d["format"].get("duration") or 0) for d in datos],
                                  all(any(s.get("codec_type") == "audio" for s in d["streams"]) for d in datos))
            duran, con_audio = medidos[clave]
            seg = float(m.get("desdeSeg", -1))
            partes = cortes.tramo_de(duran, seg, seg + float(m.get("dura") or 33)) if seg >= 0 else []
            if not partes:
                raise RuntimeError("ese momento no quedó grabado")
            carpeta = origen.parent / "Recortes" / cortes.carpeta_de(origen)
            carpeta.mkdir(parents=True, exist_ok=True)
            salida = carpeta / (cortes.nombre_de(n, titulo) + ".mp4")
            parcial = salida.with_suffix(".parcial.mp4")
            r = herramientas.correr("ffmpeg", *cortes.orden(lista, partes, camaras.get(str(m.get("escena") or "")),
                                                            codificador(), parcial, con_audio), tope=900, **SIN_APURO)
            if r.returncode != 0:
                parcial.unlink(missing_ok=True)
                raise RuntimeError((r.stderr.strip().splitlines() or ["ffmpeg falló"])[-1][:200])
            os.replace(parcial, salida)  # nunca queda uno a medias con el nombre bueno
            hechos.append(str(salida))
        except Exception as e:  # uno que falla no frena a los demás
            plugin.log(f"recorte {n} «{titulo}»: {e}")
            fallaron.append({"titulo": titulo, "por": str(e)})
        mostrar("cortando", len(hechos), len(momentos), carpeta=str(carpeta or ""))
    mostrar("listo" if hechos else "error", len(hechos), len(momentos), fallaron[0]["por"] if fallaron else "", str(carpeta or ""))
    return {"carpeta": str(carpeta or ""), "hechos": hechos, "fallaron": fallaron}


@plugin.control("recortar", descripcion="Corta un video vertical de cada momento. Vuelve enseguida: el avance está en el panel.",
                parametros={"momentos": [{"titulo": "El salto", "desdeSeg": 754, "dura": 33, "archivo": "/…/ba-…-00000.mkv", "escena": "Juego"}]})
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
            mostrar("error", 0, len(momentos), str(e))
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

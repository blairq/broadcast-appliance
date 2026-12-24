"""Fotos de egresados: los mejores cuadros de la grabación, uno a uno, con el nombre de cada persona.

La lista del acto (herramienta ``oficio``) sabe en qué minuto de la grabación se nombró a cada uno. De ahí
salen los tramos: desde que se lo nombra hasta un poco antes de quien sigue. En cada tramo se miran dos
cuadros por segundo, chicos y en gris, y se eligen los más nítidos y menos movidos, separados entre sí. Solo
esos se sacan en tamaño completo. Todo pasa en esta computadora, sin reconocer caras.

No molesta al aire: no arranca mientras se graba, y usa un solo proceso de ffmpeg por vez.
"""

import pathlib
import re
import subprocess
import threading

import numpy as np

import ba_plugin as ba
from ba_plugin import herramientas

plugin = ba.Plugin()

POR_SEGUNDO = 2
CHICO = (180, 320)  # alto, ancho de los cuadros que se miran
SEPARADAS = 3  # segundos entre una foto y otra de la misma persona
# Lo que la ventana traduce (qml/interfaces/trabajo/VideosNombres.qml); lo demás es el error tal cual.
RAPIDO, NEGRO, GRABANDO = "rapido", "oscuro", "grabando"
OSCURO = 28  # brillo medio (0 a 255) por debajo del cual no sirve

_uno = threading.Lock()
_parar = threading.Event()
_grabando = {"si": False}

plugin.panel([
    ba.numero("cuantas", "Fotos por persona", minimo=1, maximo=3, defecto=3),
    ba.boton("sacar", "Sacar las fotos", al_tocar=lambda: empezar({})),
    ba.boton("cancelar", "Cancelar", al_tocar=_parar.set),
    ba.indicador("fase", "Estado"),
    ba.indicador("hechas", "Personas listas"),
    ba.indicador("total", "Personas"),
    ba.indicador("carpeta", "Carpeta"),
    ba.indicador("quien", "Sin foto"),
    ba.indicador("problema", "Por qué"),
])


def nombre_de_archivo(s):
    s = re.sub(r'[<>:"/\\|?*\x00-\x1f]', " ", str(s))
    return re.sub(r"\s+", " ", s).strip(" .")[:90] or "sin nombre"


def tramos(cortes):
    """[(corte, desde, hasta)] de quienes tienen permiso, sin el momento de los vecinos."""
    salida = []
    for i, c in enumerate(cortes):
        if c.get("imagen") == "no" or not c.get("archivo"):
            continue
        antes = cortes[i - 1] if i else {}
        sigue = cortes[i + 1] if i + 1 < len(cortes) else {}
        # Quien pasó antes todavía está bajando, y quien sigue ya se acerca. Si no tienen permiso, más margen.
        desde = c.get("nombrado", c["desde"]) + (6 if antes.get("imagen") == "no" else 2)
        hasta = c["hasta"] - (6 if sigue.get("imagen") == "no" else 2)
        salida.append((c, desde, hasta))
    return salida


def mirar(archivo, desde, hasta):
    """Los cuadros del tramo, chicos y en gris: (cuántos, alto, ancho)."""
    alto, ancho = CHICO
    r = subprocess.run(
        [herramientas.ruta("ffmpeg"), "-v", "error", "-nostdin", "-threads", "1", "-ss", str(desde), "-t", str(hasta - desde),
         "-i", archivo, "-an", "-vf", f"fps={POR_SEGUNDO},scale={ancho}:{alto},format=gray", "-f", "rawvideo", "-"],
        capture_output=True, timeout=300)
    n = len(r.stdout) // (alto * ancho)
    if n == 0:
        raise RuntimeError(r.stderr.decode(errors="replace").strip()[-300:] or "no se pudo leer la grabación")
    return np.frombuffer(r.stdout[:n * alto * ancho], np.uint8).reshape(n, alto, ancho)


def puntajes(cuadros):
    """Más alto = más nítido y quieto; 0 = oscuro."""
    c = cuadros.astype(np.int16)
    bordes = 4 * c[:, 1:-1, 1:-1] - c[:, :-2, 1:-1] - c[:, 2:, 1:-1] - c[:, 1:-1, :-2] - c[:, 1:-1, 2:]
    nitidez = bordes.astype(np.float32).var(axis=(1, 2))
    salto = np.abs(np.diff(c, axis=0)).mean(axis=(1, 2)) if len(c) > 1 else np.zeros(0)
    # Un cuadro pegado a un cambio de cámara o a una sacudida queda abajo.
    movido = np.maximum(np.concatenate([[0], salto]), np.concatenate([salto, [0]]))
    return np.where(c.mean(axis=(1, 2)) < OSCURO, 0, nitidez / (1 + movido / 6))


def elegir(p, cuantas):
    """Los índices de los mejores, separados entre sí."""
    elegidos = []
    for i in np.argsort(-p):
        if p[i] <= 0 or len(elegidos) == cuantas:
            break
        if all(abs(int(i) - j) >= SEPARADAS * POR_SEGUNDO for j in elegidos):
            elegidos.append(int(i))
    return elegidos


def sacar_una(corte, desde, hasta, carpeta, cuantas):
    base = nombre_de_archivo(" - ".join(x for x in (corte.get("grupo"), corte["nombre"]) if x))
    quedan = []
    archivo, desde, hasta = herramientas.en_tramo(corte["archivo"], desde, hasta)
    for k, i in enumerate(elegir(puntajes(mirar(archivo, desde, hasta)), cuantas), 1):
        salida = carpeta / f"{base} {k}.jpg"
        r = herramientas.correr("ffmpeg", "-v", "error", "-nostdin", "-y", "-ss", f"{desde + i / POR_SEGUNDO:.2f}", "-i",
                                archivo, "-map_metadata", "-1", "-frames:v", "1", "-q:v", "2", str(salida), tope=120)
        if r.returncode or not salida.is_file():
            raise RuntimeError(r.stderr.strip()[-300:] or "no se pudo guardar la foto")
        quedan.append(str(salida))
    return quedan


def trabajar(cortes, nombre_carpeta, cuantas):
    lista, hechas, fallas = tramos(cortes), 0, 0
    plugin.mostrar("total", len(lista))
    plugin.mostrar("hechas", 0)
    plugin.mostrar("problema", "")
    plugin.mostrar("fase", "sacando")
    for corte, desde, hasta in lista:
        if _parar.is_set():
            break
        try:
            if hasta - desde < 1:
                raise RuntimeError(RAPIDO)
            carpeta = pathlib.Path(corte["archivo"]).parent / nombre_de_archivo(nombre_carpeta)
            carpeta.mkdir(exist_ok=True)
            plugin.mostrar("carpeta", str(carpeta))
            if not sacar_una(corte, desde, hasta, carpeta, cuantas):
                raise RuntimeError(NEGRO)
            hechas += 1
            plugin.mostrar("hechas", hechas)
        except (OSError, RuntimeError, subprocess.SubprocessError) as e:
            fallas += 1
            plugin.log(f"{corte['nombre']}: {e}")
            plugin.mostrar("quien", corte["nombre"])
            plugin.mostrar("problema", str(e))
    plugin.mostrar("fase", "cancelado" if _parar.is_set() else "listo")
    plugin.evento("listo", {"hechas": hechas, "fallas": fallas, "total": len(lista)})


@plugin.escuchar("salida/grabacion")
def al_grabar(datos, de):
    _grabando["si"] = bool((datos or {}).get("activo"))


def empezar(args):
    if _grabando["si"]:
        plugin.mostrar("problema", GRABANDO)
        return {"error": "se está grabando"}
    if not _uno.acquire(blocking=False):
        return {"error": "ya se están sacando"}
    try:
        cortes = args.get("cortes")
        if cortes is None:
            cortes = ((plugin.llamar("oficio", {"accion": "ver"}).get("vista") or {}).get("privado") or {}).get("cortes")
        if not cortes:
            plugin.mostrar("fase", "nada")
            _uno.release()
            return {"error": "no hay nadie nombrado mientras se grababa"}
        cuantas = max(1, min(3, int(args.get("cuantas") or plugin.valores.get("cuantas") or 3)))
    except Exception:
        _uno.release()
        raise
    _parar.clear()

    def correr():
        try:
            trabajar(cortes, args.get("carpeta") or "Fotos de egresados", cuantas)
        finally:
            _uno.release()

    threading.Thread(target=correr, name="fotos", daemon=True).start()
    return {"ok": True, "personas": len(tramos(cortes))}


@plugin.control("sacar", "Saca las fotos de cada egresado de la grabación, cuando ya se dejó de grabar. "
                "El avance se ve en el panel.", {"carpeta": "Fotos de egresados", "cuantas": 3})
def sacar(args):
    return empezar(args or {})


@plugin.control("cancelar", "Deja de sacar fotos. Las que ya están, quedan.")
def cancelar(args):
    _parar.set()
    return {"ok": True}


if __name__ == "__main__":
    plugin.correr()

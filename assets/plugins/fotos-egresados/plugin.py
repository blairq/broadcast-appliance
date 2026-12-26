"""Videos y fotos de egresados: al terminar el acto, una carpeta por persona con su video y sus mejores fotos.

La lista del acto (herramienta ``oficio``) sabe en qué minuto de la grabación se nombró a cada uno y ya calcula
los tramos (src/app/oficio/Nombres.cpp, «cortes»). El video se separa sin volver a codificar, en MP4, que es lo que
abre cualquier teléfono. Para las fotos se miran dos cuadros por segundo, chicos y en gris, y se eligen los más
nítidos y menos movidos, separados entre sí; una placa o un gráfico quieto no cuenta como foto. Todo pasa en esta
computadora, sin reconocer caras: por eso lo de quien pasó pegado a alguien sin permiso de imagen va aparte, a
«Para mirar», y lo mira una persona antes de mandarlo.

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
BORDE = 2  # segundos que se dejan a cada lado para las fotos
OSCURO = 28  # brillo medio (0 a 255) por debajo del cual no sirve
QUIETO = 3  # si ningún punto cambia más que esto, no es una cámara: es una placa
# Lo que la ventana traduce (qml/interfaces/trabajo/VideosNombres.qml).
RAPIDO, NEGRO, PLACA, GRABANDO, NO_ESTA, DISCO, OTRO = "rapido", "oscuro", "placa", "grabando", "no_esta", "disco", "otro"

_uno = threading.Lock()
_parar = threading.Event()
_grabando = {"si": False}

plugin.panel([
    ba.numero("cuantas", "Fotos por persona", minimo=1, maximo=3, defecto=3),
    ba.boton("sacar", "Separar los videos y las fotos", al_tocar=lambda: empezar({})),
    ba.boton("cancelar", "Cancelar", al_tocar=_parar.set),
    ba.indicador("fase", "Estado"),
    ba.indicador("hechas", "Personas listas"),
    ba.indicador("total", "Personas"),
    ba.indicador("carpeta", "Carpeta"),
    ba.indicador("quien", "Le falta algo"),
    ba.indicador("problema", "Por qué"),
])


class Falla(RuntimeError):
    """Un problema con nombre, de los que la ventana sabe explicar."""


def nombre_de_archivo(s):
    s = re.sub(r'[<>:"/\\|?*\x00-\x1f]', " ", str(s))
    s = re.sub(r"\s+", " ", s).strip(" .")
    if len(s) > 90:
        # El número de dos tocayos va al final («(n.º 3)»): si se corta, se corta antes, para que no compartan carpeta.
        fin = re.search(r" \([^()]{1,20}\)$", s)
        cola = fin.group(0) if fin else ""
        s = s[:90 - len(cola)].rstrip(" .") + cola
    return s or "sin nombre"


def nombre_de(corte):
    return nombre_de_archivo(corte.get("salida") or " - ".join(x for x in (corte.get("grupo"), corte["nombre"]) if x))


def a_separar(cortes, ids=None):
    """Los de quienes tienen permiso y quedaron grabados."""
    return [c for c in cortes if c.get("imagen") != "no" and c.get("archivo") and (not ids or c.get("id") in ids)]


def tramo_de_fotos(c):
    """(desde, hasta) sin el momento de los vecinos: quien pasó antes todavía está bajando, y quien sigue se acerca."""
    desde = c.get("nombrado", c["desde"]) + (c.get("margen", 6) if c.get("tras") else BORDE)
    return desde, c["hasta"] - (0 if c.get("ante") else BORDE)  # con alguien sin permiso después, ya viene corrido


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
    """Más alto = más nítido y quieto; 0 = oscuro, o una placa en lugar de una cámara."""
    c = cuadros.astype(np.int16)
    bordes = 4 * c[:, 1:-1, 1:-1] - c[:, :-2, 1:-1] - c[:, 2:, 1:-1] - c[:, 1:-1, :-2] - c[:, 1:-1, 2:]
    nitidez = bordes.astype(np.float32).var(axis=(1, 2))
    cambia = np.abs(np.diff(c, axis=0))
    salto = cambia.mean(axis=(1, 2))
    # Un cuadro pegado a un cambio de cámara o a una sacudida queda abajo.
    movido = np.maximum(np.concatenate([[0], salto]), np.concatenate([salto, [0]]))
    p = np.where(c.mean(axis=(1, 2)) < OSCURO, 0, nitidez / (1 + movido / 6))
    return np.where(placas(cambia.max(axis=(1, 2))), 0, p)


def placas(cambio):
    """Qué cuadros son iguales a los de al lado durante un segundo y medio o más: una placa, no una cámara."""
    igual = cambio <= QUIETO
    es = np.zeros(len(igual) + 1, bool)
    seguidos = 0
    for i, si in enumerate(igual):
        seguidos = seguidos + 1 if si else 0
        if seguidos >= 3:
            es[i + 1 - seguidos:i + 2] = True
    return es


def elegir(p, cuantas):
    """Los índices de los mejores, separados entre sí."""
    elegidos = []
    for i in np.argsort(-p):
        if p[i] <= 0 or len(elegidos) == cuantas:
            break
        if all(abs(int(i) - j) >= SEPARADAS * POR_SEGUNDO for j in elegidos):
            elegidos.append(int(i))
    return elegidos


def borrar_lo_de_antes(raices, base):
    """Lo que este mismo plugin había dejado de esa persona: si se corrigieron los segundos, ya no vale."""
    for raiz in raices:
        for f in [raiz / base / f"{base}.mp4", *(raiz / base / f"{base} {k}.jpg" for k in (1, 2, 3))]:
            f.unlink(missing_ok=True)
        if (raiz / base).is_dir() and not any((raiz / base).iterdir()):
            (raiz / base).rmdir()


def sacar_fotos(corte, carpeta, base, cuantas):
    desde, hasta = tramo_de_fotos(corte)
    if hasta - desde < 1:
        raise Falla(RAPIDO)
    cuadros = mirar(corte["archivo"], desde, hasta)
    p = puntajes(cuadros)
    elegidos = elegir(p, cuantas)
    if not elegidos:
        raise Falla(NEGRO if cuadros.mean() < OSCURO else PLACA)
    for k, i in enumerate(elegidos, 1):
        salida = carpeta / f"{base} {k}.jpg"
        r = herramientas.correr("ffmpeg", "-v", "error", "-nostdin", "-y", "-ss", f"{desde + i / POR_SEGUNDO:.2f}", "-i",
                                corte["archivo"], "-map_metadata", "-1", "-frames:v", "1", "-q:v", "2", str(salida), tope=120)
        if r.returncode or not salida.is_file():
            raise RuntimeError(r.stderr.strip()[-300:] or "no se pudo guardar la foto")
    return len(elegidos)


def comienzo(corte):
    """Dónde empieza el video. Sin volver a codificar se empieza en un cuadro clave: el de antes, salvo que ahí
    todavía esté alguien sin permiso de imagen; entonces, el siguiente."""
    if not corte.get("tras"):
        return corte["desde"]
    r = herramientas.correr("ffprobe", "-v", "error", "-select_streams", "v:0", "-read_intervals",
                            f"{corte['desde']}%{corte['hasta']}", "-show_entries", "packet=pts_time,flags", "-of", "csv=p=0",
                            corte["archivo"], tope=120)
    claves = [float(x[0]) for x in (linea.split(",") for linea in r.stdout.splitlines())
              if len(x) > 1 and "K" in x[1] and x[0] not in ("", "N/A")]
    despues = [k for k in claves if k >= corte["desde"]]
    if not despues or despues[0] > corte["hasta"] - 1:
        raise Falla(RAPIDO)
    return despues[0] + 0.01


def sacar_video(corte, salida):
    desde = comienzo(corte)
    if corte["hasta"] - desde < 1:
        raise Falla(RAPIDO)
    codec = next((s.get("codec_name") for s in herramientas.probar(corte["archivo"]).get("streams", [])
                  if s.get("codec_type") == "video"), "")
    parcial = salida.with_name(salida.stem + ".parcial.mp4")
    try:
        # Los teléfonos no abren cualquier sonido en un MP4: si copiarlo falla, se lo pasa a AAC.
        for sonido in ("copy", "aac"):
            r = herramientas.correr(
                "ffmpeg", "-v", "error", "-nostdin", "-y", "-ss", f"{desde:.2f}", "-t", f"{corte['hasta'] - desde:.2f}", "-i",
                corte["archivo"], "-map", "0:v:0", "-map", "0:a:0?", "-c:v", "copy", "-c:a", sonido,
                *(("-tag:v", "hvc1") if codec == "hevc" else ()), "-avoid_negative_ts", "make_zero", "-map_metadata", "-1",
                "-map_chapters", "-1", "-movflags", "+faststart", str(parcial), tope=900)
            if r.returncode == 0 and parcial.is_file() and parcial.stat().st_size > 0:
                parcial.replace(salida)
                return salida
        raise RuntimeError(r.stderr.strip()[-300:] or "no se pudo separar el video")
    finally:
        parcial.unlink(missing_ok=True)


def intentar(que, corte):
    """(lo que devolvió, por qué no)"""
    try:
        return que(), ""
    except Falla as e:
        return None, str(e)
    except OSError as e:
        plugin.log(f"{corte['nombre']}: {e}")
        return None, DISCO
    except (RuntimeError, subprocess.SubprocessError) as e:
        plugin.log(f"{corte['nombre']}: {e}")
        return None, OTRO


def en_su_tramo(corte):
    """El mismo corte con los segundos del archivo donde cayó: una grabación larga queda partida en varios."""
    archivo, desde, hasta = herramientas.en_tramo(corte["archivo"], corte["desde"], corte["hasta"])
    antes = corte["desde"] - desde if desde > 0 else corte["hasta"] - hasta  # lo que duran los anteriores
    otro = {**corte, "archivo": archivo, "desde": desde, "hasta": hasta}
    if "nombrado" in corte:
        otro["nombrado"] = corte["nombrado"] - antes
    return otro


def uno(corte, raiz, para_mirar, cuantas):
    """El video y las fotos de una persona, en su carpeta. Devuelve lo que se anota en la lista del acto."""
    base, mirar_antes = nombre_de(corte), bool(corte.get("vecino"))
    hecho = {"id": corte.get("id", ""), "desde": corte["desde"], "hasta": corte["hasta"], "video": "", "fotos": 0,
             "problema": "", "mirar": mirar_antes}
    try:
        corte = en_su_tramo(corte)
    except FileNotFoundError:
        return {**hecho, "problema": NO_ESTA}
    carpeta = (raiz / para_mirar if mirar_antes else raiz) / base

    def preparar():
        borrar_lo_de_antes((raiz, raiz / para_mirar), base)
        carpeta.mkdir(parents=True, exist_ok=True)
        return True

    listo, problema = intentar(preparar, corte)
    if not listo:
        return {**hecho, "problema": problema}
    video, sin_video = intentar(lambda: sacar_video(corte, carpeta / f"{base}.mp4"), corte)
    fotos, sin_fotos = intentar(lambda: sacar_fotos(corte, carpeta, base, cuantas), corte)
    if not any(carpeta.iterdir()):
        carpeta.rmdir()
    return {**hecho, "video": str(video or ""), "fotos": fotos or 0, "problema": sin_video or sin_fotos}


def anotar(hechos, carpeta):
    """En la lista del acto queda qué se separó: se ve también después de cerrar el programa."""
    try:
        plugin.llamar("oficio", {"accion": "separado", "datos": {"lista": hechos, "carpeta": carpeta, "sinDeshacer": True}})
    except RuntimeError as e:
        plugin.log(f"no se pudo anotar: {e}")


def trabajar(cortes, nombre_carpeta="Egresados", cuantas=3, para_mirar="Para mirar", ids=None):
    lista, hechas, sin_video, sin_foto, por_anotar = a_separar(cortes, ids), 0, [], [], []
    for clave, valor in (("total", len(lista)), ("hechas", 0), ("quien", ""), ("problema", ""), ("fase", "sacando")):
        plugin.mostrar(clave, valor)
    donde = ""
    for corte in lista:
        if _parar.is_set():
            break
        raiz = pathlib.Path(corte["archivo"]).parent / nombre_de_archivo(nombre_carpeta)
        donde = str(raiz)
        plugin.mostrar("carpeta", donde)
        hecho = uno(corte, raiz, nombre_de_archivo(para_mirar), cuantas)
        por_anotar.append(hecho)
        if not hecho["video"]:
            sin_video.append(corte["nombre"])
        if not hecho["fotos"]:
            sin_foto.append(corte["nombre"])
        if hecho["problema"]:
            plugin.mostrar("quien", corte["nombre"])
            plugin.mostrar("problema", hecho["problema"])
        else:
            hechas += 1
            plugin.mostrar("hechas", hechas)
        if len(por_anotar) == 5:
            anotar(por_anotar, donde)
            por_anotar = []
    if por_anotar:
        anotar(por_anotar, donde)
    plugin.mostrar("fase", "cancelado" if _parar.is_set() else "listo")
    plugin.evento("listo", {"hechas": hechas, "total": len(lista), "carpeta": donde, "sin_video": sin_video,
                            "sin_foto": sin_foto})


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
            trabajar(cortes, args.get("carpeta") or "Egresados", cuantas, args.get("mirar") or "Para mirar", args.get("ids"))
        finally:
            _uno.release()

    threading.Thread(target=correr, name="egresados", daemon=True).start()
    return {"ok": True, "personas": len(a_separar(cortes, args.get("ids")))}


@plugin.control("sacar", "Con la grabación cerrada, deja una carpeta por egresado con su video en MP4 y sus fotos. El avance se ve "
                "en el panel. Al terminar, `cortes` de la herramienta `oficio` dice por persona qué quedó (`hecho`), y el "
                "evento `listo` trae `sin_video` y `sin_foto`. `ids`: solo esas personas.",
                {"carpeta": "Egresados", "cuantas": 3, "ids": []})
def sacar(args):
    return empezar(args or {})


def borrar(args):
    """La carpeta de quien retiró el permiso después de separar: su video y sus fotos, en «Egresados» o en «Para mirar»."""
    ids = set((args or {}).get("ids") or [])
    if not ids:
        return {"error": "falta ids"}
    vista = (plugin.llamar("oficio", {"accion": "ver"}).get("vista") or {}).get("privado") or {}
    cortes = [c for c in vista.get("cortes") or [] if c.get("id") in ids]
    para_mirar = nombre_de_archivo((args or {}).get("mirar") or "Para mirar")
    hechos = []
    for c in cortes:
        base = nombre_de(c)
        raices = {pathlib.Path(c["archivo"]).parent / nombre_de_archivo((args or {}).get("carpeta") or "Egresados")}
        if vista.get("carpetaVideos"):
            raices.add(pathlib.Path(vista["carpetaVideos"]))
        video = ((c.get("hecho") or {}).get("video") or "") or next(
            (str(p.get("separado", {}).get("video", "")) for g in vista.get("grupos", []) for p in g.get("personas", [])
             if p.get("id") == c["id"] and isinstance(p.get("separado"), dict)), "")
        if video:
            # La carpeta donde quedó: «Egresados/<base>» o «Egresados/Para mirar/<base>».
            carpeta = pathlib.Path(video).parent
            raices.add(carpeta.parent.parent if carpeta.parent.name == para_mirar else carpeta.parent)
        try:
            borrar_lo_de_antes([r for raiz in raices for r in (raiz, raiz / para_mirar)], base)
        except OSError as e:
            plugin.log(f"{c['nombre']}: {e}")
            return {"error": "no se pudo borrar"}
        hechos.append({"id": c["id"], "borrado": True})
    if hechos:
        plugin.llamar("oficio", {"accion": "separado", "datos": {"lista": hechos, "sinDeshacer": True}})
    return {"ok": True, "borradas": len(hechos)}


@plugin.control("borrar", "Borra la carpeta (video y fotos) de quien retiró el permiso de imagen después de separar. `ids`: esas "
                "personas. Queda anotado en `cortes`.", {"ids": []})
def borrar_control(args):
    return borrar(args or {})


@plugin.control("cancelar", "Deja de separar. Lo que ya está, queda.")
def cancelar(args):
    _parar.set()
    return {"ok": True}


if __name__ == "__main__":
    plugin.correr()

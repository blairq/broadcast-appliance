"""La carpeta de respaldo del acta: lo que se entrega si alguien discute lo que pasó en la reunión.

El trabajo está en respaldo.py. Acá solo se junta con el programa: los controles contestan enseguida
y leen en un hilo propio, porque una grabación de tres horas tarda minutos en leerse. Cómo va queda en
`plugin.valores` (la ventana lo muestra) y al terminar sale el evento «listo».
"""
import threading
import time

import ba_plugin as ba

import respaldo

plugin = ba.Plugin()
_uno = threading.Lock()


def _grabaciones() -> list[str]:
    """Los archivos que grabó el evento en curso. Sin evento o sin grabar: ninguno."""
    try:
        r = plugin.llamar("evento_grabaciones", {})
    except RuntimeError as e:
        plugin.log("sin la lista de grabaciones:", e)
        return []
    lista = r.get("grabaciones", []) if isinstance(r, dict) else []
    base = str(r.get("carpeta", "")) if isinstance(r, dict) else ""
    salida = []
    for g in lista:
        ruta = str(g.get("archivo", ""))
        if ruta and g.get("hasta_ms"):  # la que se está grabando sigue cambiando: su huella no serviría
            salida.append(ruta if respaldo.Path(ruta).is_absolute() or not base else str(respaldo.Path(base) / ruta))
    return salida


def _avance(quien: str, parte: float) -> None:
    plugin.mostrar("paso", quien)
    plugin.mostrar("avance", round(parte * 100))


def _de_a_uno(tarea: str, idioma: str, hacer) -> dict:
    if not _uno.acquire(blocking=False):
        raise RuntimeError(respaldo.textos(idioma)["e_ocupado"])

    def correr():
        try:
            r = hacer()
            plugin.mostrar("resultado", {"tarea": tarea, "listo": True, **r})
            plugin.evento("listo", {"tarea": tarea, "codigo": r.get("codigo", ""), "carpeta": r.get("carpeta", "")})
        except (OSError, ValueError, RuntimeError) as e:
            plugin.mostrar("resultado", {"tarea": tarea, "listo": True, "error": str(e)})
        finally:
            plugin.mostrar("avance", 100)
            _uno.release()

    plugin.mostrar("resultado", {"tarea": tarea, "listo": False})
    plugin.mostrar("avance", 0)
    threading.Thread(target=correr, name="respaldo", daemon=True).start()
    return {"empezo": True}


@plugin.control("armar", "Arma la carpeta de respaldo con sus huellas y la constancia para firmar. Si ya había una, arma otra al lado: "
                         "la constancia firmada sigue valiendo para la suya.",
                {"carpeta": "/ruta/respaldo-2026-10-03", "de": "/ruta", "dia": "2026-10-03", "copiar_grabaciones": False,
                 "con_grabaciones": True, "incluir": list(respaldo.PAPELES), "color": "#2f6b35", "logo": "", "idioma": "es"})
def armar(args):
    carpeta, archivos = str(args.get("carpeta") or ""), [str(a) for a in args.get("archivos") or []]
    copiar = bool(args.get("copiar_grabaciones", plugin.config.get("copiar_grabaciones", False)))
    con = bool(args.get("con_grabaciones", plugin.config.get("con_grabaciones", True)))
    incluir = args.get("incluir", plugin.config.get("incluir"))
    incluir = respaldo.PAPELES if incluir is None else tuple(p for p in respaldo.PAPELES if p in incluir)
    idioma = str(args.get("idioma") or "es")
    if not archivos and args.get("de"):
        archivos = respaldo.juntar(str(args["de"]), str(args.get("dia") or ""), idioma, incluir)
    if not carpeta or not archivos:
        raise ValueError("hacen falta `carpeta` y `archivos`, o `de` y `dia`")
    return _de_a_uno("armar", idioma, lambda: respaldo.armar(
        carpeta, archivos, (args.get("grabaciones") or _grabaciones()) if con else [], copiar, idioma,
        time.strftime("%Y-%m-%d %H:%M"), _avance, {k: str(args.get(k) or "") for k in ("entidad", "tipo", "dia", "color", "logo")}))


@plugin.control("comprobar", "Relee la carpeta, dice qué cambió y qué falta, y saca el código de lo que hay: es el que se compara con el "
                             "de la constancia firmada en papel.",
                {"carpeta": "/ruta/respaldo-2026-10-03", "idioma": "es"})
def comprobar(args):
    idioma = str(args.get("idioma") or "es")
    return _de_a_uno("comprobar", idioma, lambda: respaldo.comprobar(
        str(args.get("carpeta") or ""), args.get("grabaciones") or _grabaciones(), idioma, _avance))


plugin.correr()

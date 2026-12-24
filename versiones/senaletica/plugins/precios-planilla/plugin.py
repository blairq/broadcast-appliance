"""Los precios salen de una planilla compartida: se cambia una vez y todos los locales la toman.

Cada tanto baja la planilla, mira qué renglones cambiaron desde la última vez y manda solo esos. Si algo
falla (internet, permisos, una columna que no está), quedan los precios que había y la ventana lo dice.
"""
import json
import os
import threading
import time

import ba_plugin as ba

import planilla

plugin = ba.Plugin()
ULTIMA = plugin.datos / "ultima.json"
_turno = threading.Lock()
_proxima = 0.0


def _ultima(enlace: str) -> dict:
    """Lo último que se leyó de ESTA planilla. Con otro enlace se empieza de nuevo."""
    try:
        g = json.loads(ULTIMA.read_text("utf-8"))
        return {(a, b): (c, d) for a, b, c, d in g["filas"]} if g["enlace"] == enlace else {}
    except (OSError, ValueError, KeyError, TypeError):
        return {}


def _anotar(enlace: str, filas: dict) -> None:
    nueva = ULTIMA.with_suffix(".nueva")
    nueva.write_text(json.dumps({"enlace": enlace, "filas": [[*k, *v] for k, v in filas.items()]}, ensure_ascii=False), "utf-8")
    os.replace(nueva, ULTIMA)


def mostrar(estado: str, detalle: str = "", **mas) -> None:
    for k, v in {"estado": estado, "detalle": detalle, **mas}.items():  # estado: apagado | bien | <código del error>
        plugin.mostrar(k, v)
    plugin.estado(detalle or estado, ok=estado in ("bien", "apagado"))


def leer_ahora() -> dict:
    global _proxima
    with _turno:
        enlace = str(plugin.config.get("enlace") or "").strip()
        try:
            cada = max(1.0, float(plugin.config.get("cada_minutos") or 2))
        except (TypeError, ValueError):
            cada = 2.0
        _proxima = time.monotonic() + cada * 60
        if not enlace:
            mostrar("apagado")
            return {"estado": "apagado", "cambiados": 0}
        try:
            ahora = planilla.leer(planilla.bajar(enlace))
            nuevos = planilla.cambios(_ultima(enlace), ahora)
            if texto := planilla.para_pegar(nuevos):
                plugin.llamar("oficio", {"accion": "importar", "datos": {"texto": texto}})
            if nuevos:
                _anotar(enlace, ahora)
        except planilla.NoSePudo as e:
            mostrar(e.codigo)
            return {"estado": e.codigo, "cambiados": 0}
        except (RuntimeError, OSError) as e:  # el programa no lo aceptó: se vuelve a intentar entero
            plugin.log(e)
            mostrar("programa", str(e))
            return {"estado": "programa", "detalle": str(e), "cambiados": 0}
        hora = int(time.time() * 1000)
        mostrar("bien", leida=hora, productos=len(ahora), **({"cambiados": len(nuevos), "cambio": hora} if nuevos else {}))
        return {"estado": "bien", "cambiados": len(nuevos), "productos": len(ahora)}


@plugin.cada(5)
def _cada_tanto():
    if time.monotonic() >= _proxima:
        leer_ahora()


@plugin.al_cambiar_config
def _otra_config(_config):
    leer_ahora()


@plugin.control("leer_ahora", "Lee la planilla ya, sin esperar, y dice cuántos precios cambió")
def _leer_ahora(_args):
    return leer_ahora()


if __name__ == "__main__":
    plugin.correr()

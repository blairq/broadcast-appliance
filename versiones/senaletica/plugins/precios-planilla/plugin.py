"""Los precios salen de una planilla compartida: se cambia una vez y todos los locales la toman.

Cada tanto baja la planilla y le pasa todos sus renglones al programa, que cambia solo lo que se tocó en ella
desde la última vez y dice qué quedó distinto en este local (src/app/oficio/Cartelera.cpp, `planilla`). Si algo
falla (internet, permisos, una columna que no está), quedan los precios que había; a la tercera vez seguida, avisa.
"""
import hashlib
import threading
import time

import ba_plugin as ba

import planilla

plugin = ba.Plugin()
_turno = threading.Lock()
_proxima = 0.0
_fallas = 0


def _config(clave: str) -> str:
    return str(plugin.config.get(clave) or "").strip()


def _cada() -> float:
    try:
        return max(1.0, float(plugin.config.get("cada_minutos") or 2)) * 60
    except (TypeError, ValueError):
        return 120.0


def _contar(estado: str, **mas) -> str:
    """Le dice al programa cómo fue. Devuelve "" o por qué no lo tomó (no hay un lugar abierto)."""
    try:
        plugin.llamar("oficio", {"accion": "planilla", "datos": {"estado": estado, "sinDeshacer": True, **mas}})
        return ""
    except (RuntimeError, OSError) as e:
        plugin.log(e)
        return str(e)


def leer_ahora() -> dict:
    global _proxima, _fallas
    with _turno:
        _proxima = time.monotonic() + _cada()
        enlace, local = _config("enlace"), _config("local")
        if not enlace:
            _contar("apagado")
            plugin.estado("Sin planilla")
            return {"estado": "apagado"}
        # El programa la reconoce sin guardar el enlace: otra planilla, u otro local, se toma de nuevo con un sí.
        de = hashlib.sha256(f"{enlace}\n{local}".encode()).hexdigest()[:16]
        try:
            leida = planilla.leer(planilla.bajar(enlace), local)
        except planilla.NoSePudo as e:
            _fallas += 1
            if e.locales:  # para elegir cuál es este local
                plugin.mostrar("locales", e.locales)
            _contar(e.codigo, de=de, avisar=_fallas >= 3, detalle=", ".join(e.locales))
            plugin.estado(e.codigo, ok=False)
            return {"estado": e.codigo}
        _fallas = 0
        plugin.mostrar("locales", leida["locales"])
        if error := _contar("bien", de=de, filas=leida["filas"], sinTomar=leida["sinTomar"], dudosos=leida["dudosos"]):
            plugin.estado(error, ok=False)
            return {"estado": "programa", "detalle": error}
        plugin.estado(f"{len(leida['filas'])} productos")
        return {"estado": "bien", "productos": len(leida["filas"]), "sin_tomar": leida["sinTomar"]}


@plugin.cada(5)
def _cada_tanto():
    if time.monotonic() >= _proxima:
        leer_ahora()


@plugin.al_cambiar_config
def _otra_config(_config):
    leer_ahora()


@plugin.control("leer_ahora", "Lee la planilla ya, sin esperar, y dice cuántos productos trae y cuáles no se entienden")
def _leer_ahora(_args):
    return leer_ahora()


if __name__ == "__main__":
    plugin.correr()

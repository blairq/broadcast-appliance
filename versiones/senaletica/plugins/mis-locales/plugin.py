"""Cómo está cada local, en un solo lugar.

Cada minuto le pregunta a la página de cada uno, con el enlace que copió la ventana de ese local, y se lo pasa al
programa: se ve en «Puesta en marcha» y en la solapa «Locales» del teléfono.
"""
import time
from concurrent.futures import ThreadPoolExecutor

import ba_plugin as ba

import locales

plugin = ba.Plugin()
_visto: dict[str, tuple[int, dict]] = {}  # enlace → (cuándo contestó, qué dijo)
_proxima = 0.0


def mirar() -> list[dict]:
    global _proxima
    try:
        cada = max(20.0, float(plugin.config.get("cada_segundos") or 60))
    except (TypeError, ValueError):
        cada = 60.0
    _proxima = time.monotonic() + cada
    lista = [x for x in plugin.config.get("locales") or [] if isinstance(x, dict) and x.get("enlace")][:60]

    def uno(x):
        try:
            return locales.preguntar(x["enlace"])
        except ValueError:
            return None
    with ThreadPoolExecutor(8) as varios:
        dicen = list(varios.map(uno, lista))
    ahora, salen = int(time.time() * 1000), []
    for x, d in zip(lista, dicen):
        if d is not None:
            _visto[x["enlace"]] = (ahora, d)
        cuando, dijo = _visto.get(x["enlace"], (0, None))
        salen.append({"nombre": str(x.get("nombre") or "")[:60], "contesta": d is not None, "vistoMs": cuando, "local": dijo})
    try:
        plugin.llamar("oficio", {"accion": "locales", "datos": {"lista": salen, "sinDeshacer": True}})
    except RuntimeError as e:
        plugin.log(e)
    plugin.estado(f"{sum(x['contesta'] for x in salen)}/{len(salen)}", ok=all(x["contesta"] for x in salen))
    return salen


@plugin.cada(5)
def _cada_tanto():
    if time.monotonic() >= _proxima:
        mirar()


@plugin.al_cambiar_config
def _otra_config(_config):
    mirar()


@plugin.control("mirar_ahora", "Le pregunta ya a cada local cómo está")
def _mirar_ahora(_args):
    return {"locales": mirar()}


if __name__ == "__main__":
    plugin.correr()

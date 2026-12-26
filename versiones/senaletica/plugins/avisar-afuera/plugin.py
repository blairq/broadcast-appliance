"""Avisa afuera del local cuando una tele deja de contestar o la planilla no se lee.

Mira la cartelera cada medio minuto y manda por los avisos que ya tiene el programa (Telegram, correo o webhook,
con su clave guardada ahí): acá no hay ninguna clave.
"""
import json
import os
import threading
import time

import ba_plugin as ba

import vigia

plugin = ba.Plugin()
AVISADO = plugin.datos / "avisado.json"
ABRIO_MS = int(time.time() * 1000)
_turno = threading.Lock()


def _leer() -> dict:
    try:
        d = json.loads(AVISADO.read_text("utf-8"))
        return d if isinstance(d, dict) else {}
    except (OSError, ValueError):
        return {}


def _guardar(d: dict) -> None:
    nuevo = AVISADO.with_suffix(".nuevo")
    nuevo.write_text(json.dumps(d, ensure_ascii=False), "utf-8")
    os.replace(nuevo, AVISADO)


def _por_donde() -> list[str]:
    r = plugin.llamar("notificador_listar") or {}
    return [n["id"] for n in r.get("notificadores", []) if n.get("tiene_secreto")]


def mandar(texto: str) -> bool:
    """True solo si llegó por al menos uno: si no, no se anota como avisado y se vuelve a probar en la próxima vuelta.
    notificador_enviar contesta recién cuando se sabe, después de insistir (5 s, 20 s, 1 min)."""
    ids = _por_donde()
    plugin.mostrar("estado", "bien" if ids else "sin_como")
    if not ids:
        plugin.estado("Falta elegir por dónde avisar", ok=False)
        return False
    local = str(plugin.config.get("local") or "OurSigns")
    r = plugin.llamar("notificador_enviar", {"titulo": local, "texto": texto, "ids": ids}, timeout=150) or {}
    if not r.get("llegaron"):
        detalle = "; ".join(str(x.get("detalle") or x.get("id")) for x in r.get("fallaron", []) if isinstance(x, dict))
        plugin.mostrar("estado", "no_llega")
        plugin.estado("El aviso no llegó" + (": " + detalle if detalle else ""), ok=False)
        return False
    plugin.mostrar("ultimo", int(time.time() * 1000))
    plugin.estado("Avisando")
    return True


@plugin.cada(30)
def mirar() -> None:
    c = plugin.config
    a = time.localtime()
    if not vigia.en_horario(c.get("desde") or "", c.get("hasta") or "", a.tm_hour * 60 + a.tm_min):
        return
    with _turno:
        try:
            r = plugin.llamar("oficio", {"accion": "ver"}) or {}
        except RuntimeError as e:  # sin un lugar abierto no hay teles que mirar
            plugin.log(e)
            return
        vista = r.get("vista") or r
        if "pantallas" not in vista:
            return
        try:
            espera = max(1.0, float(c.get("minutos") or 5)) * 60000
        except (TypeError, ValueError):
            espera = 300000
        ahora_ms = int(time.time() * 1000)
        hace = vigia.abierto_hace(c.get("desde") or "", c.get("hasta") or "", a.tm_hour * 60 + a.tm_min)
        abre_ms = ahora_ms - (hace * 60 + a.tm_sec) * 1000 if hace is not None else 0
        mal = vigia.problemas(vista, int(espera), ahora_ms, ABRIO_MS, abre_ms)
        antes = _leer()
        hora = lambda ms: time.strftime("%H:%M" if ahora_ms - ms < 12 * 3600000 else "%d/%m %H:%M", time.localtime(ms / 1000))
        textos, avisado = vigia.mensajes(antes, mal, {p.get("id") for p in vista["pantallas"]}, hora, str(c.get("idioma") or "es")[:2])
        try:
            if textos and not mandar("\n".join(textos)):
                return
        except RuntimeError as e:  # no salió: se prueba de nuevo en la próxima vuelta
            plugin.log(e)
            return
        if avisado != antes:
            _guardar(avisado)


@plugin.control("probar", "Manda un aviso de prueba por todos los que estén cargados")
def _probar(_args):
    idioma = str(plugin.config.get("idioma") or "es")[:2]
    return {"mandado": mandar(vigia.TEXTOS.get(idioma, vigia.TEXTOS["es"])["prueba"])}


if __name__ == "__main__":
    plugin.correr()

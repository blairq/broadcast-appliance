"""Cada lista de precios, como imagen: para un pendrive en la tele el día que no hay red, o para imprimir.

Las saca de la misma página que ven las teles (pantalla.html con &cartel=), así salen con el mismo aspecto. Se
rehacen solas un rato después de que cambia un precio.
"""
import hashlib
import json
import math
import os
import re
import shutil
import threading
import time
import unicodedata
from pathlib import Path
from urllib.parse import quote, urlsplit

import ba_plugin as ba

plugin = ba.Plugin()
_turno = threading.Lock()
_firma = _pendiente = ""
_desde = 0.0
FORMAS = {"acostado": (1920, 1080, 14), "parado": (1080, 1920, 18)}  # ancho, alto y cuántos productos entran como mucho


def carpeta() -> Path:
    return Path(str(plugin.config.get("carpeta") or "").strip() or plugin.datos / "Carteles")


def nombre_de_archivo(titulo: str) -> str:
    s = unicodedata.normalize("NFD", titulo)
    s = re.sub(r"[^\w -]", "", "".join(c for c in s if unicodedata.category(c) != "Mn")).strip()
    return s[:50] or "lista"


def pedidos(listas: list[dict], base: str, tema: str) -> list[tuple[str, dict]]:
    """[(archivo, args de web_captura)] de todas las listas con productos."""
    salen = []
    usados: set[str] = set()
    for l in listas:
        n = sum(1 for i in l.get("items") or [] if i.get("nombre"))
        if not n:
            continue
        nombre = nombre_de_archivo(str(l.get("titulo") or ""))
        while nombre.lower() in usados:
            nombre += " bis"
        usados.add(nombre.lower())
        for forma, (ancho, alto, entran) in FORMAS.items():
            de = math.ceil(n / entran)
            for hoja in range(1, de + 1):
                url = f"{base}/evento/_/propio/pantalla.html?cartel={quote(str(l.get('id') or ''))}&hoja={hoja}&de={de}" + (f"&tema={quote(tema)}" if tema else "")
                salen.append((f"{nombre} {forma}{f' {hoja}' if de > 1 else ''}.jpg", {"url": url, "ancho": ancho, "alto": alto, "espera_ms": 4000, "maxWidth": 1920, "quality": 92}))
    return salen


def _base() -> str:
    """La página, por esta misma computadora: no depende de la red del local."""
    try:
        puerto = urlsplit(str(plugin.config.get("base") or "")).port
    except ValueError:
        puerto = None
    return f"http://127.0.0.1:{puerto}" if puerto else ""


def _ver() -> tuple[str, list[dict]]:
    r = plugin.llamar("oficio", {"accion": "ver"}) or {}
    listas = (r.get("vista") or r).get("listas") or []
    # Lo que se ve en el cartel: un aviso o un turno no lo rehacen.
    visto = [[l.get("id"), l.get("titulo"), [[i.get(k) for k in ("nombre", "detalle", "precio", "precioAntes", "agotado", "destacado")] for i in l.get("items") or []]] for l in listas]
    return hashlib.sha256(json.dumps([visto, plugin.config.get("tema"), str(carpeta())], ensure_ascii=False).encode()).hexdigest(), listas


def hacer() -> dict:
    global _firma
    with _turno:
        base = _base()
        if not base:
            plugin.mostrar("estado", "sin_base")
            return {"estado": "sin_base", "imagenes": 0}
        firma, listas = _ver()
        destino = carpeta()
        try:
            destino.mkdir(parents=True, exist_ok=True)
            hechas = []
            for archivo, args in pedidos(listas, base, str(plugin.config.get("tema") or "")):
                capturas = (plugin.llamar("web_captura", args, timeout=60) or {}).get("capturas") or []
                if not capturas:
                    raise RuntimeError("web_captura no dio ninguna imagen")
                # Primero entera al lado, después su lugar: nunca queda una a medias en la carpeta.
                nueva = destino / (archivo + ".nueva")
                shutil.move(capturas[0], nueva)
                os.replace(nueva, destino / archivo)
                hechas.append(archivo)
            # Las de una lista que ya no está, solo si las hizo este plugin.
            anotadas = destino / ".carteles.json"
            try:
                antes = json.loads(anotadas.read_text("utf-8"))
            except (OSError, ValueError):
                antes = []
            for vieja in antes if isinstance(antes, list) else []:
                if isinstance(vieja, str) and vieja == os.path.basename(vieja) and vieja.endswith(".jpg") and vieja not in hechas:
                    (destino / vieja).unlink(missing_ok=True)
            anotadas.write_text(json.dumps(hechas, ensure_ascii=False), "utf-8")
        except (RuntimeError, OSError) as e:
            plugin.log(e)
            plugin.mostrar("estado", "error")
            plugin.mostrar("detalle", str(e))
            plugin.estado(str(e), ok=False)
            return {"estado": "error", "detalle": str(e), "imagenes": 0}
        _firma = firma
        for k, v in {"estado": "bien", "detalle": "", "imagenes": len(hechas), "hechas": int(time.time() * 1000), "carpeta": str(destino)}.items():
            plugin.mostrar(k, v)
        plugin.estado(f"{len(hechas)} imágenes")
        return {"estado": "bien", "imagenes": len(hechas), "carpeta": str(destino)}


@plugin.cada(15)
def _cada_tanto():
    """Un minuto después del último cambio: quien está corrigiendo la carta no hace una tanda por cada precio."""
    global _pendiente, _desde
    try:
        firma, _ = _ver()
    except RuntimeError as e:  # todavía no hay un lugar abierto
        plugin.log(e)
        return
    if firma == _firma:
        return
    if firma != _pendiente:
        _pendiente, _desde = firma, time.monotonic()
    elif time.monotonic() - _desde >= 60:
        _desde = time.monotonic() + 540  # si falla, se prueba de nuevo a los diez minutos
        hacer()


@plugin.al_cambiar_config
def _otra_config(_config):
    if _base():
        hacer()


@plugin.control("hacer_ahora", "Rehace ahora las imágenes de las listas y dice en qué carpeta quedaron")
def _hacer_ahora(_args):
    return hacer()


if __name__ == "__main__":
    plugin.correr()

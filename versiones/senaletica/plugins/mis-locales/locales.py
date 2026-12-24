"""Preguntarle a otro local cómo está. Sin nada del programa: se prueba solo."""
import json
import os
import re
import ssl
import urllib.error
import urllib.parse
import urllib.request

TOPE = 4 * 1024 * 1024


def partir(enlace: str) -> tuple[str, str]:
    """(origen, clave) del enlace que copia la ventana de ese local: https://…/#k=…"""
    try:
        u = urllib.parse.urlsplit(str(enlace).strip())
        u.port
    except ValueError:
        raise ValueError("enlace") from None
    k = re.search(r"(?:^|&)k=([0-9a-f]+)$", u.fragment, re.I)
    if u.scheme != "https" or not u.hostname or u.username or not k:
        raise ValueError("enlace")
    return f"https://{u.netloc}", k[1]


class _SinDesvios(urllib.request.HTTPRedirectHandler):
    """La clave de un local no se le manda a otra dirección."""

    def redirect_request(self, *_a, **_k):
        return None


def _abrir(pedido, timeout):
    seguro = ssl.create_default_context()
    if not seguro.cert_store_stats()["x509_ca"] and os.path.exists("/etc/ssl/cert.pem"):
        seguro.load_verify_locations("/etc/ssl/cert.pem")
    return urllib.request.build_opener(urllib.request.HTTPSHandler(context=seguro), _SinDesvios).open(pedido, timeout=timeout)


def preguntar(enlace: str, abrir=_abrir) -> dict | None:
    """Lo que ese local cuenta de sí (`local`, en Cartelera.cpp), o None si no contesta."""
    origen, clave = partir(enlace)
    pedido = urllib.request.Request(origen + "/api/v1/evento/reservado", headers={"X-BA-Pagina": clave, "Cache-Control": "no-cache", "User-Agent": "mis-locales/1.0"})
    try:
        with abrir(pedido, timeout=10) as r:
            d = json.loads(r.read(TOPE))
        local = d["oficio"]["datos"]["local"]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    if not isinstance(local, dict):
        return None
    # Es otra computadora la que contesta: solo lo que se espera, con la forma que se espera.
    teles = [{"nombre": str(t.get("nombre") or "")[:60], "estado": str(t.get("estado") or "")[:10], "vistaMs": _numero(t.get("vistaMs"))}
             for t in (local.get("teles") or [])[:40] if isinstance(t, dict)]
    p = local.get("planilla")
    planilla = {"estado": str(p.get("estado") or "")[:20], "desdeMs": _numero(p.get("desdeMs")), "distintos": _numero(p.get("distintos"))} if isinstance(p, dict) else None
    return {"teles": teles, "planilla": planilla, "dudas": _numero(local.get("dudas"))}


def _numero(x) -> int:
    return int(x) if isinstance(x, (int, float)) and not isinstance(x, bool) and abs(x) < 1e15 else 0

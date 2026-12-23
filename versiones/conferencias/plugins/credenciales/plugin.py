"""Credenciales y certificados del congreso, en PDF y en la carpeta del evento.

La lista de personas la pide el plugin (``padron_ver``): los datos no pasan por el asistente ni salen
de la computadora. Los textos los manda la ventana, en su idioma.
"""
import threading
from pathlib import Path

import ba_plugin as ba

import papeles

plugin = ba.Plugin()
_trabajando = threading.Lock()
TEXTOS = {
    "titulo": "Certificado de asistencia",
    "texto": "asistió a",
    "textoOrador": "participó con una charla en",
    "todos": "Todos los certificados", "carpeta": "Certificados", "archivo": "Credenciales",
    "papeles": {"orador": "Ponente", "panelista": "Panelista", "prensa": "Prensa", "staff": "Organización", "publico": ""},
}
CAMPOS = {"pedido": {"type": "number", "description": "lo repite en `trabajo`, para saber de cuál es"},
          "evento": {"type": "string"}, "logo": {"type": "string", "description": "un archivo PNG o JPG de esta computadora"},
          "color": {"type": "string", "description": "como #243170"}, "textos": {"type": "object", "description": "para cambiar titulo, texto y textoOrador (lo que va entre el nombre y el evento) o papeles"}}


class Falta(Exception):
    """Un motivo que la ventana sabe decir en su idioma: nadie, nadie_entro, letras."""


def pedir_personas() -> tuple:
    r = plugin.llamar("padron_ver")
    if not isinstance(r, dict) or "gente" not in r:
        raise Falta("nadie")
    proyecto = plugin.dir.parent.parent  # <proyecto>/Plugins/credenciales
    evento = proyecto / "Eventos" / Path(str(r.get("evento") or "")).name
    return r["gente"], evento if r.get("evento") and evento.is_dir() else proyecto / "Exportado"


def armar(cual: str, args: dict, contar) -> dict:
    textos = {**TEXTOS, **(args.get("textos") or {})}
    gente, carpeta = pedir_personas()
    if cual == "certificados":
        gente = [p for p in gente if p.get("estado") in ("llego", "se_fue")]
    gente = papeles.ordenadas(gente)
    if not gente:
        raise Falta("nadie_entro" if cual == "certificados" else "nadie")
    fuera = [p["nombre"] for p in gente if not papeles.se_puede(p)]
    gente = [p for p in gente if papeles.se_puede(p)]
    if not gente:
        raise Falta("letras")
    carpeta.mkdir(parents=True, exist_ok=True)
    logo = str(args.get("logo") or "")
    logo = logo if logo and Path(logo).is_file() else ""
    evento, color = str(args.get("evento") or ""), args.get("color")
    if cual == "credenciales":
        papeles.credenciales(carpeta / (papeles.nombre_de_archivo(textos["archivo"]) + ".pdf"), gente, evento, textos["papeles"], color, logo)
    else:
        carpeta = carpeta / papeles.nombre_de_archivo(textos["carpeta"])
        datos = {**textos, "evento": evento, "color": color, "logo": logo, **{k: str(args.get(k) or "") for k in ("fecha", "firma", "cargo")}}
        papeles.certificados(carpeta, gente, datos, textos["todos"], lambda n: contar(n, len(gente)))
    return {"hechos": len(gente), "total": len(gente), "carpeta": str(carpeta), "fuera": fuera}


def trabajar(cual: str, args: dict) -> dict:
    """Contesta enseguida; cómo va y cómo terminó queda en ``trabajo`` (con mil personas tarda)."""
    if not _trabajando.acquire(blocking=False):
        raise RuntimeError("ya se están armando")
    como = {"cual": cual, "pedido": args.get("pedido") or 0}

    def hacer():
        try:
            plugin.mostrar("trabajo", {**como, "estado": "armando", "hechos": 0, "total": 0})
            r = armar(cual, args, lambda n, total: plugin.mostrar("trabajo", {**como, "estado": "armando", "hechos": n, "total": total}))
            plugin.mostrar("trabajo", {**como, "estado": "listo", **r})
        except Exception as e:  # noqa: BLE001 — lo que sea, se cuenta
            if not isinstance(e, Falta):
                plugin.log(repr(e))
            plugin.mostrar("trabajo", {**como, "estado": "error", "error": str(e)})
        finally:
            _trabajando.release()

    threading.Thread(target=hacer, daemon=True).start()
    return {"empezo": True, "como_va": "el valor `trabajo` de plugin_panel: estado, hechos, total, carpeta y los nombres que quedaron afuera"}


@plugin.control("credenciales", "Arma un PDF con una credencial por persona de la lista, ocho por hoja A4.", CAMPOS)
def credenciales(args):
    return trabajar("credenciales", args)


@plugin.control("certificados", "Arma un certificado en PDF para cada persona que entró, y uno con todos para imprimir. No los envía.",
                {**CAMPOS, "fecha": {"type": "string"}, "firma": {"type": "string", "description": "quién firma"}, "cargo": {"type": "string"}})
def certificados(args):
    return trabajar("certificados", args)


plugin.correr()

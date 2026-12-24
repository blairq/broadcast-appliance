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
    "es": {"titulo": "Certificado de asistencia", "texto": "asistió a", "textoDistancia": "asistió a distancia a", "textoOrador": "participó con una charla en",
           "todos": "Todos los certificados", "carpeta": "Certificados", "archivo": "Credenciales", "de_a": "{} a {}", "y": "y",
           "papeles": {"orador": "Ponente", "panelista": "Panelista", "prensa": "Prensa", "staff": "Organización", "publico": ""}},
    "en": {"titulo": "Certificate of attendance", "texto": "attended", "textoDistancia": "attended online", "textoOrador": "gave a talk at",
           "todos": "All certificates", "carpeta": "Certificates", "archivo": "Badges", "de_a": "{} to {}", "y": "and",
           "papeles": {"orador": "Speaker", "panelista": "Panellist", "prensa": "Press", "staff": "Staff", "publico": ""}},
}
MESES = {"es": "enero febrero marzo abril mayo junio julio agosto septiembre octubre noviembre diciembre".split(),
         "en": "January February March April May June July August September October November December".split()}
CAMPOS = {"pedido": {"type": "number", "description": "lo repite en `trabajo`, para saber de cuál es"},
          "idioma": {"type": "string", "enum": ["es", "en"], "description": "de los textos de fábrica"},
          "evento": {"type": "string", "description": "sin esto, el que está cargado en la agenda"},
          "logo": {"type": "string", "description": "un archivo PNG o JPG de esta computadora"},
          "apoyo": {"type": "boolean", "description": "con los logos de los auspiciantes abajo; sin esto, lo elegido en la agenda"},
          "color": {"type": "string", "description": "como #243170"}, "hoja": {"type": "string", "enum": ["a4", "carta"]},
          "textos": {"type": "object", "description": "para cambiar titulo, texto, textoDistancia y textoOrador (lo que va entre el nombre y el evento) o papeles"}}


class Falta(Exception):
    """Un motivo que la ventana sabe decir en su idioma: nadie, nadie_entro, letras, sin_evento."""


def pedir_personas() -> tuple:
    r = plugin.llamar("padron_ver")
    if not isinstance(r, dict) or "gente" not in r:
        raise Falta("nadie")
    proyecto = plugin.dir.parent.parent  # <proyecto>/Plugins/credenciales
    evento = proyecto / "Eventos" / Path(str(r.get("evento") or "")).name
    return r["gente"], evento if r.get("evento") and evento.is_dir() else proyecto / "Exportado"


def la_agenda() -> dict:
    """Lo privado de la agenda: `papeles` (evento, firma…) y `charlas`. Sin oficio, vacía."""
    try:
        r = plugin.llamar("oficio", {"accion": "ver"})
    except Exception as e:  # noqa: BLE001 — con otra versión del programa no hay agenda y se sigue
        plugin.log(repr(e))
        return {}
    return ((r.get("vista") or r).get("privado") or {}) if isinstance(r, dict) else {}


def oradores(agenda: dict, gente: list) -> list:
    """Los del programa. Con su ficha de la lista si están anotados; si no, `id` es su nombre."""
    ya = {papeles.unido(p.get("nombre")).casefold(): p for p in gente}
    nombres = [papeles.unido(n) for c in agenda.get("charlas") or [] if c.get("tipo") != "pausa" and c.get("estado") != "cancelada" for n in c.get("nombres") or []]
    return [{"papel": "orador", **{k: v for k, v in ya.get(n.casefold(), {"id": n, "nombre": n}).items() if k != "papel"}} for n in dict.fromkeys(nombres)]


def elegidos(cual: str, quienes, gente: list, agenda: dict) -> list:
    """`quienes`: «todos», grupos (entraron, distancia, oradores) o una lista de ids."""
    if isinstance(quienes, str):
        quienes = [quienes]
    quienes = quienes or (["todos"] if cual == "credenciales" else ["entraron"])
    salen = {}
    # El orador va primero: si además entró por la puerta, su certificado dice que dio una charla.
    if "oradores" in quienes:
        salen.update((p["id"], p) for p in oradores(agenda, gente))
    for p in gente:
        remoto = p.get("canal") == "online"
        if ("todos" in quienes or p.get("id") in quienes or ("distancia" in quienes and remoto)
                or ("entraron" in quienes and not remoto and p.get("estado") in ("llego", "se_fue"))):
            salen.setdefault(p.get("id"), p)
    return list(salen.values())


def dias_de(agenda: dict) -> list:
    return sorted({str(c.get("dia") or "") for c in agenda.get("charlas") or []} - {""})


def largo(dia: str, idioma: str) -> str:
    a, m, d = (int(x) for x in dia.split("-"))
    return f"{d} de {MESES['es'][m - 1]} de {a}" if idioma == "es" else f"{d} {MESES['en'][m - 1]} {a}"


def fecha_de(agenda: dict, idioma: str) -> str:
    dias = dias_de(agenda)
    if not dias:
        return ""
    return largo(dias[0], idioma) if len(dias) == 1 else TEXTOS[idioma]["de_a"].format(largo(dias[0], idioma), largo(dias[-1], idioma))


def con_sus_dias(gente: list, dias: list, escrito, y: str) -> list:
    """A quien entró solo algunos días del programa, su certificado le dice esos. Lo anota la puerta."""
    salen = []
    for p in gente:
        vino = [d for d in dias if d in ((p.get("datos") or {}).get("entradas") or {})]
        if vino and len(vino) < len(dias) and p.get("papel") not in ("orador", "panelista") and p.get("canal") != "online":
            partes = [escrito(d) for d in vino]
            p = {**p, "fecha": f" {y} ".join([", ".join(partes[:-1]), partes[-1]] if partes[1:] else partes)}
        salen.append(p)
    return salen


def logos_de_apoyo(agenda: dict) -> list:
    """Los que ya se cargaron para la página, que están en su carpeta. Los que ya no están se saltean."""
    carpeta = str((agenda.get("pantalla") or {}).get("carpetaLogos") or "")
    rutas = [Path(carpeta) / str(a["logo"]) for a in agenda.get("auspiciantes") or [] if a.get("logo")] if carpeta else []
    return [str(r) for r in rutas if r.is_file()][:6]


def armar(cual: str, args: dict, contar) -> dict:
    idioma = args.get("idioma") if args.get("idioma") in TEXTOS else "es"
    textos = {**TEXTOS[idioma], **(args.get("textos") or {})}
    agenda = la_agenda()
    dichos = agenda.get("papeles") or {}

    def dato(clave):  # lo que se pasó o, si no, lo cargado en la ventana
        return papeles.unido(args.get(clave) or dichos.get(clave))
    evento = dato("evento") or papeles.unido(dichos.get("proyecto"))
    if not evento:
        raise Falta("sin_evento")
    gente, carpeta = pedir_personas()
    gente = papeles.ordenadas(elegidos(cual, args.get("quienes"), gente, agenda))
    if not gente:
        raise Falta("nadie_entro" if cual == "certificados" else "nadie")
    # Afuera del plugin van los números de cada uno y no los nombres: esto lo lee el asistente.
    fuera = [p["id"] for p in gente if not papeles.se_puede(p)]
    gente = [p for p in gente if papeles.se_puede(p)]
    if not gente:
        raise Falta("letras")
    carpeta.mkdir(parents=True, exist_ok=True)
    pedido = str(args.get("logo") or dichos.get("logo") or "")
    logo = pedido if pedido and Path(pedido).is_file() else ""
    apoyo = logos_de_apoyo(agenda) if args.get("apoyo", dichos.get("apoyo")) else []
    color, hoja = args.get("color"), dato("hoja") or "a4"
    sale = {"hechos": len(gente), "total": len(gente), "fuera": fuera, "sinLogo": bool(pedido) and not logo}
    if cual == "credenciales":
        ids = args.get("quienes") if isinstance(args.get("quienes"), list) else None
        # Las de unos pocos no pisan el archivo con las de todos.
        nombre = textos["archivo"] if not ids or "todos" in ids else f"{textos['archivo']}, {gente[0]['nombre']}" if len(gente) == 1 else f"{textos['archivo']} (+{len(gente)})"
        r = papeles.credenciales(carpeta / (papeles.nombre_de_archivo(nombre) + ".pdf"), gente, evento, textos["papeles"], color, logo, dato("medida") or "mediana", hoja, apoyo)
        sale.update(chicos=len(r["chicos"]), hechas=[p["id"] for p in gente])
    else:
        carpeta = carpeta / papeles.nombre_de_archivo(textos["carpeta"])
        datos = {**textos, "evento": evento, "color": color, "logo": logo, **{k: dato(k) for k in ("firma", "cargo", "detalle")}, "fecha": dato("fecha") or fecha_de(agenda, idioma), "apoyo": apoyo}
        escritos = args.get("dias") or {}
        gente = con_sus_dias(gente, dias_de(agenda), lambda d: escritos.get(d) or largo(d, idioma), textos["y"])
        papeles.certificados(carpeta, gente, datos, textos["todos"], lambda n: contar(n, len(gente)), hoja)
    return {**sale, "carpeta": str(carpeta)}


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
    return {"empezo": True, "como_va": "el valor `trabajo` de plugin_panel: estado, hechos, total, carpeta y `fuera` (los id de padron_ver de quienes no se pudieron hacer)"}


@plugin.control("credenciales", "Arma un PDF con una credencial por persona de la lista, varias por hoja y con marcas de corte.",
                {**CAMPOS, "quienes": {"description": "«todos» o una lista de id de padron_ver"}, "medida": {"type": "string", "enum": list(papeles.MEDIDAS)}})
def credenciales(args):
    return trabajar("credenciales", args)


@plugin.control("certificados", "Arma un certificado en PDF por persona, y uno con todos para imprimir. No los envía.",
                {**CAMPOS, "quienes": {"type": "array", "items": {"type": "string"}, "description": "entraron (de fábrica), distancia, oradores (los del programa), o id de padron_ver"},
                 "detalle": {"type": "string", "description": "un renglón más: horas o modalidad"}, "fecha": {"type": "string"}, "firma": {"type": "string", "description": "quién firma"}, "cargo": {"type": "string"}})
def certificados(args):
    return trabajar("certificados", args)


plugin.correr()

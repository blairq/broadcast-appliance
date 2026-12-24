"""El árbol de resultados para cualquier proyecto (docs/funciones/PLUGINS.md).

El dibujo es arbol.qml, el mismo que usa OurMatch. Los datos llegan de dos maneras:

- con un torneo cargado, el programa escribe «llave» y los colores solo, en cada resultado;
- sin torneo, se pegan en «partidos», uno por renglón, con el nombre de cada ronda arriba:

    Semifinales:
    Norte 2 - 1 Sur
    Este 1 (4) - 1 (3) Oeste
    Final:
    Norte - Este | 18:30
"""

import json
import pathlib
import re

import ba_plugin as ba

plugin = ba.Plugin()

# (fondo, tinta, tenue, principal, sobrePrincipal, acento, sobreAcento, tarjeta, linea, fuerte)
CLAVES = ("fondo", "tinta", "tenue", "principal", "sobrePrincipal", "acento", "sobreAcento", "tarjeta", "linea", "fuerte")
TEMAS = {
    "noche": ("#0a1a3a", "#ffffff", "#c3d3ee", "#2563eb", "#ffffff", "#facc15", "#1c1600", "#142a57", "#2f4a80", "#facc15"),
    "pizarra": ("#16181d", "#f5f5f2", "#b4b6bd", "#3a3f4b", "#ffffff", "#ff8a3d", "#241000", "#22252d", "#434855", "#ff8a3d"),
    "cancha": ("#ffffff", "#0c2416", "#48604f", "#137a3e", "#ffffff", "#ffe14a", "#0c2416", "#eff7f1", "#cfe3d5", "#137a3e"),
    "ladrillo": ("#fffcfa", "#2e160c", "#6d5347", "#b5502a", "#fff5ef", "#ffd84d", "#2e1f02", "#faf0ea", "#ecd6ca", "#b5502a"),
    "azul": ("#fbfdff", "#0c2136", "#4a6076", "#0f62a8", "#f2f9ff", "#ffd23f", "#1f1902", "#edf5fc", "#cbdff0", "#0f62a8"),
    "estadio": ("#0a1410", "#eef7f1", "#9db8a9", "#14402b", "#effaf3", "#c8f542", "#131c02", "#11211a", "#264536", "#c8f542"),
}
LADO = r"(.*?)(?:\s+(\d+)(?:\s*\((\d+)\))?)?"
PARTIDO = re.compile(r"^\s*" + LADO + r"\s+[-–]\s+(?:(\d+)(?:\s*\((\d+)\))?\s+)?(.*?)\s*$")


def leer(texto):
    """Los renglones como los lleva el dibujo: ([{n, p}], el campeón)."""
    rondas = []
    for renglon in str(texto or "").splitlines():
        renglon = renglon.strip()
        if not renglon:
            continue
        if renglon.endswith(":"):
            rondas.append({"n": renglon[:-1].strip(), "p": []})
            continue
        renglon, _, hora = renglon.partition("|")
        m = PARTIDO.match(renglon)
        if not m:
            continue
        # «Norte 2 - 1 Sur», o «Norte 2 - Sur 1», que también se escribe.
        local, tl, pl, tv, pv, visitante = m.groups()
        if tl is not None and tv is None and (x := re.match(LADO + r"$", visitante)) and x[2]:
            visitante, tv, pv = x.groups()
        jugado = tl is not None and tv is not None
        n = [int(x) if jugado and x is not None else None for x in (tl, tv, pl, pv)]
        gana = ""
        if jugado and n[0] != n[1]:
            gana = "local" if n[0] > n[1] else "visitante"
        elif jugado and None not in n[2:] and n[2] != n[3]:
            gana = "local" if n[2] > n[3] else "visitante"
        if not rondas:
            rondas.append({"n": "", "p": []})
        rondas[-1]["p"].append({
            "l": local.strip(), "v": visitante.strip(), "tl": n[0] if jugado else "", "tv": n[1] if jugado else "",
            "pl": n[2], "pv": n[3], "h": hora.strip(), "g": gana or None})
    rondas = [r for r in rondas if r["p"]]
    # Lo que falta para llegar a la final va en blanco: el árbol se ve entero desde el primer día.
    while rondas and len(rondas[-1]["p"]) > 1:
        rondas.append({"n": "", "p": [{"l": "", "v": "", "tl": "", "tv": ""} for _ in range((len(rondas[-1]["p"]) + 1) // 2)]})
    ultimo = rondas[-1]["p"][0] if rondas else {}
    return rondas, {"local": ultimo.get("l"), "visitante": ultimo.get("v")}.get(ultimo.get("g"), "")


def con_valores(qml, valores):
    """El dibujo con esos valores en lugar de los de fábrica de cada propiedad."""
    for clave, valor in valores.items():
        qml = re.sub(rf'^(    property (?:string|color) {clave}: )"[^"\n]*"', lambda m: m[1] + json.dumps(str(valor), ensure_ascii=False),
                     qml, count=1, flags=re.M)
    return qml


def par(clave, titulo, tipo="texto", valor="", ayuda=""):
    return {"clave": clave, "titulo": titulo, "tipo": tipo, "porDefecto": valor, "ayuda": ayuda}


@plugin.grafico(
    "arbol",
    titulo="Árbol de resultados",
    descripcion="La llave del torneo hasta el campeón. Con un torneo cargado la escribe el programa; si no, pegá los partidos.",
    parametros=[
        par("titulo", "Título", valor="‹Torneo›"),
        par("partidos", "Partidos", ayuda="Uno por renglón: «Semifinales:» y abajo «Norte 2 - 1 Sur». Con «| 18:30» al final, la hora."),
        par("tema", "Tema", valor="noche", ayuda="noche, pizarra, cancha, ladrillo, azul o estadio."),
        par("forma", "Forma", valor="derecha", ayuda="derecha, o centro: una mitad de cada lado y la final en el medio."),
        par("siglas", "Nombres cortos", ayuda="Escribí «si» para el nombre corto de cada equipo, si el torneo lo tiene."),
        par("llave", "Partidos del torneo", ayuda="Lo escribe el programa con el torneo cargado."),
        par("campeon", "Campeón"), par("escudoCampeon", "Escudo del campeón"), par("tercero", "Tercer puesto"),
        par("textoCampeon", "Cómo se dice campeón", valor="Campeón"), par("textoTercero", "Cómo se dice tercer puesto", valor="Tercer puesto"),
        par("carpeta", "Carpeta de los escudos"),
        *[par(k, f"Color: {k}", "color", "", "Vacío: el del tema.") for k in CLAVES],
    ],
    ancho=1920, alto=1080, duracion_ms=1000,
)
def arbol(valores):
    v = dict(zip(CLAVES, TEMAS.get(str(valores.get("tema")), TEMAS["noche"])))
    v.update({k: x for k, x in valores.items() if x not in ("", None) and k not in ("tema", "partidos")})
    if not valores.get("llave"):
        rondas, campeon = leer(valores.get("partidos"))
        v["llave"] = json.dumps(rondas, ensure_ascii=False)
        v.setdefault("campeon", campeon)
    return {"qml": con_valores((pathlib.Path(__file__).parent / "arbol.qml").read_text(encoding="utf-8"), v)}


plugin.correr()

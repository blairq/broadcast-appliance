"""Qué contar y cuándo. Sin nada del programa: se prueba solo."""

TEXTOS = {
    "es": {
        "tele": "La tele «%s» no contesta desde las %s. Fijate si está prendida y conectada.",
        "teles": "%s teles no contestan: %s. Fijate si están prendidas y si anda la red del local.",
        "planilla": "No se puede leer la planilla de precios. Las teles siguen con los últimos.",
        "bien": "Se arregló: %s.",
        "laplanilla": "la planilla de precios",
        "prueba": "Si te llegó esto, los avisos de las teles funcionan.",
    },
    "en": {
        "tele": "The TV “%s” hasn't answered since %s. Check that it is on and connected.",
        "teles": "%s TVs aren't answering: %s. Check that they are on and that the shop's network works.",
        "planilla": "The price sheet can't be read. The TVs keep showing the last prices.",
        "bien": "Fixed: %s.",
        "laplanilla": "the price sheet",
        "prueba": "If you got this, the TV alerts work.",
    },
}
PLANILLA = "planilla"  # las teles van por su id (p1, p2…)


def minutos(hhmm: str) -> int | None:
    try:
        h, m = (int(x) for x in str(hhmm).strip().split(":"))
    except ValueError:
        return None
    return h * 60 + m if 0 <= h < 24 and 0 <= m < 60 else None


def en_horario(desde: str, hasta: str, ahora: int) -> bool:
    """¿Está abierto el local? Sin horario, siempre. Puede cruzar la medianoche."""
    a, b = minutos(desde), minutos(hasta)
    if a is None or b is None or a == b:
        return True
    return a <= ahora < b if a < b else ahora >= a or ahora < b


def abierto_hace(desde: str, hasta: str, ahora: int) -> int | None:
    """Cuántos minutos hace que abrió el local, o None si está cerrado o no tiene horario."""
    a, b = minutos(desde), minutos(hasta)
    if a is None or b is None or a == b or not en_horario(desde, hasta, ahora):
        return None
    return (ahora - a) % 1440


def problemas(vista: dict, espera_ms: int, ahora_ms: int, abrio_ms: int, abre_ms: int = 0) -> dict[str, dict]:
    """{id: {nombre, desde}} de lo que está mal hace rato. Lo que se apagó con el programa cerrado cuenta desde que se abrió;
    lo que se apagó con el local cerrado (las teles se apagan a la noche), desde que abrió el local (`abre_ms`): a la
    mañana se les da el mismo rato para prenderse, y no sale un aviso cada día a la hora de abrir."""
    privado = vista.get("privado") or {}
    teles = privado.get("teles") or {}
    salen = {}
    for p in vista.get("pantallas") or []:
        t = teles.get(p.get("id")) or {}
        visto = int(t.get("vistaMs") or 0)
        if t.get("estado") == "caida" and ahora_ms - max(visto, abrio_ms, abre_ms) >= espera_ms:
            salen[p["id"]] = {"nombre": p.get("nombre") or p["id"], "desde": visto}
    if (privado.get("planilla") or {}).get("avisar"):
        salen[PLANILLA] = {"nombre": "", "desde": 0}
    return salen


def mensajes(antes: dict[str, str], ahora: dict[str, dict], existen: set[str], hora, idioma: str) -> tuple[list[str], dict[str, str]]:
    """Lo que hay que mandar, y lo ya avisado para la próxima vuelta: {id: nombre}. Cada problema, una vez."""
    t = TEXTOS.get(idioma, TEXTOS["es"])
    nuevos = {k: v for k, v in ahora.items() if k not in antes}
    salen = []
    teles = [v for k, v in nuevos.items() if k != PLANILLA]
    if len(teles) == 1:
        salen.append(t["tele"] % (teles[0]["nombre"], hora(teles[0]["desde"])))
    elif teles:
        salen.append(t["teles"] % (len(teles), ", ".join(v["nombre"] for v in teles)))
    if PLANILLA in nuevos:
        salen.append(t["planilla"])
    # Una tele que se quitó no «se arregló».
    bien = [t["laplanilla"] if k == PLANILLA else n for k, n in antes.items() if k not in ahora and (k == PLANILLA or k in existen)]
    if bien:
        salen.append(t["bien"] % ", ".join(bien))
    return salen, {k: v["nombre"] for k, v in ahora.items()}

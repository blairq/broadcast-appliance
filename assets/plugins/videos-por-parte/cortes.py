"""Las cuentas de «Un video por parte», sin la app: qué tramos de qué grabación lleva cada parte.

Todo en milisegundos de la hora del reloj (los `_ms` del orden del día, de la sesión y de grabaciones.json).
"""
from __future__ import annotations

import itertools
import re

_TAPAN = ("intermedio", "reservada")
_DESTAPAN = ("reanuda", "publica", "levanta")
SIN_FIN = 1 << 62


def excluidos(registro: list) -> list[tuple[int, int]]:
    """Los ratos que no van en ningún video: cuartos intermedios y sesiones reservadas."""
    out, desde, volveria = [], None, None
    for r in registro or []:
        if r.get("que") in _TAPAN and desde is None:
            desde = int(r["ms"])
        elif r.get("que") in _DESTAPAN and desde is not None:
            out.append((desde, int(r["ms"])))
            # Se levantó tapada: si la reabren, vuelve tapada.
            volveria = desde if r["que"] == "levanta" else None
            desde = None
        elif r.get("que") == "reabre" and volveria is not None:
            out.pop()
            desde, volveria = volveria, None
    if desde is not None:  # quedó sin reanudar: de ahí en adelante, nada
        out.append((desde, SIN_FIN))
    return out


def partes_del_orden(puntos: list, registro: list) -> list[dict]:
    """El orden del día como partes: lo que se trató, con su hora."""
    levanta = next((int(r["ms"]) for r in reversed(registro or []) if r.get("que") == "levanta"), 0)
    out = []
    for p in puntos or []:
        desde = int(p.get("inicio_ms") or 0)
        if desde <= 0:
            continue
        hasta = int(p.get("fin_ms") or 0) or levanta or SIN_FIN
        parte = {"n": p.get("n"), "titulo": p.get("titulo") or "", "expediente": p.get("expediente") or "",
                 "desde_ms": desde, "hasta_ms": hasta}
        # Un punto que se dejó y se retomó: van sus dos ratos y no lo que se trató en el medio.
        veces = [[int(v["desde"]), int(v.get("hasta") or 0) or levanta or SIN_FIN] for v in p.get("veces") or []]
        if len(veces) > 1:
            parte.update(veces=veces, desde_ms=veces[0][0], hasta_ms=veces[-1][1])
        out.append(parte)
    return out


def restar(desde: int, hasta: int, fuera: list[tuple[int, int]], resguardo: int) -> list[dict]:
    """[desde, hasta] sin los ratos de `fuera`, cada uno agrandado con el resguardo a los dos lados."""
    tramos, a, justo = [], desde, False
    for x, y in sorted(fuera):
        x, y = x - resguardo, y + resguardo
        if y <= a or x >= hasta:
            continue
        if x > a:
            tramos.append({"desde": a, "hasta": x, "justo": justo})
        a, justo = max(a, y), True
    if a < hasta:
        tramos.append({"desde": a, "hasta": hasta, "justo": justo})
    return tramos


def plan(partes: list, grabaciones: list, fuera: list, antes: int = 0, despues: int = 0, resguardo: int = 0) -> list[dict]:
    """Por cada parte, sus tramos: {archivo, inicio, fin} en ms desde que empieza el archivo.

    `justo`: el tramo empieza donde terminó algo que no se puede ver; el corte va después y nunca antes.
    Cada grabación trae `corrimiento` (cuánto puede errarle la hora anotada): se suma al resguardo."""
    out = []
    for p in partes:
        ratos = [(int(d) - antes, h if h >= SIN_FIN else int(h) + despues) for d, h in p.get("veces") or [(p["desde_ms"], p["hasta_ms"])]]
        tramos, tapado = [], False
        for (d, h), g in itertools.product(ratos, grabaciones):
            gd, gh = int(g["desde_ms"]), int(g["hasta_ms"])
            a, b = max(d, gd), min(h, gh)
            if b <= a:
                continue
            libres = restar(a, b, fuera, resguardo + int(g.get("corrimiento", 0)))
            tapado = tapado or not libres
            for t in libres:
                if t["hasta"] - t["desde"] >= 1000:
                    tramos.append({"archivo": g["archivo"], "inicio": t["desde"] - gd, "fin": t["hasta"] - gd,
                                   "justo": t["justo"]})
        out.append({**p, "tramos": tramos, "motivo": "" if tramos else ("reservada" if tapado else "sin_grabacion")})
    return out


def nombre_de(i: int, parte: dict) -> str:
    """«02 - 118-26 - Presupuesto de obras»: vale en los tres sistemas."""
    trozos = [f"{int(parte.get('n') or i):02d}", str(parte.get("expediente") or ""), str(parte.get("titulo") or "")]
    limpio = [re.sub(r"\s+", " ", re.sub(r'[<>:"|?*\x00-\x1f]', "", re.sub(r"[/\\]", "-", t))).strip(" .-") for t in trozos]
    nombre = " - ".join(t for t in limpio if t)
    while len(nombre.encode()) > 150:
        nombre = nombre[:-1]
    return nombre.rstrip(" .-")

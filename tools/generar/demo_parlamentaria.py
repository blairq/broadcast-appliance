#!/usr/bin/env python3
"""La «Demo parlamentaria» (la plantilla de sesión deliberativa) en otro idioma.

Está hecha a mano en español (assets/demo/es/Demo parlamentaria). Esto la copia a
assets/demo/<c>/<título de la guía en ese idioma>/ con cada texto traducido según
assets/idiomas/<c>/plantillas/demo-parlamentaria.json (original → traducción). Los gráficos con
el estilo de la plantilla los escribe después plantillas.py, igual que en español.

    python3 tools/generar/demo_parlamentaria.py --idioma en
    python3 tools/generar/plantillas.py --idioma en

Los nombres de las entradas de los remotos («Remoto con la palabra») no se traducen: el programa los
muestra en el idioma de quien opera. Avisa lo que quedó sin traducir.
"""
import argparse
import json
import pathlib
import re
import shutil
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
ORIGEN = RAIZ / "assets/demo/es/Demo parlamentaria"
# Las claves de los JSON son del programa, salvo donde la clave es el nombre de una cámara.
CLAVES_CON_NOMBRE = {"camaras"}
# Valores que son datos y no textos, aunque lo parezcan.
DATOS = re.compile(r"^(Remoto con la palabra( 2)?( — contenido)?|Broadcast Appliance|Helvetica|Recordings|Media/.*|"
                   r"bavideoanillo .*|filesrc .*|TAKE|REC(\n.*)?|FTB|Programa)$")


def escribir(f, dato, ejemplo):
    sangria = re.search(r"\n( +)", ejemplo)
    f.write_text(json.dumps(dato, ensure_ascii=False, indent=len(sangria[1]) if sangria else None), encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--idioma", required=True)
    idioma = ap.parse_args().idioma
    textos = json.loads((RAIZ / "assets/idiomas" / idioma / "plantillas/demo-parlamentaria.json").read_text(encoding="utf-8"))
    indice = json.loads((RAIZ / "assets/idiomas" / idioma / "guias/escenarios/indice.json").read_text(encoding="utf-8"))
    titulo = next(e["titulo"] for e in indice if e["id"] == "sesion-deliberativa")
    destino = RAIZ / "assets/demo" / idioma / titulo
    shutil.rmtree(destino, ignore_errors=True)
    shutil.copytree(ORIGEN, destino)
    faltan = set()

    def pasar(x, clave=""):
        if isinstance(x, dict):
            return {textos.get(k, k) if clave in CLAVES_CON_NOMBRE else k: pasar(v, k) for k, v in x.items()}
        if isinstance(x, list):
            return [pasar(v, clave) for v in x]
        if not isinstance(x, str) or not x:
            return x
        if x not in textos and not DATOS.match(x) and re.search(r"[áéíóúñÁÉÍÓÚ¿¡«]|^[A-Z][a-z]+( |$)", x):
            faltan.add(x)
        return textos.get(x, x)

    for f in [*destino.glob("*.json"), *destino.glob("Config/*.json"), *destino.glob("Eventos/*/*.json"),
              *destino.glob("Graficos/bandera-argentina/*.json")]:
        t = f.read_text(encoding="utf-8")
        escribir(f, pasar(json.loads(t)), t)
    for e in (destino / "Eventos").iterdir():
        nombre = json.loads((e / "evento.json").read_text(encoding="utf-8"))["nombre"]
        e.rename(e.with_name(nombre.replace(" ", "-")))
    print(destino.relative_to(RAIZ))
    if faltan:
        sys.exit("sin traducir:\n  " + "\n  ".join(sorted(faltan)))


if __name__ == "__main__":
    main()

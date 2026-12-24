#!/usr/bin/env python3
"""Las plantillas de OurSummit (versiones/conferencias/plantillas/): las comunes (assets/demo), cortadas a
la medida de la agenda.

La agenda ya dice quién habla y cuándo: acá no van ni el guion de relleno ni los «‹Orador 1›», que
aparecerían en la puerta y con credencial. Se suman las escenas que usa la ventana (el programa, que sale
solo en las pausas, y los auspiciantes), la de láminas con su nombre, y la pregunta del público puesta en
las escenas donde se habla.

Al instalar, cada una se copia encima de la común del mismo nombre (src/app/CMakeLists.txt): van solo los
archivos que cambian, y los gráficos y las imágenes salen de la otra.

    python3 tools/generar/plantillas-conferencias.py
"""
import json
import shutil
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[2]
ESCENARIOS = ("conferencia", "panel", "webinar", "lanzamiento")
# Los nombres con los que la ventana las busca, en su idioma: Conferencias.qml y trabajo/Auspiciantes.qml.
NOMBRES = {"es": {"pdf": "Láminas", "programa": "Programa", "auspiciantes": "Auspiciantes", "pregunta": "Pregunta"},
           "en": {"pdf": "Slides", "programa": "Programme", "auspiciantes": "Sponsors", "pregunta": "Question"}}


def grafico(nombre, cual, rect, ancho, alto):
    return {"id": "ba_grafico", "name": nombre, "rect": rect, "settings": {"grafico": cual, "ancho": ancho, "alto": alto},
            "visible": True, "volume": 1.0, "muted": False}


def escenas(app, n):
    for s in app["scenes"]:
        if s["name"] == "PDF":
            s["name"] = n["pdf"]
        fuentes = s["sources"]
        # Donde hay una placa de título se puede hablar: ahí se muestra también la pregunta. Vacía hasta que se elige una.
        placa = next((i for i, f in enumerate(fuentes) if f["settings"].get("grafico") == "placa-titulo"), None)
        if placa is not None:
            fuentes.insert(placa + 1, grafico(n["pregunta"], "pregunta", [0.4, 0.5, 1120 / 1920, 380 / 1080], 1120, 380))
    lleno = [0, 0, 1, 1]
    app["scenes"] += [{"name": n[k], "folder": "", "sources": [grafico(f"{n[k]} 1", f"plugin-cartelera-{k}", lleno, 1920, 1080)]}
                      for k in ("programa", "auspiciantes")]
    return app


def escribir(archivo, datos):
    archivo.write_text(json.dumps(datos, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


def main():
    for idioma, n in NOMBRES.items():
        destino = RAIZ / "versiones/conferencias/plantillas" / idioma
        shutil.rmtree(destino, ignore_errors=True)
        for madre in sorted((RAIZ / "assets/demo" / idioma).iterdir()):
            conf = madre / "configuracion.json"
            datos = json.loads(conf.read_text(encoding="utf-8")) if conf.is_file() else {}
            if datos.get("plantillaDatos", {}).get("escenario") not in ESCENARIOS:
                continue
            dest = destino / madre.name
            (dest / "Config").mkdir(parents=True)
            datos.pop("generada", None)  # esa marca es de las de assets/demo, que se borran al regenerar
            escribir(dest / "configuracion.json", datos)
            escribir(dest / "Config/app.json", escenas(json.loads((madre / "Config/app.json").read_text(encoding="utf-8")), n))
            escribir(dest / "Config/plugins.json", {"activos": ["cartelera"]})
            for evento in (madre / "Eventos").iterdir():
                suyo = dest / "Eventos" / evento.name
                suyo.mkdir(parents=True)
                guion = json.loads((evento / "evento.json").read_text(encoding="utf-8"))
                escribir(suyo / "evento.json", {**guion, "bloques": []})
                escribir(suyo / "padron.json", {"gente": []})
            print(dest.relative_to(RAIZ))


if __name__ == "__main__":
    main()

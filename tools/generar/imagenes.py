#!/usr/bin/env python3
"""Las ilustraciones de las versiones: documenta los pedidos con que se hicieron y hace otras del mismo estilo.

Los pedidos están en assets/imagenes/pedidos.json. Se cambian ahí y se corre esto:

  tools/generar/imagenes.py                      escribe docs/IMAGE-PROMPTS.md (y .es.md), y los de cada versión
  tools/generar/imagenes.py Maestros recreo      hace una imagen; sin nombre, todas las que falten de ese sistema

Para hacer imágenes hace falta una clave de Google AI Studio en GEMINI_API_KEY; se cobran. Quedan en build/imagenes/ y no
se pisa ninguna. `tests/test_imagenes.py` revisa que los documentos estén al día.
"""
import base64
import json
import os
import pathlib
import sys
import urllib.request

RAIZ = pathlib.Path(__file__).resolve().parents[2]
P = json.loads((RAIZ / "assets/imagenes/pedidos.json").read_text(encoding="utf-8"))
SALIDA = RAIZ / "build/imagenes"
URL = "https://generativelanguage.googleapis.com/v1beta/interactions"
VERSIONES = {v["interfaz"]: (f.parent, v) for f in sorted(RAIZ.glob("versiones/*/version.json"))
             if (v := json.loads(f.read_text(encoding="utf-8"))).get("interfaz") in P["sistemas"]}

T = {
    "en": {
        "titulo": "Image prompts",
        "intro": "The illustrations of {de} were made with an image model. These are the prompts, complete, to repeat them "
                 "or to make others in the same style. All the people are invented.",
        "datos": "Written by `tools/generar/imagenes.py` of Broadcast Appliance from `assets/imagenes/pedidos.json`: do not edit it here.",
        "como": "How they were made",
        "pasos": "1. **Cover.** The first theme, from text alone, with `{primera}` at 2K.\n"
                 "2. **Retouch**, where there is one: the cover again, with itself as the reference, with `{derivada}`. The retouched picture is the one in the program.\n"
                 "3. **Themes and template cards.** With `{derivada}` and the finished cover as the reference, so that they match.\n\n"
                 "The same prompt never gives exactly the same picture twice.",
        "sin": "Pictures with no prompt of their own:\n\n"
               "- The loading picture (`carga.jpg`) is a crop of the cover.\n"
               "- The cameras in the screenshots are crops of the covers and the cards, except the ones under “Demo pictures”.\n"
               "- The models are the ones the script uses by default. No record was kept of each request.",
        "portada": "Cover", "retoque": "Retouch of the cover", "tema": "Theme", "tarjeta": "Card", "demo": "Demo picture",
        "archivo": "File", "modelo": "Model", "tam": "Size", "ref": "Reference", "nada": "none", "la": "the cover ({0})",
        "primera": "the first version of the cover", "uso": "Used for", "solo": "only in the screenshots",
    },
    "es": {
        "titulo": "Los prompts de las imágenes",
        "intro": "Las ilustraciones de {de} se hicieron con un modelo de imágenes. Estos son los prompts, completos, para "
                 "repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.",
        "datos": "Lo escribe `tools/generar/imagenes.py` de Broadcast Appliance con `assets/imagenes/pedidos.json`: no se edita acá.",
        "como": "Cómo se hicieron",
        "pasos": "1. **Portada.** El primer tema, solo con texto, con `{primera}` a 2K.\n"
                 "2. **Retoque**, donde lo hay: la portada otra vez, con ella misma de referencia, con `{derivada}`. La retocada es la que está en el programa.\n"
                 "3. **Temas y tarjetas de las plantillas.** Con `{derivada}` y la portada terminada de referencia, para que combinen.\n\n"
                 "El mismo prompt nunca da dos veces la misma imagen.",
        "sin": "Imágenes sin prompt propio:\n\n"
               "- La de carga (`carga.jpg`) es un recorte de la portada.\n"
               "- Las cámaras de las capturas son recortes de las portadas y las tarjetas, salvo las de «Imagen de demostración».\n"
               "- Los modelos son los que el script usa si no se le dice otro. No se guardó un registro de cada pedido.",
        "portada": "Portada", "retoque": "Retoque de la portada", "tema": "Tema", "tarjeta": "Tarjeta", "demo": "Imagen de demostración",
        "archivo": "Archivo", "modelo": "Modelo", "tam": "Tamaño", "ref": "Referencia", "nada": "ninguna", "la": "la portada ({0})",
        "primera": "la primera versión de la portada", "uso": "Se usó para", "solo": "solo en las capturas",
    },
}


def trabajos(sistema):
    """[{clase, nombre, archivo, modelo, forma, tam, referencia, pedido}], en el orden en que se hacen."""
    s = P["sistemas"][sistema]
    forma = "21:9" if sistema in P["anchas"] else "9:16"
    primero, *otros = s["temas"]
    pro, derivada = P["modelos"]["primera"], P["modelos"]["derivada"]
    luz = lambda t: "Palette and light: " + s["temas"][t] + "."  # noqa: E731
    r = [dict(clase="portada", nombre=primero, archivo=f"{primero}.jpg", modelo=pro, forma=forma, tam="2K", referencia="",
              pedido=[s["estilo"], P["estilo"], P["ancha" if forma == "21:9" else "alta"], "Scene: " + s["escena"], luz(primero)])]
    if "retoque" in s:
        r.append(dict(clase="retoque", nombre=f"{primero}-retoque", archivo=f"{primero}.jpg", modelo=derivada, forma=forma, tam="2K",
                      referencia=primero, pedido=[P["retoque"] + " " + s["retoque"]]))
    final = r[-1]["nombre"]
    r += [dict(clase="tema", nombre=t, archivo=f"{t}.jpg", modelo=derivada, forma=forma, tam="2K", referencia=final,
               pedido=[P["tema"], luz(t)]) for t in otros]
    r += [dict(clase="tarjeta", nombre=f"plantilla-{k}", archivo=f"plantilla-{k}.jpg", modelo=derivada, forma="21:9", tam="1K",
               referencia=final, pedido=[P["tarjeta"], s["estilo"], P["estilo"], "Scene: " + v]) for k, v in s["tarjetas"].items()]
    r += [dict(clase="demo", nombre=d["nombre"], archivo="", modelo=derivada, forma="16:9", tam=d["tam"], referencia=final, usa=d["usa"],
               pedido=[d["pedido"]]) for d in s.get("demos", [])]
    return r


def seccion(sistema, idioma, nivel):
    t, i, r = T[idioma], ["en", "es"].index(idioma), []
    if nota := P["sistemas"][sistema].get("nota"):
        r.append(nota.split("|")[i])
    for x in trabajos(sistema):
        ref = t["nada"] if not x["referencia"] else t["primera"] if x["clase"] == "retoque" else t["la"].format(x["referencia"].removesuffix("-retoque"))
        donde = f"`src/app/qml/interfaces/inicio/{sistema}/{x['archivo']}`" if x["archivo"] else t["solo"]
        datos = [f"- {t['archivo']}: {donde}", f"- {t['modelo']}: `{x['modelo']}`. {t['tam']}: {x['forma']}, {x['tam']}. {t['ref']}: {ref}."]
        if "usa" in x:
            datos.append(f"- {t['uso']}: {x['usa'].split('|')[i]}.")
        nombre = x["nombre"].removesuffix("-retoque").removeprefix("plantilla-")
        r += [f"{'#' * nivel} {t[x['clase']]}: {nombre}", "\n".join(datos), "```text\n" + "\n\n".join(x["pedido"]) + "\n```"]
    return "\n\n".join(r)


def documentos():
    """{ruta: texto}: el de los diez juntos y el de cada versión, en los dos idiomas."""
    r = {}
    for idioma, sufijo in (("en", ".md"), ("es", ".es.md")):
        t = T[idioma]
        otro = "**English** · [Español](IMAGE-PROMPTS.es.md)" if idioma == "en" else "[English](IMAGE-PROMPTS.md) · **Español**"

        def armar(de, cuerpo):
            return "\n\n".join([otro, "# " + t["titulo"], t["intro"].format(de=de), t["datos"], "## " + t["como"],
                                t["pasos"].format(**P["modelos"]), t["sin"], cuerpo]) + "\n"

        todos = []
        for sistema, (carpeta, v) in VERSIONES.items():
            nombre = v["paquete"]
            todos.append(f"## {nombre}\n\n" + seccion(sistema, idioma, 3))
            r[carpeta / f"docs/IMAGE-PROMPTS{sufijo}"] = armar(nombre, f"## {nombre}\n\n" + seccion(sistema, idioma, 3))
        r[RAIZ / f"docs/IMAGE-PROMPTS{sufijo}"] = armar("the ten systems" if idioma == "en" else "los diez sistemas", "\n\n".join(todos))
    return r


def pedir(x, referencia):
    entrada = [{"type": "text", "text": "\n\n".join(x["pedido"])}]
    if referencia:
        entrada.append({"type": "image", "mime_type": "image/png", "data": base64.b64encode(referencia.read_bytes()).decode()})
    cuerpo = {"model": x["modelo"], "input": entrada, "response_format": {
        "type": "image", "mime_type": "image/png", "aspect_ratio": x["forma"], "image_size": x["tam"]}}
    r = urllib.request.Request(URL, json.dumps(cuerpo).encode(),
                               {"Content-Type": "application/json", "x-goog-api-key": os.environ["GEMINI_API_KEY"]})
    with urllib.request.urlopen(r, timeout=300) as f:
        pendientes = [json.load(f)]
    while pendientes:  # el primer bloque de imagen, esté donde esté
        d = pendientes.pop(0)
        if isinstance(d, dict):
            if d.get("data") and (d.get("type") == "image" or str(d.get("mime_type", "")).startswith("image/")):
                return base64.b64decode(d["data"])
            d = list(d.values())
        if isinstance(d, list):
            pendientes = d + pendientes
    sys.exit("La respuesta no trajo imagen")


def main():
    if len(sys.argv) == 1:
        for ruta, texto in documentos().items():
            ruta.parent.mkdir(parents=True, exist_ok=True)
            ruta.write_text(texto, encoding="utf-8")
            print(ruta.relative_to(RAIZ))
        return
    sistema, solo = sys.argv[1], sys.argv[2:]
    for x in trabajos(sistema):
        f = SALIDA / sistema / f"{x['nombre']}.png"
        if f.is_file() or (solo and x["nombre"] not in solo):
            continue
        referencia = f.with_name(x["referencia"] + ".png") if x["referencia"] else None
        if referencia and not referencia.is_file():
            sys.exit(f"Primero hay que hacer {x['referencia']}")
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(pedir(x, referencia))
        print(f.relative_to(RAIZ))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Las imágenes de los README: la portada de la organización y la de cada versión.

  tools/generar/portadas_github.py                 todas
  tools/generar/portadas_github.py maestros        las de esa versión
  tools/generar/portadas_github.py portada         las de la organización

Escribe en versiones/<id>/docs/art/<idioma>/ y en versiones/portada/. Compone lo que ya está en el repositorio: las
ilustraciones y las letras de src/app/qml/interfaces/inicio/, los colores de versiones/<id>/web/tema.css, las capturas
de versiones/<id>/docs/screenshots/ y las frases de versiones/portada/tarjetas.json. No dibuja pantallas inventadas.

Necesita Pillow, ffmpeg y un Chrome o Chromium (en CHROME_BIN si no está en el PATH).
"""
import html
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

RAIZ = pathlib.Path(__file__).resolve().parents[2]
VERSIONES = RAIZ / "versiones"
PORTADA = VERSIONES / "portada"
INICIO = RAIZ / "src/app/qml/interfaces/inicio"
ICONOS = VERSIONES / "plantilla/iconos"
CHROME = os.environ.get("CHROME_BIN") or next(filter(None, map(shutil.which, ("google-chrome", "chromium", "chrome"))), "")
TARJETAS = json.loads((PORTADA / "tarjetas.json").read_text(encoding="utf-8"))
IDIOMAS = ("en", "es")
# Dónde está la acción en las ilustraciones anchas, en % desde la izquierda.
RECORTE = {"asambleas": 90, "creadores": 77, "deportes": 81, "gobierno": 95}
LIBRE = {"en": "Free software", "es": "Software libre"}
PASOS = {
    "en": [("Loading", "It opens straight to your job"), ("Start", "Pick a template, or something you saved"),
           ("Work", "What people see, and your tools beside it"), ("Looks", "Four themes, one click")],
    "es": [("Abre", "Va directo a lo tuyo"), ("Inicio", "Elegís una plantilla o algo que guardaste"),
           ("Trabajo", "Lo que se ve, y tus herramientas al lado"), ("Temas", "Cuatro aspectos, un clic")],
}


class Version:
    def __init__(self, ident: str):
        self.id = ident
        self.dir = VERSIONES / ident
        v = json.loads((self.dir / "version.json").read_text(encoding="utf-8"))
        self.nombre, self.interfaz, self.plantillas = v["nombre"], v["interfaz"], v["plantillas"]
        self.repo = v["repositorio"].split("/")[1]
        self.frases = TARJETAS[ident]
        css = (self.dir / "web/tema.css").read_text(encoding="utf-8")
        self.letras = re.findall(r'font-family: "(\w+)"; src: url\("letras/([^"]+)"\); font-weight: ([\d ]+)', css)
        raiz = css[css.index(":root, html"):].split("}", 1)[0]
        self.c = dict(re.findall(r"--([\w-]+): (#[0-9a-fA-F]{6})", raiz))
        self.arte = INICIO / self.interfaz
        self.tema = re.search(r'data-tema="(\w+)"', raiz)[1]

    def lema(self, idioma: str) -> str:
        return (self.dir / f"lectura.{idioma}.md").read_text(encoding="utf-8").split("\n", 1)[0]

    def captura(self, cual: str, idioma: str) -> str:
        return (self.dir / f"docs/screenshots/{idioma}/{cual}.jpg").as_uri()

    def ilustracion(self) -> tuple[str, str]:
        """La del primer tema y de dónde recortarla: las anchas tienen la escena a la derecha; las altas, abajo."""
        f = self.arte / f"{self.tema}.jpg"
        ancho, alto = Image.open(f).size
        return f.as_uri(), f"{RECORTE.get(self.id, 100)}% 50%" if ancho > alto else "50% 100%"

    def css(self) -> str:
        caras = "".join(f'@font-face{{font-family:"{n}";src:url("{(INICIO / a).as_uri()}");font-weight:{p}}}' for n, a, p in self.letras)
        variables = "".join(f"--{k}:{v};" for k, v in self.c.items())
        return caras + f":root{{{variables}}}"


BASE = """*{box-sizing:border-box;margin:0}html,body{background:transparent;overflow:hidden}
body{font-family:Texto;-webkit-font-smoothing:antialiased}h1,h2{font-family:Titulo;letter-spacing:-.01em;line-height:1.02}"""


def foto(css: str, cuerpo: str, ancho: int, alto: int, salida: pathlib.Path, escala: float = 1, calidad: int = 86) -> pathlib.Path:
    """El HTML a imagen, con el fondo transparente. .webp o .png según la extensión."""
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t)
        (t / "p.html").write_text(f"<!doctype html><meta charset=utf-8><style>{BASE}{css}</style>{cuerpo}", encoding="utf-8")
        subprocess.run([CHROME, "--headless", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files",
                        "--default-background-color=00000000", f"--force-device-scale-factor={escala}", f"--user-data-dir={t / 'u'}",
                        f"--window-size={max(ancho, 600)},{alto + 300}", "--virtual-time-budget=4000", f"--screenshot={t / 'p.png'}", (t / "p.html").as_uri()],
                       check=True, capture_output=True, timeout=120)
        im = Image.open(t / "p.png").crop((0, 0, round(ancho * escala), round(alto * escala)))  # Chrome no achica la ventana todo lo que se le pide
    salida.parent.mkdir(parents=True, exist_ok=True)
    if salida.suffix == ".webp":
        im.save(salida, quality=calidad, method=6)
    else:
        im.save(salida)
    return salida


def encabezado(v: Version, idioma: str) -> None:
    """La franja de arriba del README: el nombre, el lema y la ilustración, como la pantalla de carga."""
    url, donde = v.ilustracion()
    css = v.css() + f"""
    .m{{width:1720px;height:700px;border-radius:36px;overflow:hidden;display:flex;background:var(--principal);color:var(--sobre-principal)}}
    .i{{width:880px;padding:0 40px 0 84px;display:flex;flex-direction:column;justify-content:center}}
    h1{{font-size:{min(128, 1180 // len(v.nombre))}px}} .r{{width:96px;height:10px;border-radius:5px;background:var(--acento);margin:30px 0 34px}}
    p{{font-size:41px;line-height:1.32;text-wrap:balance}} small{{font-size:26px;opacity:.82;margin-top:44px}}
    .d{{flex:1;background:url("{url}") {donde}/cover}}"""
    foto(css, f'<div class=m><div class=i><h1>{v.nombre}</h1><div class=r></div><p>{html.escape(v.lema(idioma))}</p>'
              f'<small>Windows · macOS · {LIBRE[idioma]}</small></div><div class=d></div></div>', 1720, 700, v.dir / f"docs/art/{idioma}/hero.webp")


def en_uso(v: Version, idioma: str) -> None:
    """La pantalla de trabajo y, al lado, la página que abre el público."""
    css = v.css() + f"""
    .m{{width:2000px;height:900px;border-radius:36px;background:var(--principal);position:relative;overflow:hidden}}
    .m div{{position:absolute;border-radius:18px;background-size:cover;background-repeat:no-repeat;background-position:50% 0;box-shadow:0 24px 60px rgb(0 0 0/.35)}}
    .t{{left:64px;top:64px;width:1280px;height:772px;background-image:url("{v.captura('work', idioma)}")}}
    .p{{right:64px;top:120px;width:528px;height:660px;background-size:100% auto;background-image:url("{v.captura('page', idioma)}")}}"""
    foto(css, "<div class=m><div class=t></div><div class=p></div></div>", 2000, 900, v.dir / f"docs/art/{idioma}/in-use.webp")


def aspectos(v: Version, idioma: str) -> None:
    css = f'.m{{width:1700px;height:1025px;border-radius:28px;background:url("{v.captura("themes", idioma)}") 0 0/cover}}'
    foto(css, "<div class=m></div>", 1700, 1025, v.dir / f"docs/art/{idioma}/themes.webp")


def plantillas(v: Version) -> None:
    for p in v.plantillas:
        css = f'.m{{width:800px;height:400px;border-radius:20px;background:url("{(v.arte / f"plantilla-{p}.jpg").as_uri()}") 50% 40%/cover}}'
        foto(css, "<div class=m></div>", 800, 400, v.dir / f"docs/art/templates/{p}.webp", calidad=82)


def iconos(de: pathlib.Path, destino: pathlib.Path, fondo: str, trazos: str) -> None:
    """Los que piden las lecturas de `de`, en una ficha con esos colores."""
    shutil.rmtree(destino, ignore_errors=True)
    destino.mkdir(parents=True)
    pedidos = set()
    for idioma in IDIOMAS:
        pedidos |= set(re.findall(r"^- \(([\w-]+)\) \*\*", (de / f"lectura.{idioma}.md").read_text(encoding="utf-8"), re.M))
    for nombre in sorted(pedidos):
        trazo = re.sub(r"\s+", " ", re.search(r"<svg[^>]*>(.*)</svg>", (ICONOS / f"{nombre}.svg").read_text(encoding="utf-8"), re.S)[1]).strip()
        (destino / f"{nombre}.svg").write_text(
            f'<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><rect width="40" height="40" rx="11" fill="{fondo}"/>'
            f'<g transform="translate(9 9) scale(.9167)" fill="none" stroke="{trazos}" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" '
            f'color="{trazos}">{trazo}</g></svg>\n', encoding="utf-8")


# --- los GIF ---------------------------------------------------------------------------------------------------------

def cuadro(v: Version, idioma: str, paso: int, carga: float, tira: str, salida: pathlib.Path) -> pathlib.Path:
    """Un cuadro de 1080 × 720: la captura en una ventana sobre el color de la versión, y abajo qué se está viendo."""
    cual = ("splash", "start", "work", "themes")[paso]
    alto = 612
    ancho = round(alto * (1440 / 840 if cual == "splash" else 1700 / 1025))
    # La captura de la carga trae la barra por la mitad: se tapa y se dibuja en `carga`.
    barra = (f'<div style="position:absolute;left:5%;top:62.9%;width:45.5%;height:1.45%;background:var(--principal)"><div style="height:100%;border-radius:9px;'
             f'background:color-mix(in srgb,var(--acento) 30%,var(--principal))"><div style="height:100%;border-radius:9px;width:{carga * 100}%;'
             f'background:var(--acento)"></div></div></div>') if cual == "splash" else ""
    css = v.css() + f"""
    .m{{width:1080px;height:720px;position:relative;background:color-mix(in srgb,var(--principal) 82%,#000);color:#fff}}
    .v{{position:absolute;top:24px;left:{(1080 - ancho) // 2}px;width:{ancho}px;height:{alto}px;border-radius:12px;overflow:hidden;
        background:url("{v.captura(cual, idioma)}") 0 0/100% 100%}}
    .b{{position:absolute;left:34px;right:34px;bottom:0;height:84px;display:flex;align-items:center;gap:20px}}
    h2{{font-size:38px;white-space:nowrap}} .b p{{font-size:23px;flex:1;opacity:.92}} .k{{display:flex;gap:9px}} .k i{{width:13px;height:13px;border-radius:9px;background:#fff;opacity:.35}}
    .k i.x{{opacity:1;width:32px}}"""
    texto = v.frases[idioma]["para"] if tira == "todas" else PASOS[idioma][paso][1]
    n, x = (len(TARJETAS), list(TARJETAS).index(v.id)) if tira == "todas" else (4, paso)
    puntos = "".join(f"<i{' class=x' if i == x else ''}></i>" for i in range(n))
    return foto(css, f'<div class=m><div class=v>{barra}</div><div class=b><h2>{v.nombre}</h2><p>{html.escape(texto)}</p><div class=k>{puntos}</div></div></div>',
                1080, 720, salida)


def gif(cuadros: list[tuple[pathlib.Path, float]], salida: pathlib.Path, ancho: int = 1080) -> None:
    """Cada cuadro con su propia paleta: son capturas muy distintas y una sola las arruina."""
    listos = []
    for f, _ in cuadros:
        chico = f.with_suffix(".pal.png")
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(f), "-filter_complex",
                        f"scale={ancho}:-1:flags=lanczos,format=rgb24,split[a][b];[a]palettegen=max_colors=255:reserve_transparent=0[p];[b][p]paletteuse=dither=bayer:bayer_scale=4",
                        "-pix_fmt", "pal8", str(chico)], check=True)
        listos.append(Image.open(chico))
    salida.parent.mkdir(parents=True, exist_ok=True)
    listos[0].save(salida, save_all=True, append_images=listos[1:], duration=[round(s * 1000) for _, s in cuadros], loop=0, optimize=False)


def recorrido(v: Version, idioma: str, tmp: pathlib.Path) -> None:
    pasos = [(0, .1, .35), (0, .4, .35), (0, .75, .35), (0, 1, .5), (1, 0, 2.6), (2, 0, 3.4), (3, 0, 2.6)]
    gif([(cuadro(v, idioma, p, c, "una", tmp / f"{v.id}-{idioma}-{i}.png"), s) for i, (p, c, s) in enumerate(pasos)], v.dir / f"docs/art/{idioma}/tour.gif")


# --- la organización -------------------------------------------------------------------------------------------------

def tarjeta(v: Version, idioma: str) -> None:
    """La imagen de la pantalla de carga con el nombre, para quién es y qué resuelve."""
    f = v.frases[idioma]
    css = v.css() + f"""
    .m{{width:1000px;height:560px;border-radius:32px;overflow:hidden;display:flex;background:var(--principal);color:var(--sobre-principal)}}
    .i{{width:570px;padding:46px 30px 42px 50px;display:flex;flex-direction:column}} h2{{font-size:74px}}
    .r{{width:64px;height:7px;border-radius:4px;background:var(--acento);margin:20px 0 22px}} b{{font-size:31px;line-height:1.25}}
    p{{font-size:29px;line-height:1.33;margin-top:12px;flex:1}}
    span{{align-self:flex-start;background:var(--acento);color:var(--sobre-acento);font-weight:700;font-size:25px;border-radius:40px;padding:11px 26px}}
    .d{{flex:1;background:url("{(v.arte / 'carga.jpg').as_uri()}") 50% 60%/cover}}"""
    foto(css, f'<div class=m><div class=i><h2>{v.nombre}</h2><div class=r></div><b>{html.escape(f["para"])}</b><p>{html.escape(f["que"])}</p>'
              f'<span>{html.escape(f["boton"])} →</span></div><div class=d></div></div>', 1000, 560, PORTADA / f"cards/{idioma}/{v.repo}.webp")


def ficha(v: Version) -> None:
    """La chica, para la fila «la familia» al pie de cada README."""
    css = v.css() + f"""
    .m{{width:360px;height:200px;border-radius:22px;overflow:hidden;background:url("{(v.arte / 'carga.jpg').as_uri()}") 50% 62%/100% auto;position:relative}}
    h2{{position:absolute;left:0;right:0;bottom:0;height:68px;background:var(--principal);display:flex;align-items:center;justify-content:center;color:var(--sobre-principal);font-size:38px}}"""
    foto(css, f"<div class=m><h2>{v.nombre}</h2></div>", 360, 200, VERSIONES / f"plantilla/familia/{v.repo}.webp", calidad=80)


def portada(todas: list[Version], idioma: str, tmp: pathlib.Path) -> None:
    f = TARJETAS_PORTADA[idioma]
    letras = "".join(f'@font-face{{font-family:"{n}";src:url("{(INICIO / a).as_uri()}");font-weight:{p}}}'
                     for n, a, p in (("Titulo", "Sora-Bold.ttf", "1 999"), ("Texto", "Figtree-Regular.ttf", "400")))
    for hora, tinta in (("noche", "#fff"), ("dia", "#1b2338")):
        arte = PORTADA / f"arte/pueblo-{hora}.jpg"
        if not arte.is_file():
            continue
        css = letras + f"""
        .m{{width:1980px;height:840px;border-radius:40px;overflow:hidden;background:url("{arte.as_uri()}") 50% 100%/cover;color:{tinta};text-align:center;padding-top:70px}}
        h1{{font-size:112px}} p{{font-size:44px;margin-top:22px}}"""
        foto(css, f'<div class=m><h1>Broadcast Appliance</h1><p>{html.escape(f)}</p></div>', 1980, 840, PORTADA / f"art/{idioma}/hero-{'dark' if hora == 'noche' else 'light'}.webp", calidad=88)
    cuadros = []
    for v in todas:
        for i, (p, c, s) in enumerate([(0, .35, .6), (0, 1, .6), (1, 0, 1.6), (2, 0, 2.2)]):
            cuadros.append((cuadro(v, idioma, p, c, "todas", tmp / f"p-{v.id}-{idioma}-{i}.png"), s))
    gif(cuadros, PORTADA / f"art/{idioma}/tour.gif", 960)


TARJETAS_PORTADA = TARJETAS.pop("portada")


def main() -> int:
    pedidas = sys.argv[1:]
    if malas := set(pedidas) - set(TARJETAS) - {"portada"}:
        sys.exit(f"No existen: {', '.join(sorted(malas))}")
    todas = [Version(i) for i in TARJETAS]
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(4) as cola:
        tmp, tareas = pathlib.Path(t), []
        for v in todas:
            if pedidas and v.id not in pedidas:
                continue
            tareas += [cola.submit(iconos, v.dir, v.dir / "docs/art/icons", v.c["principal"], v.c["sobre-principal"]), cola.submit(plantillas, v)]
            for i in IDIOMAS:
                tareas += [cola.submit(f, v, i) for f in (encabezado, en_uso, aspectos)] + [cola.submit(recorrido, v, i, tmp)]
        if not pedidas or "portada" in pedidas:
            tareas.append(cola.submit(iconos, PORTADA, PORTADA / "art/icons", "#1b2a4a", "#ff9a4d"))
            tareas += [cola.submit(ficha, v) for v in todas] + [cola.submit(tarjeta, v, i) for v in todas for i in IDIOMAS]
            tareas += [cola.submit(portada, todas, i, tmp) for i in IDIOMAS]
        for x in tareas:
            x.result()
    return 0


if __name__ == "__main__":
    sys.exit(main())

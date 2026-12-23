"""Armar y comprobar la carpeta de respaldo: sin el programa, para poder probarlo solo.

La carpeta queda así:

    respaldo-2026-10-03/
    ├── acta-….html, asistencia-….html, …   copias de lo que se le pasó
    ├── grabaciones/                          solo si se pidió copiarlas
    ├── huellas.txt                           «sha256  archivo», como lo lee `shasum -a 256 -c`
    ├── constancia.html                       para imprimir y firmar junto al acta
    └── comprobar.html                        elegís los archivos y dice si alguno cambió

El CÓDIGO de la constancia es la huella de `huellas.txt`: si cambia un byte de cualquier archivo,
cambia su huella; y si alguien rehace la lista de huellas, deja de coincidir con el código firmado.
"""
from __future__ import annotations

import hashlib
import html
import json
import os
import re
import shutil
import tempfile
from pathlib import Path
from typing import Callable

TROZO = 4 * 1024 * 1024
PROPIOS = ("huellas.txt", "constancia.html", "comprobar.html")

TEXTOS = {
    "es": {
        "titulo": "Constancia del respaldo",
        "intro": "Estos son los archivos de la reunión y la huella de cada uno. La huella se calcula con todo el "
                 "contenido (SHA-256): si cambia una letra o un segundo de video, da otra distinta.",
        "archivo": "Archivo", "tamano": "Tamaño", "huella": "Huella", "codigo": "Código del respaldo",
        "firmar": "Firmen esta hoja junto con el acta. Con el código escrito en papel, nadie puede cambiar un archivo "
                  "después sin que se note.",
        "comprobar": "Para comprobarlo, abran comprobar.html de esta carpeta y elijan los archivos.",
        "aparte": "no está en la carpeta: se guarda aparte", "hecho": "Hecho el", "firma": "Firma y aclaración",
        "c_titulo": "Comprobar el respaldo",
        "c_intro": "Elegí los archivos de la reunión, o arrastralos acá. Se leen en esta computadora: no se mandan a "
                   "ningún lado.",
        "c_elegir": "Elegir archivos", "c_leyendo": "Leyendo…", "c_igual": "Igual que ese día",
        "c_cambio": "Cambió desde ese día", "c_ajeno": "No es de este respaldo", "c_falta": "Sin comprobar",
        "c_codigo": "El código tiene que ser el mismo que está escrito en la constancia firmada:",
        "c_no": "Este navegador no puede comprobarlo. Probá con Chrome, Edge, Firefox o Safari al día.",
        "c_grande": "Es muy grande para comprobarlo acá. Se comprueba desde el programa.",
        "e_nada": "Primero hay que hacer el acta.",
        "e_lugar": "Las grabaciones pesan {} y en el disco quedan {}. Probá sin copiarlas: igual queda su huella.",
        "e_no_es": "En esa carpeta no hay un respaldo.", "e_ocupado": "Todavía está con el pedido anterior.",
    },
    "en": {
        "titulo": "Record of the backup",
        "intro": "These are the files of the meeting and the fingerprint of each one. It is worked out from the whole "
                 "content (SHA-256): change one letter or one second of video and it comes out different.",
        "archivo": "File", "tamano": "Size", "huella": "Fingerprint", "codigo": "Backup code",
        "firmar": "Sign this sheet together with the minutes. With the code written on paper, nobody can change a file "
                  "later without it showing.",
        "comprobar": "To check it, open comprobar.html in this folder and choose the files.",
        "aparte": "not in the folder: kept separately", "hecho": "Made on", "firma": "Signature and name",
        "c_titulo": "Check the backup",
        "c_intro": "Choose the files of the meeting, or drop them here. They are read on this computer: nothing is sent "
                   "anywhere.",
        "c_elegir": "Choose files", "c_leyendo": "Reading…", "c_igual": "Same as that day",
        "c_cambio": "Changed since that day", "c_ajeno": "Not part of this backup", "c_falta": "Not checked",
        "c_codigo": "The code has to be the same as the one on the signed record:",
        "c_no": "This browser can't check it. Try an up-to-date Chrome, Edge, Firefox or Safari.",
        "c_grande": "Too big to check here. Check it from the program.",
        "e_nada": "Make the minutes first.",
        "e_lugar": "The recordings take {} and the disk has {} left. Try without copying them: their fingerprint is kept anyway.",
        "e_no_es": "There is no backup in that folder.", "e_ocupado": "It is still busy with the previous request.",
    },
}


def textos(idioma: str) -> dict:
    return TEXTOS["es" if str(idioma or "es").lower().startswith("es") else "en"]


def huella(ruta: Path, avance: Callable[[int], None] | None = None) -> str:
    h = hashlib.sha256()
    with open(ruta, "rb") as f:
        while trozo := f.read(TROZO):
            h.update(trozo)
            if avance:
                avance(len(trozo))
    return h.hexdigest()


def codigo_de(huellas: str) -> str:
    """El código que se escribe en papel: corto para copiarlo a mano, largo para que no se pueda buscar otro igual."""
    c = hashlib.sha256(huellas.encode("utf-8")).hexdigest()[:32].upper()
    return " ".join(c[i:i + 4] for i in range(0, 32, 4))


def tamano(n: int) -> str:
    for u, por in (("GB", 1 << 30), ("MB", 1 << 20), ("KB", 1 << 10)):
        if n >= por:
            return f"{n / por:.1f} {u}"
    return f"{n} B"


def _escribir(ruta: Path, texto: str) -> None:
    """Entero o nada: un corte de luz no deja una constancia por la mitad."""
    fd, tmp = tempfile.mkstemp(dir=ruta.parent, prefix=".", suffix=".tmp")
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as f:
            f.write(texto)
        os.replace(tmp, ruta)
    except BaseException:
        Path(tmp).unlink(missing_ok=True)
        raise


def _nombre_libre(nombre: str, usados: set[str]) -> str:
    base, ext = os.path.splitext(nombre)
    n, i = nombre, 2
    while n.lower() in usados:
        n, i = f"{base}-{i}{ext}", i + 1
    usados.add(n.lower())
    return n


def juntar(carpeta: str, dia: str, idioma: str = "es") -> list[str]:
    """Lo que hay de esa reunión en su carpeta, tal como está: si el acta se corrigió en Word o se sumó la
    escaneada y firmada («acta-2026-10-03 firmada.pdf»), va esa. Los códigos para votar no van nunca."""
    lista = sorted(p for p in Path(carpeta).iterdir()
                   if p.is_file() and p.name.lower().startswith(("acta-", "asistencia-", "resumen-")) and dia and dia in p.name)
    if not any(p.name.lower().startswith("acta-") for p in lista):
        raise ValueError(textos(idioma)["e_nada"])
    return [str(p) for p in lista]


def armar(carpeta: str, archivos: list[str], grabaciones: list[str] = (), copiar: bool = False, idioma: str = "es",
          cuando: str = "", avisar: Callable[[str, float], None] | None = None) -> dict:
    """Arma la carpeta. Devuelve {carpeta, constancia, codigo, archivos, faltaron}."""
    destino = Path(carpeta)
    propios = [Path(a) for a in archivos if a]
    grabados = [Path(a) for a in grabaciones if a]
    faltaron = [p.name for p in propios + grabados if not p.is_file()]
    propios = [p for p in propios if p.is_file()]
    grabados = [p for p in grabados if p.is_file()]
    if not propios:
        raise ValueError(textos(idioma)["e_nada"])
    destino.mkdir(parents=True, exist_ok=True)

    total = sum(p.stat().st_size for p in propios + grabados) or 1
    if copiar:
        libre = shutil.disk_usage(destino).free
        pesan = sum(p.stat().st_size for p in grabados)
        if pesan + (200 << 20) > libre:
            raise ValueError(textos(idioma)["e_lugar"].format(tamano(pesan), tamano(libre)))
    leido = 0
    lista: list[dict] = []
    usados: set[str] = {n.lower() for n in PROPIOS}
    for p in propios + grabados:
        es_grabacion = p in grabados and p not in propios
        nombre = _nombre_libre(p.name, usados)
        if avisar:
            avisar(p.name, leido / total)

        def sumar(n: int, quien: str = p.name) -> None:
            nonlocal leido
            leido += n
            if avisar:
                avisar(quien, min(1.0, leido / total))

        if not es_grabacion or copiar:
            ruta = destino / ("grabaciones" if es_grabacion else "") / nombre
            ruta.parent.mkdir(exist_ok=True)
            if ruta.resolve() != p.resolve():
                # A un nombre provisorio: si se corta, no queda media grabación con el nombre bueno.
                tmp = ruta.with_name("." + ruta.name + ".tmp")
                shutil.copy2(p, tmp)
                os.replace(tmp, ruta)
            # La huella es la de la COPIA: así también se ve si se copió mal.
            h = huella(ruta, sumar)
            donde = ruta.relative_to(destino).as_posix()
        else:
            h, donde = huella(p, sumar), nombre
        lista.append({"archivo": donde, "huella": h, "bytes": p.stat().st_size, "aparte": es_grabacion and not copiar})

    texto = "".join(f"{x['huella']}  {x['archivo']}\n" for x in lista)
    codigo = codigo_de(texto)
    _escribir(destino / "huellas.txt", texto)
    _escribir(destino / "constancia.html", _constancia(lista, codigo, idioma, cuando))
    _escribir(destino / "comprobar.html", _pagina_comprobar(lista, codigo, idioma))
    return {"carpeta": str(destino), "constancia": str(destino / "constancia.html"), "codigo": codigo,
            "archivos": lista, "faltaron": faltaron}


def comprobar(carpeta: str, grabaciones: list[str] = (), idioma: str = "es",
              avisar: Callable[[str, float], None] | None = None) -> dict:
    """Relee todo. {ok, codigo, iguales, cambiaron, faltan}: lo que se guarda aparte se busca en `grabaciones`."""
    base = Path(carpeta)
    try:
        texto = (base / "huellas.txt").read_text(encoding="utf-8")
    except OSError as e:
        raise ValueError(textos(idioma)["e_no_es"]) from e
    aparte = {Path(g).name.lower(): Path(g) for g in grabaciones if g}
    iguales, cambiaron, faltan = [], [], []
    filas = [m.groups() for m in (re.fullmatch(r"([0-9a-f]{64})  (.+)", f) for f in texto.splitlines()) if m]
    for i, (h, nombre) in enumerate(filas):
        ruta = (base / nombre).resolve()
        if not ruta.is_relative_to(base.resolve()):
            cambiaron.append(nombre)  # una lista retocada para mirar afuera de la carpeta
            continue
        if not ruta.is_file():
            ruta = aparte.get(Path(nombre).name.lower(), ruta)
        if avisar:
            avisar(Path(nombre).name, i / max(1, len(filas)))
        if not ruta.is_file():
            faltan.append(nombre)
        else:
            (iguales if huella(ruta) == h else cambiaron).append(nombre)
    return {"ok": bool(iguales) and not cambiaron and not faltan, "codigo": codigo_de(texto), "iguales": iguales,
            "cambiaron": cambiaron, "faltan": faltan}


_ESTILO = """body{font:12pt/1.5 Georgia,serif;max-width:19cm;margin:1.5cm auto;padding:0 .5cm;color:#111;background:#fff}
h1{font-size:18pt}table{border-collapse:collapse;width:100%;font-size:10pt;margin:1em 0}
td,th{border:1px solid #999;padding:5px 7px;text-align:left;vertical-align:top}
.h{font:8.5pt/1.4 monospace;word-break:break-all}.codigo{font:bold 17pt/1.5 monospace;border:2px solid #111;padding:.3cm .5cm;margin:.6em 0}
tr{page-break-inside:avoid}.firma{display:inline-block;width:6cm;margin:2cm .5cm 0 0;border-top:1px solid #111;padding-top:4px;font-size:10pt}
"""


def _cabeza(titulo: str, idioma: str, estilo: str = "") -> str:
    lengua = "es" if textos(idioma) is TEXTOS["es"] else "en"
    return (f'<!doctype html>\n<html lang="{lengua}"><head><meta charset="utf-8">'
            f'<meta name="viewport" content="width=device-width,initial-scale=1"><title>{html.escape(titulo)}</title>'
            f"<style>{_ESTILO}{estilo}</style></head><body>\n<h1>{html.escape(titulo)}</h1>\n")


def _constancia(lista: list[dict], codigo: str, idioma: str, cuando: str) -> str:
    t, e = textos(idioma), html.escape
    filas = "".join(
        f"<tr><td>{e(x['archivo'])}{'<br><small>' + e(t['aparte']) + '</small>' if x['aparte'] else ''}</td>"
        f"<td>{tamano(x['bytes'])}</td><td class=\"h\">{x['huella']}</td></tr>\n" for x in lista)
    return (_cabeza(t["titulo"], idioma) + (f"<p>{e(t['hecho'])} {e(cuando)}.</p>" if cuando else "") +
            f"<p>{e(t['intro'])}</p>\n<table><tr><th>{e(t['archivo'])}</th><th>{e(t['tamano'])}</th><th>{e(t['huella'])}</th></tr>\n"
            f"{filas}</table>\n<p><b>{e(t['codigo'])}</b></p><div class=\"codigo\">{codigo}</div>\n<p>{e(t['firmar'])}</p>\n"
            f"<p>{e(t['comprobar'])}</p>\n" + f"<span class=\"firma\">{e(t['firma'])}</span>\n" * 2 + "</body></html>\n")


def _pagina_comprobar(lista: list[dict], codigo: str, idioma: str) -> str:
    t = textos(idioma)
    # «<» escapado: un nombre de archivo no puede cerrar el <script>.
    datos = json.dumps({"lista": [{"n": x["archivo"], "h": x["huella"]} for x in lista],
                        "t": {k: v for k, v in t.items() if k.startswith("c_")}}, ensure_ascii=False).replace("<", "\\u003c")
    estilo = ("body{font:17px/1.5 system-ui,sans-serif}#zona{border:2px dashed #777;border-radius:12px;padding:1.4em;text-align:center}"
              "label{display:inline-block;background:#111;color:#fff;border-radius:10px;padding:.7em 1.3em;cursor:pointer}"
              "input{position:absolute;opacity:0;width:1px}input:focus-visible+span{outline:3px solid #06c;outline-offset:6px}"
              "li{margin:.5em 0;overflow-wrap:anywhere}ul{padding:0;list-style:none}b.igual{color:#0a6b2d}b.cambio{color:#b00020}b.ajeno{color:#555}")
    e = html.escape
    return (_cabeza(t["c_titulo"], idioma, estilo) + f"<p>{e(t['c_codigo'])}</p><div class=\"codigo\">{codigo}</div>\n<p>{e(t['c_intro'])}</p>\n"
            f'<div id="zona"><label><input id="archivos" type="file" multiple><span>{e(t["c_elegir"])}</span></label></div>\n'
            '<ul id="lista" aria-live="polite"></ul>\n<script>\nconst D = ' + datos + _GUION + "</script></body></html>\n")


_GUION = r""";
const lista = document.getElementById("lista"), estado = {}, ajenos = [];
const corto = (n) => n.split("/").pop();
function dibujar() {
  lista.textContent = "";
  const fila = (n, clase, texto) => {
    const li = document.createElement("li"), b = document.createElement("b");
    b.className = clase; b.textContent = texto;
    li.append(b, " · " + n); lista.append(li);
  };
  for (const x of D.lista) fila(corto(x.n), ...(estado[x.n] || ["ajeno", D.t.c_falta]));
  for (const n of ajenos) fila(n, "ajeno", D.t.c_ajeno);
}
async function mirar(archivos) {
  if (!(window.crypto && crypto.subtle)) { document.getElementById("zona").textContent = D.t.c_no; return; }
  ajenos.length = 0;
  for (const f of archivos) {
    const x = D.lista.find((y) => corto(y.n) === f.name);
    if (!x) { ajenos.push(f.name); dibujar(); continue; }
    if (f.size > 1.5e9) { estado[x.n] = ["ajeno", D.t.c_grande]; dibujar(); continue; }
    estado[x.n] = ["ajeno", D.t.c_leyendo]; dibujar();
    try {
      const h = await crypto.subtle.digest("SHA-256", await f.arrayBuffer());
      const s = [...new Uint8Array(h)].map((b) => b.toString(16).padStart(2, "0")).join("");
      estado[x.n] = s === x.h ? ["igual", D.t.c_igual] : ["cambio", D.t.c_cambio];
    } catch (e) { estado[x.n] = ["ajeno", D.t.c_grande]; }
    dibujar();
  }
}
document.getElementById("archivos").addEventListener("change", (e) => mirar([...e.target.files]));
addEventListener("dragover", (e) => e.preventDefault());
addEventListener("drop", (e) => { e.preventDefault(); mirar([...e.dataTransfer.files]); });
dibujar();
"""

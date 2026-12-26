"""Armar y comprobar la carpeta de respaldo: sin el programa, para poder probarlo solo.

La carpeta queda así:

    respaldo-2026-10-03/
    ├── acta-….html, asistencia-….html, …   copias de lo que se le pasó
    ├── votaciones-….json                     cada votación como la cerró la urna, con su huella
    ├── grabaciones/                          solo si se pidió copiarlas
    ├── huellas.txt                           «sha256  archivo», como lo lee `shasum -a 256 -c`
    ├── constancia.html                       para imprimir y firmar junto al acta
    └── comprobar.html                        elegís los archivos y saca el código de lo que encuentra

LA ÚNICA VERDAD ES EL PAPEL FIRMADO. El código de la constancia es la huella de la lista de huellas. Al
comprobar no se le cree a la lista de la carpeta: se vuelve a sacar la huella de cada archivo, con eso se
rehace la lista y su código, y ESE se compara con el del papel. Quien cambie un archivo puede retocar
también huellas.txt y la página; lo que no puede es que el código vuelva a dar el firmado.

Una carpeta ya armada no se pisa: su constancia puede estar firmada. Otra vez es otra carpeta («-2»).
"""
from __future__ import annotations

import base64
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
        "titulo": "Constancia del respaldo", "asamblea": "Asamblea {} del {}", "asamblea_sin": "Asamblea del {}",
        "intro": "Estos son los archivos de la reunión y la huella de cada uno. La huella se calcula con todo el "
                 "contenido (SHA-256): si cambia una letra o un segundo de video, da otra distinta.",
        "archivo": "Archivo", "tamano": "Tamaño", "huella": "Huella", "codigo": "Código del respaldo",
        "firmar": "Firmen esta hoja junto con el acta y guárdenla en papel. Con este código, nadie puede cambiar un "
                  "archivo después sin que se note.",
        "comprobar": "Para comprobarlo, abran comprobar.html de esta carpeta, elijan los archivos y escriban este código.",
        "a_mano": "Sin esa página da lo mismo: «shasum -a 256» de cada archivo tiene que dar su huella de esta hoja, y los "
                  "primeros 32 signos de la de huellas.txt son el código.",
        "aparte": "no está en la carpeta: se guarda aparte", "hecho": "Hecho el", "firma": "Firma y aclaración",
        "c_titulo": "Comprobar el respaldo",
        "c_intro": "Elegí todos los archivos de la carpeta, o arrastralos acá. Se leen en esta computadora: no se mandan a "
                   "ningún lado.",
        "c_elegir": "Elegir archivos", "c_leyendo": "Leyendo…", "c_leido": "Leído",
        "c_cambio": "No es el de la lista de la carpeta", "c_ajeno": "No es de este respaldo", "c_falta": "Falta elegirlo",
        "c_sale": "Lo que hay en estos archivos da este código:",
        "c_papel": "Escribí el código que está en la constancia firmada, en el papel",
        "c_compara": "Compará el código con el del papel firmado. Es lo único que vale: lo demás de la carpeta también se puede cambiar.",
        "c_si": "Es el mismo del papel. Los archivos elegidos están igual que el día en que se firmó.",
        "c_si_falta": "Es el mismo del papel. Los que elegiste están igual que ese día. Falta elegir: {}.",
        "c_otro": "NO es el del papel: algo cambió después de firmar.",
        "c_votaciones": "Las votaciones", "c_v_acta": "Su huella es la misma que está escrita en el acta.",
        "c_v_no_acta": "Su huella NO está en el acta.", "c_v_falta_acta": "Elegí también el acta (.html) para ver si su huella es la misma.",
        "c_v_mal": "Este registro se cambió: no da su huella.", "c_v_anulada": "Una votación secreta que se anuló: su reparto no se publica, para que no se sepa quién votó qué.", "c_v_antes": "Antes hubo otra votación que no fue al acta (una consulta, o abierta por error).",
        "c_v_detalle": "Abrió {}, cerró {}. Votaron {} de {}.",
        "e_nada": "Primero hay que hacer el acta.",
        "e_lugar": "Las grabaciones pesan {} y en el disco quedan {}. Probá sin copiarlas: igual queda su huella.",
        "e_no_es": "En esa carpeta no hay un respaldo.", "e_ocupado": "Todavía está con el pedido anterior.",
    },
    "en": {
        "titulo": "Record of the backup", "asamblea": "{} meeting of {}", "asamblea_sin": "Meeting of {}",
        "intro": "These are the files of the meeting and the fingerprint of each one. It is worked out from the whole "
                 "content (SHA-256): change one letter or one second of video and it comes out different.",
        "archivo": "File", "tamano": "Size", "huella": "Fingerprint", "codigo": "Backup code",
        "firmar": "Sign this sheet together with the minutes and keep it on paper. With this code, nobody can change a "
                  "file later without it showing.",
        "comprobar": "To check it, open comprobar.html in this folder, choose the files and type this code.",
        "a_mano": "Without that page it is the same: “shasum -a 256” of each file must give its fingerprint on this sheet, "
                  "and the first 32 characters of the one for huellas.txt are the code.",
        "aparte": "not in the folder: kept separately", "hecho": "Made on", "firma": "Signature and name",
        "c_titulo": "Check the backup",
        "c_intro": "Choose all the files in the folder, or drop them here. They are read on this computer: nothing is sent "
                   "anywhere.",
        "c_elegir": "Choose files", "c_leyendo": "Reading…", "c_leido": "Read",
        "c_cambio": "Not the one on the folder's list", "c_ajeno": "Not part of this backup", "c_falta": "Not chosen yet",
        "c_sale": "What is in these files gives this code:",
        "c_papel": "Type the code from the signed record, on paper",
        "c_compara": "Compare the code with the one on the signed paper. That is the only thing that counts: everything else in the folder can be changed too.",
        "c_si": "Same as on paper. The files you chose are as they were the day it was signed.",
        "c_si_falta": "Same as on paper. The ones you chose are as they were that day. Still to choose: {}.",
        "c_otro": "NOT the one on paper: something changed after signing.",
        "c_votaciones": "The votes", "c_v_acta": "Its fingerprint is the same one written in the minutes.",
        "c_v_no_acta": "Its fingerprint is NOT in the minutes.", "c_v_falta_acta": "Choose the minutes (.html) too, to see if the fingerprint is the same.",
        "c_v_mal": "This record was changed: it does not give its fingerprint.", "c_v_anulada": "A secret vote that was cancelled: its tally is not published, so nobody can tell who voted what.", "c_v_antes": "There was another vote before it that did not go into the minutes (a straw poll, or one opened by mistake).",
        "c_v_detalle": "Opened {}, closed {}. {} of {} voted.",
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


def lista_de(lista: list[tuple[str, str]]) -> str:
    """El texto de huellas.txt, que es lo que lleva el código."""
    return "".join(f"{h}  {n}\n" for h, n in lista)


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


#: Lo que entra además del acta. Se elige con «incluir».
PAPELES = ("asistencia", "resumen", "votaciones")


def juntar(carpeta: str, dia: str, idioma: str = "es", incluir: tuple[str, ...] = PAPELES) -> list[str]:
    """Lo que hay de esa reunión en su carpeta, tal como está: si el acta se corrigió en Word o se sumó la
    escaneada y firmada («acta-2026-10-03 firmada.pdf»), va esa. Los códigos para votar no van nunca."""
    lista = sorted(p for p in Path(carpeta).iterdir()
                   if p.is_file() and p.name.lower().startswith(tuple(f"{q}-" for q in ("acta", *incluir))) and dia and dia in p.name)
    if not any(p.name.lower().startswith("acta-") for p in lista):
        raise ValueError(textos(idioma)["e_nada"])
    return [str(p) for p in lista]


def reunion_de(archivos: list[str]) -> dict:
    """De quién y de cuándo es, según el registro de las votaciones."""
    for a in archivos:
        if Path(a).name.lower().startswith("votaciones-"):
            try:
                d = json.loads(Path(a).read_text(encoding="utf-8"))
                return {k: str(d.get(k) or "") for k in ("entidad", "tipo", "dia")}
            except (OSError, ValueError, AttributeError):
                pass
    return {}


def _otra(carpeta: Path) -> Path:
    n, i = carpeta, 2
    while (n / "huellas.txt").exists():
        n, i = carpeta.with_name(f"{carpeta.name}-{i}"), i + 1
    return n


def armar(carpeta: str, archivos: list[str], grabaciones: list[str] = (), copiar: bool = False, idioma: str = "es",
          cuando: str = "", avisar: Callable[[str, float], None] | None = None, marca: dict | None = None) -> dict:
    """Arma la carpeta. `marca`: {entidad, tipo, dia, color, logo}, para la constancia y la página. Devuelve
    {carpeta, constancia, codigo, archivos, faltaron}."""
    destino = _otra(Path(carpeta))
    marca = {**reunion_de(archivos), **{k: v for k, v in (marca or {}).items() if v}}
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

    texto = lista_de([(x["huella"], x["archivo"]) for x in lista])
    codigo = codigo_de(texto)
    _escribir(destino / "huellas.txt", texto)
    _escribir(destino / "constancia.html", _constancia(lista, codigo, idioma, cuando, marca))
    _escribir(destino / "comprobar.html", _pagina_comprobar(lista, idioma, marca))
    return {"carpeta": str(destino), "constancia": str(destino / "constancia.html"), "codigo": codigo,
            "archivos": lista, "faltaron": faltaron}


def comprobar(carpeta: str, grabaciones: list[str] = (), idioma: str = "es",
              avisar: Callable[[str, float], None] | None = None) -> dict:
    """Relee todo. {ok, codigo, iguales, cambiaron, faltan}. `codigo` sale de los archivos que hay, no de la lista:
    es el que se compara con el papel. De los que faltan se toma la huella anotada: si el código da, era la buena.
    `ok` dice solo que la carpeta coincide con su lista. Lo que se guarda aparte se busca en `grabaciones`."""
    base = Path(carpeta)
    try:
        texto = (base / "huellas.txt").read_text(encoding="utf-8")
    except OSError as e:
        raise ValueError(textos(idioma)["e_no_es"]) from e
    aparte = {Path(g).name.lower(): Path(g) for g in grabaciones if g}
    iguales, cambiaron, faltan, hoy = [], [], [], []
    filas = [m.groups() for m in (re.fullmatch(r"([0-9a-f]{64})  (.+)", f) for f in texto.splitlines()) if m]
    for i, (h, nombre) in enumerate(filas):
        ruta = (base / nombre).resolve()
        if not ruta.is_relative_to(base.resolve()):
            cambiaron.append(nombre)  # una lista retocada para mirar afuera de la carpeta
            hoy.append(("", nombre))
            continue
        if not ruta.is_file():
            ruta = aparte.get(Path(nombre).name.lower(), ruta)
        if avisar:
            avisar(Path(nombre).name, i / max(1, len(filas)))
        if not ruta.is_file():
            faltan.append(nombre)
            hoy.append((h, nombre))
        else:
            es = huella(ruta)
            hoy.append((es, nombre))
            (iguales if es == h else cambiaron).append(nombre)
    return {"carpeta": str(base), "constancia": str(base / "constancia.html"),
            "ok": bool(iguales) and not cambiaron and not faltan, "codigo": codigo_de(lista_de(hoy)), "iguales": iguales,
            "cambiaron": cambiaron, "faltan": faltan}


_ESTILO = """body{font:12pt/1.5 Georgia,serif;max-width:19cm;margin:1.5cm auto;padding:0 .5cm;color:#111;background:#fff}
header{display:flex;align-items:center;gap:.6cm;border-bottom:4px solid var(--color);padding-bottom:.3cm;margin-bottom:.5cm}
header p{margin:0}.logo{max-height:2.2cm;max-width:4.5cm}h1{font-size:18pt;margin:0;color:var(--color)}h2{font-size:14pt}table{border-collapse:collapse;width:100%;font-size:10pt;margin:1em 0}
td,th{border:1px solid #999;padding:5px 7px;text-align:left;vertical-align:top}
.h{font:8.5pt/1.4 monospace;word-break:break-all}.codigo{font:bold 17pt/1.5 monospace;border:2px solid var(--color);padding:.3cm .5cm;margin:.6em 0}
tr{page-break-inside:avoid}.firma{display:inline-block;width:6cm;margin:2cm .5cm 0 0;border-top:1px solid #111;padding-top:4px;font-size:10pt}
"""


_LOGOS = {".png": "image/png", ".jpg": "image/jpeg", ".jpeg": "image/jpeg", ".webp": "image/webp"}


def _logo(ruta: str) -> str:
    """El logo adentro de la página: la carpeta se abre en cualquier computadora."""
    p = Path(ruta) if ruta else None
    try:
        if p is None or p.suffix.lower() not in _LOGOS or p.stat().st_size > 3 << 20:
            return ""
        return f'<img class="logo" alt="" src="data:{_LOGOS[p.suffix.lower()]};base64,{base64.b64encode(p.read_bytes()).decode()}">'
    except OSError:
        return ""


def _fecha(dia: str, idioma: str) -> str:
    x = dia.split("-")
    return "/".join((x[1], x[2], x[0]) if textos(idioma) is TEXTOS["en"] else (x[2], x[1], x[0])) if len(x) == 3 else dia


def _cabeza(titulo: str, idioma: str, marca: dict, estilo: str = "") -> str:
    t, e = textos(idioma), html.escape
    color = marca.get("color", "")
    color = color if re.fullmatch(r"#[0-9a-fA-F]{6}", color) else "#111111"
    cual = ""
    if marca.get("dia"):
        cuando = _fecha(marca["dia"], idioma)
        cual = t["asamblea"].format(marca["tipo"], cuando) if marca.get("tipo") else t["asamblea_sin"].format(cuando)
    de = " · ".join(x for x in (marca.get("entidad", ""), cual[:1].upper() + cual[1:]) if x)
    return (f'<!doctype html>\n<html lang="{"es" if t is TEXTOS["es"] else "en"}"><head><meta charset="utf-8">'
            f'<meta name="viewport" content="width=device-width,initial-scale=1"><title>{e(titulo)}</title>'
            f"<style>:root{{--color:{color}}}{_ESTILO}{estilo}</style></head><body>\n<header>{_logo(marca.get('logo', ''))}"
            f"<div><h1>{e(titulo)}</h1>{f'<p>{e(de)}</p>' if de else ''}</div></header>\n")


def _constancia(lista: list[dict], codigo: str, idioma: str, cuando: str, marca: dict) -> str:
    t, e = textos(idioma), html.escape
    filas = "".join(
        f"<tr><td>{e(x['archivo'])}{'<br><small>' + e(t['aparte']) + '</small>' if x['aparte'] else ''}</td>"
        f"<td>{tamano(x['bytes'])}</td><td class=\"h\">{x['huella']}</td></tr>\n" for x in lista)
    return (_cabeza(t["titulo"], idioma, marca) + (f"<p>{e(t['hecho'])} {e(cuando)}.</p>" if cuando else "") +
            f"<p>{e(t['intro'])}</p>\n<table><tr><th>{e(t['archivo'])}</th><th>{e(t['tamano'])}</th><th>{e(t['huella'])}</th></tr>\n"
            f"{filas}</table>\n<p><b>{e(t['codigo'])}</b></p><div class=\"codigo\">{codigo}</div>\n<p>{e(t['firmar'])}</p>\n"
            f"<p>{e(t['comprobar'])} {e(t['a_mano'])}</p>\n" + f"<span class=\"firma\">{e(t['firma'])}</span>\n" * 2 + "</body></html>\n")


def _pagina_comprobar(lista: list[dict], idioma: str, marca: dict) -> str:
    """Sin el código escrito en ningún lado: lo saca de los archivos, y se compara con el papel."""
    t, e = textos(idioma), html.escape
    # «<» escapado: un nombre de archivo no puede cerrar el <script>.
    datos = json.dumps({"lista": [{"n": x["archivo"], "h": x["huella"]} for x in lista],
                        "t": {k: v for k, v in t.items() if k.startswith("c_")}}, ensure_ascii=False).replace("<", "\\u003c")
    estilo = ("body{font:17px/1.5 system-ui,sans-serif}#zona{border:2px dashed var(--color);border-radius:12px;padding:1.4em;text-align:center}"
              "label.boton{display:inline-block;background:var(--color);color:#fff;border-radius:10px;padding:.7em 1.3em;cursor:pointer}"
              "#archivos{position:absolute;opacity:0;width:1px}#archivos:focus-visible+span{outline:3px solid #06c;outline-offset:6px}"
              "li{margin:.5em 0;overflow-wrap:anywhere}ul{padding:0;list-style:none}b.mal{color:#b00020}b.bien{color:#0a6b2d}b.nada{color:#555}"
              "#papel{display:block;box-sizing:border-box;width:100%;font:20px monospace;padding:.6em;margin:.3em 0;border:2px solid #555;border-radius:8px;text-transform:uppercase}"
              "#dice{font-weight:bold;font-size:1.15em;padding:.7em 1em;border-radius:10px;color:#fff;background:#0a6b2d}#dice.mal{background:#b00020}")
    return (_cabeza(t["c_titulo"], idioma, marca, estilo) + f"<p>{e(t['c_intro'])}</p>\n"
            f'<div id="zona"><label class="boton"><input id="archivos" type="file" multiple><span>{e(t["c_elegir"])}</span></label></div>\n'
            '<ul id="lista" aria-live="polite"></ul>\n'
            f'<section id="sale" hidden><p>{e(t["c_sale"])}</p><div class="codigo" id="codigo"></div>\n<p>{e(t["c_compara"])}</p>\n'
            f'<label>{e(t["c_papel"])}<input id="papel" autocomplete="off" spellcheck="false"></label>\n<p id="dice" role="status" hidden></p></section>\n'
            f'<section id="votaciones" hidden><h2>{e(t["c_votaciones"])}</h2><ul id="votos"></ul></section>\n'
            '<script>\nconst D = ' + datos + _GUION + "</script></body></html>\n")


_GUION = r""";
const $ = (id) => document.getElementById(id), corto = (n) => n.split("/").pop();
const huellas = {}, leyendo = new Set(), ajenos = [];
let actas = null, registro = null, ficha = 0;
// SHA-256 de a pedazos: una grabación de tres horas no entra en la memoria del navegador.
const K = new Uint32Array(64), H0 = new Uint32Array(8);
{ let n = 2, i = 0; const raiz = (x, p) => { const y = Math.pow(x, 1 / p); return ((y - Math.floor(y)) * 4294967296) | 0; };
  for (; i < 64; ++n) { let primo = true; for (let d = 2; d * d <= n; ++d) if (n % d === 0) { primo = false; break; }
    if (primo) { if (i < 8) H0[i] = raiz(n, 2); K[i++] = raiz(n, 3); } } }
function sha256() {
  const s = H0.slice(), w = new Uint32Array(64), resto = new Uint8Array(64); let q = 0, largo = 0;
  function bloque(b, o) {
    for (let i = 0; i < 16; ++i, o += 4) w[i] = (b[o] << 24) | (b[o + 1] << 16) | (b[o + 2] << 8) | b[o + 3];
    for (let i = 16; i < 64; ++i) { const x = w[i - 15], y = w[i - 2];
      w[i] = (w[i - 16] + ((x >>> 7 | x << 25) ^ (x >>> 18 | x << 14) ^ x >>> 3) + w[i - 7] + ((y >>> 17 | y << 15) ^ (y >>> 19 | y << 13) ^ y >>> 10)) | 0; }
    let a = s[0] | 0, c1 = s[1] | 0, c2 = s[2] | 0, d = s[3] | 0, e = s[4] | 0, f = s[5] | 0, g = s[6] | 0, h = s[7] | 0;
    for (let i = 0; i < 64; ++i) {
      const t1 = (h + ((e >>> 6 | e << 26) ^ (e >>> 11 | e << 21) ^ (e >>> 25 | e << 7)) + (e & f ^ ~e & g) + K[i] + w[i]) | 0;
      const t2 = (((a >>> 2 | a << 30) ^ (a >>> 13 | a << 19) ^ (a >>> 22 | a << 10)) + (a & c1 ^ a & c2 ^ c1 & c2)) | 0;
      h = g; g = f; f = e; e = (d + t1) | 0; d = c2; c2 = c1; c1 = a; a = (t1 + t2) | 0;
    }
    s[0] += a; s[1] += c1; s[2] += c2; s[3] += d; s[4] += e; s[5] += f; s[6] += g; s[7] += h;
  }
  const mas = (b) => { let i = 0; largo += b.length;
    if (q) { while (q < 64 && i < b.length) resto[q++] = b[i++]; if (q === 64) { bloque(resto, 0); q = 0; } }
    for (; i + 64 <= b.length; i += 64) bloque(b, i);
    while (i < b.length) resto[q++] = b[i++]; };
  const fin = () => { const n = largo, cola = new Uint8Array(q < 56 ? 64 - q : 128 - q); cola[0] = 128;
    const v = new DataView(cola.buffer); v.setUint32(cola.length - 8, Math.floor(n / 536870912)); v.setUint32(cola.length - 4, (n * 8) >>> 0); mas(cola);
    return [...s].map((x) => x.toString(16).padStart(8, "0")).join(""); };
  return { mas, fin };
}
const deTexto = (t) => { const h = sha256(); h.mas(new TextEncoder().encode(t)); return h.fin(); };
async function deArchivo(f) {
  const h = sha256();
  for (let i = 0; i < f.size; i += 8388608) h.mas(new Uint8Array(await f.slice(i, i + 8388608).arrayBuffer()));
  return h.fin();
}
const fila = (donde, titulo, clase, texto, mas) => {
  const li = document.createElement("li"), b = document.createElement("b");
  b.className = clase; b.textContent = texto; li.append(titulo + " · ", b);
  if (mas) { const p = document.createElement("div"); p.textContent = mas; li.append(p); }
  donde.append(li);
};
const poner = (t, ...v) => v.reduce((s, x) => s.replace("{}", x), t);
/// Lo que da la carpeta HOY: de cada archivo, la huella recién sacada; de los que no se eligieron, la anotada.
const codigo = () => deTexto(D.lista.map((x) => (huellas[x.n] || x.h) + "  " + x.n + "\n").join("")).slice(0, 32).toUpperCase();
function dibujar() {
  $("lista").textContent = "";
  for (const x of D.lista) {
    const h = huellas[x.n];
    fila($("lista"), corto(x.n), h && h !== x.h ? "mal" : "nada", leyendo.has(x.n) ? D.t.c_leyendo : !h ? D.t.c_falta : h === x.h ? D.t.c_leido : D.t.c_cambio);
  }
  for (const n of ajenos) fila($("lista"), n, "nada", D.t.c_ajeno);
  const hay = Object.keys(huellas).length > 0 && leyendo.size === 0;
  $("sale").hidden = !hay;
  if (hay) {
    const c = codigo(), papel = $("papel").value.replace(/[^0-9a-f]/gi, "").toUpperCase(), faltan = D.lista.filter((x) => !huellas[x.n]).map((x) => corto(x.n));
    $("codigo").textContent = c.match(/.{4}/g).join(" ");
    $("dice").hidden = papel.length < 32;
    $("dice").className = papel === c ? "" : "mal";
    $("dice").textContent = papel !== c ? D.t.c_otro : faltan.length ? poner(D.t.c_si_falta, faltan.join(", ")) : D.t.c_si;
  }
  votos();
}
function votos() {
  $("votaciones").hidden = !registro || registro.length === 0;
  $("votos").textContent = "";
  const antes = new Set([""]);
  for (const v of registro || []) {
    if (v.anulada) { // una secreta anulada va sin su texto: con el reparto se sabría quién votó qué
      fila($("votos"), "—", "nada", D.t.c_v_anulada, "");
      antes.add(v.huella);
      continue;
    }
    const bien = deTexto(String(v.texto)) === v.huella;
    let r = {}; try { r = JSON.parse(v.texto); } catch (e) { /* se dice que no da */ }
    const hora = (ms) => new Date(ms).toLocaleString(document.documentElement.lang, { dateStyle: "short", timeStyle: "short" });
    const enActa = actas === null ? null : actas.includes(v.huella);
    fila($("votos"), r.pregunta || "?", !bien || enActa === false ? "mal" : enActa ? "bien" : "nada",
      !bien ? D.t.c_v_mal : enActa === null ? D.t.c_v_falta_acta : enActa ? D.t.c_v_acta : D.t.c_v_no_acta,
      [poner(D.t.c_v_detalle, hora(r.desdeMs), hora(r.hastaMs), r.votaron, r.presentes), antes.has(r.anterior || "") ? "" : D.t.c_v_antes].join(" "));
    antes.add(v.huella);
  }
}
async function mirar(archivos) {
  const yo = ++ficha;
  ajenos.length = 0;
  for (const f of archivos) {
    const x = D.lista.find((y) => corto(y.n) === f.name);
    if (!x) { if (!["huellas.txt", "constancia.html", "comprobar.html"].includes(f.name)) ajenos.push(f.name); continue; }
    leyendo.add(x.n); dibujar();
    try {
      huellas[x.n] = await deArchivo(f);
      if (/^acta-.*\.html?$/i.test(f.name)) actas = (actas || "") + await f.text();
      if (/^votaciones-.*\.json$/i.test(f.name)) registro = JSON.parse(await f.text()).votaciones || [];
    } catch (e) { if (!huellas[x.n]) ajenos.push(f.name); }
    leyendo.delete(x.n);
    if (yo === ficha) dibujar();
  }
  dibujar();
}
$("archivos").addEventListener("change", (e) => mirar([...e.target.files]));
$("papel").addEventListener("input", dibujar);
addEventListener("dragover", (e) => e.preventDefault());
addEventListener("drop", (e) => { e.preventDefault(); mirar([...e.dataTransfer.files]); });
dibujar();
"""

#!/usr/bin/env python3
"""Ver la página propia de una versión sin abrir el programa.

Sirve versiones/<id>/web/ como lo hace la sala, con un evento de ejemplo
(tests/paginas/<id>.<idioma>.json): los mismos archivos, las mismas direcciones, los textos de
i18n/ y las reglas de reglas.json (lo que no sale y lo que pide la clave). Se lee todo en cada
pedido: se guarda un archivo y se recarga la página.

  tools/web/vista.py deportes                    http://127.0.0.1:8090/evento/portada.html
  tools/web/vista.py reuniones --puerto 8091

En la dirección se elige qué mirar, y se combinan:
  ?idioma=en             en inglés, con el ejemplo en inglés si lo hay
  ?tema=noche            otro tema de la ventana del oficio
  ?estado=proximo        proximo | en_vivo | pausa | terminado
  ?vacio=1               recién instalado: sin nada cargado
  #k=c0de                con la clave del enlace (sin ella, lo que ve cualquiera)

El ejemplo es el estado que publica el programa (docs/funciones/EVENTO-WEB.md) antes de las reglas.
Para que no envejezca, un valor puede ser relativo a ahora: "@hoy", "@hoy+3", "@hoy-7" (el día) y
"@+15m", "@-2h", "@+90s" (el instante, en milisegundos).

--i18n archivo.json suma traducciones que todavía no están en i18n/: [{"contexto", "es", "en"}].
--carpeta dir       los archivos del evento (fotos, docs/<id>.pdf y .jpg); sin ella, hojas de muestra.
"""
import argparse
import datetime
import functools
import html
import http.server
import importlib.util
import json
import mimetypes
import pathlib
import re
import time
import urllib.parse

RAIZ = pathlib.Path(__file__).resolve().parents[2]
WEB = RAIZ / "assets/web"
INICIO = RAIZ / "src/app/qml/interfaces/inicio"
CLAVE = "c0de"
IDIOMAS = [
    {"codigo": "es", "nombre": "Español", "plural": "uno-otro", "respaldo": [], "fuente": True},
    {"codigo": "en", "nombre": "English", "plural": "uno-otro", "respaldo": ["es"], "fuente": False},
]


def version(ident):
    return json.loads((RAIZ / "versiones" / ident / "version.json").read_text(encoding="utf-8"))


def resolver(v, ahora=None):
    """Los «@hoy+3» y «@+15m» del ejemplo."""
    ahora = ahora or datetime.datetime.now()
    if isinstance(v, dict):
        return {k: resolver(x, ahora) for k, x in v.items()}
    if isinstance(v, list):
        return [resolver(x, ahora) for x in v]
    if isinstance(v, str) and v.startswith("@"):
        if m := re.fullmatch(r"@hoy([+-]\d+)?", v):
            return (ahora.date() + datetime.timedelta(days=int(m[1] or 0))).isoformat()
        if m := re.fullmatch(r"@([+-]\d+)([smhd])", v):
            return int(ahora.timestamp() * 1000) + int(m[1]) * {"s": 1000, "m": 60000, "h": 3600000, "d": 86400000}[m[2]]
    return v


def ejemplo(ident, idioma="es"):
    """El estado de ejemplo, como lo arma el programa."""
    f = RAIZ / f"tests/paginas/{ident}.{idioma}.json"
    if not f.is_file():
        f = RAIZ / f"tests/paginas/{ident}.es.json"
    e = {"activo": True, "estado": "proximo", "bajada": "", "huso": "America/Argentina/Buenos_Aires", "seccion": None, "siguiente": None,
         "secciones": [], "pagina": "portada.html", "barra": False, "vivos": [], "aviso": None, "habla": "", "preguntas": [],
         "documentos": [], "oradores": None, "votacion": None, "asistencia": None, "quorum": None, "asamblea": None, "info": {},
         "oficio": None, "tema": "", "participacion": True}
    e.update(resolver(json.loads(f.read_text(encoding="utf-8"))))
    e["idioma"] = idioma
    return e


def vaciar(v, ruta):
    nada = lambda x: [] if isinstance(x, list) else "" if isinstance(x, str) else False if isinstance(x, bool) else 0 if isinstance(x, (int, float)) else None  # noqa: E731
    k, resto = ruta[0], ruta[1:]
    claves = range(len(v)) if k == "*" and isinstance(v, list) else [k] if isinstance(v, dict) and k in v else []
    for c in claves:
        if resto:
            vaciar(v[c], resto)
        else:
            v[c] = nada(v[c])


TECNICO = {"estado", "idioma", "huso", "tema", "color", "barra", "pagina", "aire", "version", "ahoraMs", "participacion", "inscripcion"}


def recortar(ident, estado, privada=False):
    """(lo público, lo reservado), con versiones/<id>/web/reglas.json. Como evento/PaginaPropia.cpp."""
    reglas = json.loads((RAIZ / "versiones" / ident / "web/reglas.json").read_text(encoding="utf-8"))
    publico, reservado = json.loads(json.dumps(estado)), {}
    for ruta in reglas["ocultar"]:
        vaciar(publico, ruta.split("."))
    entero = json.loads(json.dumps(publico))
    for regla in reglas["con_clave"]:
        ruta = regla.split(".") if regla.startswith("oficio.") else regla.split(".")[:1]
        if ruta[0] in publico:
            antes = json.dumps(publico[ruta[0]])
            vaciar(publico, ruta)
            if len(ruta) == 1 or json.dumps(publico[ruta[0]]) != antes:
                reservado[ruta[0]] = entero[ruta[0]]
    if privada:
        for clave in [k for k in publico if k not in TECNICO]:
            reservado.setdefault(clave, publico[clave])
            vaciar(publico, [clave])
        publico["privada"] = True
    return publico, reservado


@functools.lru_cache(maxsize=4)
def catalogo(idioma, extra=()):
    spec = importlib.util.spec_from_file_location("ts_a_json", RAIZ / "tools/i18n/ts-a-json.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    out = mod.leer(RAIZ / f"i18n/ba_{idioma}.ts")
    mensajes = out.setdefault("mensajes", {})
    for archivo in extra:
        for x in json.loads(pathlib.Path(archivo).read_text(encoding="utf-8")):
            if isinstance(x.get(idioma), str):  # los plurales (listas) no son de la página
                mensajes.setdefault(x["contexto"], {})[x["es"]] = x[idioma]
    return out


def muestra(texto, ancho=600, alto=800):
    """Una hoja en blanco con renglones, para los documentos y fotos que el ejemplo no trae."""
    renglones = "".join(f'<rect x="60" y="{y}" width="{ancho - 120 - (y * 7) % 130}" height="10" fill="#c9ced6"/>' for y in range(190, alto - 60, 34))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {ancho} {alto}"><rect width="100%" height="100%" fill="#fff"/>'
            f'<text x="60" y="120" font-family="sans-serif" font-size="34" font-weight="700" fill="#2b313c">{html.escape(texto[:28])}</text>{renglones}</svg>')


class Pedido(http.server.BaseHTTPRequestHandler):
    op = None

    def log_message(self, *a):
        pass

    def mandar(self, cuerpo, tipo="application/json", codigo=200):
        if not isinstance(cuerpo, bytes):
            cuerpo = (cuerpo if isinstance(cuerpo, str) else json.dumps(cuerpo, ensure_ascii=False)).encode()
        self.send_response(codigo)
        self.send_header("Content-Type", tipo + ("; charset=utf-8" if tipo.startswith("text/") else ""))
        self.send_header("Content-Length", str(len(cuerpo)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(cuerpo)

    def archivo(self, raiz, rel):
        f = (raiz / rel).resolve()
        if not f.is_relative_to(raiz.resolve()) or not f.is_file():
            return False
        self.mandar(f.read_bytes(), mimetypes.guess_type(f.name)[0] or "application/octet-stream")
        return True

    def estado(self):
        """El ejemplo, con lo que pide la dirección de la página."""
        de = urllib.parse.urlparse(self.headers.get("Referer") or "")
        q = dict(urllib.parse.parse_qsl(de.query)) | dict(urllib.parse.parse_qsl(urllib.parse.urlparse(self.path).query))
        idioma = "en" if q.get("idioma", self.op.idioma) == "en" else "es"
        e = ejemplo(self.op.version, idioma)
        e["ahoraMs"] = int(time.time() * 1000)
        if q.get("tema"):
            e["tema"] = q["tema"]
        if q.get("estado"):
            e["estado"] = q["estado"]
        if q.get("vacio"):
            for k in ("info", "oficio", "vivos", "documentos", "preguntas", "secciones", "seccion", "siguiente", "asamblea", "votacion", "aviso"):
                e[k] = {} if k == "info" else None if k in ("oficio", "seccion", "siguiente", "asamblea", "votacion", "aviso") else []
        publico, reservado = recortar(self.op.version, e, bool(q.get("privada")))
        reglas = json.loads((RAIZ / "versiones" / self.op.version / "web/reglas.json").read_text(encoding="utf-8"))["con_clave"]
        parte = bool(reservado) and not q.get("privada") and all(x.startswith("oficio.") for x in reglas)
        if e["participacion"]:
            (reservado if reservado and not parte else publico)["publicoUrl"] = "/publico/#k=" + CLAVE
        if reservado:
            publico["parteConClave" if parte else "conClave"] = True
        return publico, reservado

    def do_POST(self):
        """La inscripción: contesta como la sala, sin guardar nada."""
        cuerpo = json.loads(self.rfile.read(int(self.headers.get("Content-Length") or 0)) or b"{}")
        if self.path != "/api/v1/evento/inscripcion":
            return self.mandar("no encontrado\n", "text/plain", 404)
        cual = "" if (self.estado()[0].get("inscripcion") or {}).get("abierta") else "cerrada"
        cual = cual or ("" if str(cuerpo.get("nombre") or "").strip() else "nombre")
        cual = cual or ("" if re.fullmatch(r"[^@\s]+@[^@\s]+\.[^@\s]+", str(cuerpo.get("correo") or "").strip()) else "correo")
        return self.mandar({"ok": not cual, "error_codigo": cual}, codigo=400 if cual else 200)

    def do_GET(self):
        ruta = urllib.parse.unquote(urllib.parse.urlparse(self.path).path)
        propia = RAIZ / "versiones" / self.op.version / "web"
        if ruta == "/":
            return self.archivo(WEB / "evento", "index.html")
        if ruta in ("/evento/", "/evento/portada.html"):
            t = (propia / "portada.html").read_text(encoding="utf-8")
            e = self.estado()[0]
            for k, v in (("titulo", e["nombre"]), ("evento", e["nombre"]), ("descripcion", e["bajada"]), ("seccion", "")):
                t = t.replace("{{" + k + "}}", html.escape(v or "", quote=True))
            return self.mandar(t, "text/html")
        if ruta == "/api/v1/evento":
            return self.mandar(self.estado()[0])
        if ruta == "/api/v1/evento/reservado":
            r = self.estado()[1]
            return self.mandar(r) if r and self.headers.get("X-BA-Pagina") == CLAVE else self.mandar({"ok": False}, codigo=403)
        if ruta == "/comun/i18n/idiomas.json":
            return self.mandar({"idiomas": IDIOMAS, "evento": self.op.idioma, "app": ""})
        if m := re.fullmatch(r"/comun/i18n/(es|en)\.json", ruta):
            return self.mandar(catalogo(m[1], tuple(self.op.i18n)))
        if ruta == "/comun/tema.css":
            return self.mandar("", "text/css")
        if ruta == "/comun/tema.json":
            return self.mandar({"tema": "", "evento": None})
        if m := re.fullmatch(r"/evento/_/propio/img/([\w-]+\.jpg)", ruta):
            if self.archivo(INICIO / version(self.op.version)["interfaz"], m[1]):
                return None
        if m := re.fullmatch(r"/evento/_/propio/letras/([\w-]+\.ttf)", ruta):
            if self.archivo(INICIO, m[1]):
                return None
        for prefijo, raiz in (("/evento/_/propio/", propia), ("/evento/_/", WEB / "evento"), ("/comun/", WEB / "comun")):
            if ruta.startswith(prefijo) and self.archivo(raiz, ruta[len(prefijo):]):
                return None
        if ruta.startswith("/evento/") and not ruta.startswith("/evento/_/"):
            rel = ruta[len("/evento/"):]
            if self.op.carpeta and self.archivo(pathlib.Path(self.op.carpeta), rel):
                return None
            if rel.endswith((".jpg", ".png", ".webp", ".pdf")):
                e = self.estado()[0]
                doc = next((d for d in e["documentos"] or [] if d.get("id") and d["id"] in rel), None)
                return self.mandar(muestra(doc["titulo"] if doc else pathlib.Path(rel).stem), "image/svg+xml")
        return self.mandar("no encontrado\n", "text/plain", 404)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("version", help="el id de la carpeta de versiones/")
    p.add_argument("--puerto", type=int, default=8090)
    p.add_argument("--idioma", choices=("es", "en"), default="es")
    p.add_argument("--i18n", action="append", default=[], metavar="ARCHIVO")
    p.add_argument("--carpeta")
    Pedido.op = p.parse_args()
    if not (RAIZ / "versiones" / Pedido.op.version / "web/portada.html").is_file():
        p.error(f"versiones/{Pedido.op.version}/web/portada.html no existe")
    s = http.server.ThreadingHTTPServer(("127.0.0.1", Pedido.op.puerto), Pedido)
    print(f"http://127.0.0.1:{Pedido.op.puerto}/evento/portada.html", flush=True)
    try:
        s.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()

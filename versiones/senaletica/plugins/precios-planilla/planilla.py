"""Leer la planilla y decir qué cambió. Sin nada del programa: se prueba solo."""
import csv
import io
import os
import re
import ssl
import unicodedata
import urllib.error
import urllib.parse
import urllib.request

TOPE = 2 * 1024 * 1024  # una carta larguísima no llega a 200 kB

COLUMNAS = {
    "lista": {"lista", "carta", "categoria", "seccion", "rubro", "list", "menu", "category", "section"},
    "producto": {"producto", "nombre", "articulo", "plato", "product", "name", "item"},
    "detalle": {"detalle", "descripcion", "detail", "details", "description"},
    "precio": {"precio", "valor", "importe", "price"},
}


class NoSePudo(Exception):
    """Algo que quien mira puede arreglar: `codigo` es lo que la ventana traduce."""

    def __init__(self, codigo: str):
        super().__init__(codigo)
        self.codigo = codigo


def direccion(enlace: str) -> str:
    """El CSV de un enlace: el de Google Sheets tal como se copia de la barra o de «Compartir»."""
    enlace = enlace.strip()
    try:
        u = urllib.parse.urlsplit(enlace)
        u.port  # un puerto que no es un número también tira ValueError
    except ValueError:
        raise NoSePudo("enlace") from None
    if u.scheme != "https" or not u.hostname:
        raise NoSePudo("enlace")
    if u.hostname != "docs.google.com":
        return enlace
    if u.path.endswith("/pub") or u.path.endswith("/pubhtml"):  # «Publicar en la web»
        gid = re.search(r"[?&#]gid=(\d+)", enlace)
        q = {"output": "csv", "single": "true"} | ({"gid": gid[1]} if gid else {})
        return urllib.parse.urlunsplit(("https", u.netloc, u.path.rsplit("/", 1)[0] + "/pub", urllib.parse.urlencode(q), ""))
    m = re.match(r"/spreadsheets/(?:u/\d+/)?d/([\w-]+)", u.path)
    if not m:
        raise NoSePudo("enlace")
    gid = re.search(r"[?&#]gid=(\d+)", enlace)  # la hoja que estaba abierta
    return f"https://docs.google.com/spreadsheets/d/{m[1]}/export?format=csv" + (f"&gid={gid[1]}" if gid else "")


def _abrir(pedido, timeout):
    seguro = ssl.create_default_context()
    # El Python que viene con el programa no siempre sabe dónde guarda el Mac sus certificados.
    if not seguro.cert_store_stats()["x509_ca"] and os.path.exists("/etc/ssl/cert.pem"):
        seguro.load_verify_locations("/etc/ssl/cert.pem")
    return urllib.request.urlopen(pedido, timeout=timeout, context=seguro)


def bajar(enlace: str, abrir=_abrir) -> str:
    pedido = urllib.request.Request(direccion(enlace), headers={"User-Agent": "precios-planilla/1.0", "Cache-Control": "no-cache"})
    try:
        with abrir(pedido, timeout=20) as r:
            if urllib.parse.urlsplit(r.geturl()).scheme != "https":
                raise NoSePudo("enlace")
            tipo = (r.headers.get("Content-Type") or "").lower()
            crudo = r.read(TOPE + 1)
    except urllib.error.HTTPError as e:
        raise NoSePudo("permiso" if e.code in (401, 403, 404, 410) else "red") from None
    except (OSError, ValueError):  # sin red, sin respuesta a tiempo, certificado que no vale
        raise NoSePudo("red") from None
    if len(crudo) > TOPE:
        raise NoSePudo("grande")
    # Una planilla sin compartir contesta con la página para entrar a la cuenta.
    if "html" in tipo or crudo.lstrip()[:15].lower().startswith((b"<!doctype", b"<html")):
        raise NoSePudo("permiso")
    try:
        return crudo.decode("utf-8-sig")
    except UnicodeDecodeError:
        return crudo.decode("cp1252", "replace")  # un CSV guardado con Excel en Windows


def _clave(s: str) -> str:
    s = unicodedata.normalize("NFD", s.strip().lower())
    return "".join(c for c in s if unicodedata.category(c) != "Mn")


def _limpio(s: str) -> str:
    return " ".join(s.split())


def leer(texto: str) -> dict[tuple[str, str], tuple[str, str]]:
    """{(lista, producto): (detalle, precio)}. Los renglones sin un precio escrito no cuentan."""
    # El encabezado dice cómo está separada: Excel en español usa punto y coma.
    primera = next((r for r in texto.splitlines() if r.strip()), "")
    separa = max(",;\t", key=primera.count)
    filas = csv.reader(io.StringIO(texto), delimiter=separa)
    donde: dict[str, int] = {}
    salen: dict[tuple[str, str], tuple[str, str]] = {}
    lista = ""
    try:
        for n, fila in enumerate(filas):
            if not donde:  # el encabezado puede tener un título arriba
                visto = {}
                for col, celda in enumerate(fila):
                    for cual, nombres in COLUMNAS.items():
                        if _clave(celda) in nombres:
                            visto.setdefault(cual, col)
                if "producto" in visto and "precio" in visto:
                    donde = visto
                elif n > 20:
                    break
                continue

            def celda(cual: str) -> str:
                c = donde.get(cual, -1)
                return _limpio(fila[c]) if 0 <= c < len(fila) else ""

            lista = celda("lista") or lista  # la lista se escribe una vez y vale para los de abajo
            producto, precio = celda("producto"), celda("precio")
            # Una cuenta rota (#REF!, #¡DIV/0!) no llega a la tele.
            if not producto or precio.startswith("#") or not any(c.isdigit() for c in precio):
                continue
            salen[(lista, producto)] = (celda("detalle"), precio)
    except csv.Error:
        raise NoSePudo("columnas") from None
    if not donde:
        raise NoSePudo("columnas")
    if not salen:
        raise NoSePudo("vacia")
    return salen


def cambios(antes: dict, ahora: dict) -> dict:
    """Solo lo que se tocó en la planilla: lo que Carla cambió desde el teléfono no se pisa."""
    return {k: v for k, v in ahora.items() if antes.get(k) != v}


def para_pegar(filas: dict) -> str:
    """El texto que entiende «importar»: «# Lista» y un renglón por producto, separado con tabulaciones."""
    por_lista: dict[str, list[str]] = {}
    for (lista, producto), (detalle, precio) in filas.items():
        # Ni una viñeta adelante ni dos puntos al final: ahí querrían decir otra cosa.
        nombre = producto.lstrip("#-*• ").rstrip(": ")
        if nombre:
            por_lista.setdefault(lista, []).append("\t".join([nombre, detalle, precio] if detalle else [nombre, precio]))
    # Los que no dicen lista van primero: después de un título serían de esa.
    partes = list(por_lista.pop("", []))
    for lista, renglones in por_lista.items():
        partes += ["# " + lista, *renglones]
    return "\n".join(partes)

"""Leer la planilla. Sin nada del programa: se prueba solo."""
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
    "local": {"local", "sucursal", "locales", "store", "shop", "branch", "location", "place", "places"},
}
# En el precio: ese producto no está hoy en ningún local, y figura agotado.
AGOTADO = {"-", "–", "—", "agotado", "no hay", "sin stock", "sold out", "out of stock"}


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


def leer(texto: str, local: str = "") -> dict:
    """{filas: [{lista, producto, detalle, precio, agotado}], sinTomar: [nombres], locales: [nombres]}.

    Con una columna «Local», valen los renglones de `local` y los que no dicen ninguno; si un producto está de las
    dos formas, manda el del local. `sinTomar`: los que tienen nombre pero no un precio que se entienda.
    """
    # El encabezado dice cómo está separada: Excel en español usa punto y coma.
    primera = next((r for r in texto.splitlines() if r.strip()), "")
    separa = max(",;\t", key=primera.count)
    filas = csv.reader(io.StringIO(texto), delimiter=separa)
    donde: dict[str, int] = {}
    salen: dict[tuple[str, str], tuple[bool, dict]] = {}
    sin_tomar: list[str] = []
    locales: dict[str, str] = {}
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
            if not producto:
                continue
            suyos = [x for x in map(_limpio, re.split(r"[,;/]", celda("local"))) if x]
            for x in suyos:
                locales.setdefault(_clave(x), x)
            if suyos and _clave(local) not in map(_clave, suyos):
                continue
            agotado = _clave(precio) in AGOTADO
            # Un precio vacío o una cuenta rota (#REF!, #¡DIV/0!) no llega a la tele.
            if not agotado and (precio.startswith("#") or not any(c.isdigit() for c in precio)):
                sin_tomar.append(producto)
                continue
            clave = (_clave(lista), _clave(producto))
            if clave in salen and salen[clave][0] and not suyos:
                continue
            salen[clave] = (bool(suyos), {"lista": lista, "producto": producto, "detalle": celda("detalle"), "precio": "" if agotado else precio, "agotado": agotado})
    except csv.Error:
        raise NoSePudo("columnas") from None
    if not donde:
        raise NoSePudo("columnas")
    if not salen:
        raise NoSePudo("local" if locales and not sin_tomar else "vacia")
    return {"filas": [f for _, f in salen.values()], "sinTomar": sin_tomar, "locales": list(locales.values())}

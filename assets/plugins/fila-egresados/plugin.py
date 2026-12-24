"""La fila de egresados en un teléfono, para quien los ordena al pie de la tarima.

Una página propia en la red del lugar: a quién se nombra ahora, quiénes siguen, quién no vino. Lo que se marca va a la
lista del acto (herramienta ``oficio``, acción ``pie``), que no deja tocar a quien ya se nombró: desde un teléfono no
se nombra a nadie ni se cambia lo que se ve.

SON NOMBRES DE CHICOS. Sin la clave no se contesta ningún dato. La clave va en el enlace detrás del «#», que el
navegador no manda en la dirección, y de ahí en un encabezado de cada pedido. No se guarda en el teléfono y «Cambiar
el enlace» deja afuera a los que había. Lo que se marca lleva también ese encabezado: otra página abierta en el mismo
teléfono no puede marcar nada.
"""

import hmac
import http.server
import json
import pathlib
import secrets
import socket
import threading
import time

import ba_plugin as ba

plugin = ba.Plugin()

PAGINA = pathlib.Path(__file__).resolve().parent / "pagina"
ARCHIVOS = {"/": ("index.html", "text/html"), "/fila.js": ("fila.js", "text/javascript"), "/fila.css": ("fila.css", "text/css")}
MARCAS = ("esta", "falta", "no_vino", "llego_ahora", "llego_final")
FRESCO = 0.8  # segundos que vale lo último que se leyó de la lista, para todos los teléfonos
MIRANDO = 6  # segundos sin pedir nada: ese teléfono ya no está mirando
UN_ACTO = 8 * 3600  # una clave guardada vale para volver al mismo acto tras un corte, no para el de otro día
GUARDADO = plugin.datos / "enlace.json"

plugin.panel([
    ba.boton("abrir", "Abrir la fila", al_tocar=lambda: abrir({})),
    ba.boton("cambiar", "Cambiar el enlace", al_tocar=lambda: cambiar({})),
    ba.boton("cerrar", "Cerrar", al_tocar=lambda: cerrar({})),
    ba.indicador("enlace", "Enlace"),
    ba.indicador("mirando", "Teléfonos mirando"),
    ba.indicador("problema", "Problema"),
])

_uno = threading.RLock()
_estado = {"clave": "", "idioma": "es", "abierto": False, "desde": 0.0}
_visto: dict[str, float] = {}
_fallos: dict[str, list[float]] = {}
_leido = {"cuando": 0.0, "datos": None}
_servidor: http.server.ThreadingHTTPServer | None = None


def direccion():
    """La de este equipo en la red del lugar. No manda nada: solo le pregunta al sistema por dónde saldría."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("10.254.254.254", 9))
            return s.getsockname()[0]
        except OSError:
            return ""


def guardar():
    GUARDADO.touch(mode=0o600)
    GUARDADO.write_text(json.dumps(_estado), encoding="utf-8")


def resumir(vista):
    """Lo justo para ordenar la fila: ni notas de la cabina, ni permisos, ni fotos."""
    p = vista.get("privado") or {}
    uno = lambda x: x and {"id": x["id"], "nombre": x["nombre"], "grupo": x.get("grupo", ""), "pie": x.get("pie", "")}  # noqa: E731
    ausentes = [uno(x) for g in p.get("grupos", []) for x in g.get("personas", []) if x.get("seLlama") and x.get("estado") == "ausente"]
    actual = p.get("actual") or None
    return {"actual": uno(actual) if actual and actual.get("seLlama") else None,
            "siguen": [uno(x) for x in [p.get("siguiente"), *p.get("despues", [])] if x],
            "ausentes": ausentes, "van": p.get("van", 0), "total": p.get("total", 0), "pausa": bool(p.get("pausa")),
            "ensayo": bool(p.get("ensayo")), "tema": p.get("tema", "")}


def leer(ya=False):
    """Una sola lectura para todos los teléfonos, aunque pregunten a la vez."""
    with _uno:
        if ya or time.monotonic() - _leido["cuando"] > FRESCO:
            _leido.update(datos=resumir(plugin.llamar("oficio", {"accion": "ver"}, timeout=5).get("vista") or {}), cuando=time.monotonic())
        return _leido["datos"]


def demasiados(ip):
    """Quien prueba claves se queda esperando; los teléfonos que tienen la buena, no."""
    ahora = time.monotonic()
    _fallos[ip] = [t for t in _fallos.get(ip, []) if ahora - t < 60]
    return len(_fallos[ip]) >= 20


class Pedido(http.server.BaseHTTPRequestHandler):
    server_version, sys_version = "fila", ""
    timeout = 10

    def log_message(self, *a):  # nada de quién entra ni a qué
        pass

    def contestar(self, codigo, cuerpo, tipo="application/json"):
        datos = cuerpo if isinstance(cuerpo, bytes) else json.dumps(cuerpo, ensure_ascii=False).encode()
        self.send_response(codigo)
        for k, v in (("Content-Type", tipo + "; charset=utf-8"), ("Content-Length", str(len(datos))), ("Cache-Control", "no-store"),
                     ("X-Content-Type-Options", "nosniff"), ("Referrer-Policy", "no-referrer"),
                     ("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                                                 "base-uri 'none'; form-action 'none'; frame-ancestors 'none'")):
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(datos)

    def puede(self):
        ip = self.client_address[0]
        if demasiados(ip):
            self.contestar(429, {"error": "espera"})
            return False
        if not _estado["clave"] or not hmac.compare_digest(self.headers.get("X-Fila", "").encode(), _estado["clave"].encode()):
            _fallos[ip].append(time.monotonic())
            self.contestar(403, {"error": "clave"})
            return False
        _visto[ip] = time.monotonic()
        return True

    def do_GET(self):
        ruta = self.path.split("?")[0]
        if ruta in ARCHIVOS:
            nombre, tipo = ARCHIVOS[ruta]
            return self.contestar(200, (PAGINA / nombre).read_bytes(), tipo)
        if ruta != "/estado":
            return self.contestar(404, {"error": "no"})
        if not self.puede():
            return None
        try:
            return self.contestar(200, {**leer(), "idioma": _estado["idioma"]})
        except RuntimeError:
            return self.contestar(503, {"error": "lista"})

    def do_POST(self):
        if self.path != "/marcar":
            return self.contestar(404, {"error": "no"})
        if not self.puede():
            return None
        try:
            largo = int(self.headers.get("Content-Length") or 0)
            pedido = json.loads(self.rfile.read(largo)) if 0 < largo <= 1000 else {}
            quien, que = str(pedido["id"]), str(pedido["que"])
            if que not in MARCAS:
                raise ValueError(que)
        except (ValueError, KeyError, TypeError):
            return self.contestar(400, {"error": "pedido"})
        try:
            with _uno:
                # Sin «Deshacer»: el de la cabina deshace lo de la cabina.
                plugin.llamar("oficio", {"accion": "pie", "datos": {"id": quien, "que": que, "sinDeshacer": True}}, timeout=5)
                return self.contestar(200, {**leer(ya=True), "idioma": _estado["idioma"]})
        except RuntimeError as e:
            return self.contestar(409, {"error": "no_se_pudo", "texto": str(e)[:200]})


def enlace():
    return f"http://{direccion()}:{_servidor.server_address[1]}/#{_estado['clave']}" if _servidor and direccion() else ""


@plugin.control("abrir", "Abre la fila en la red del lugar y da el `enlace` para el teléfono (es la llave: solo para quien ordena la fila). "
                "Hacelo antes de salir en vivo.", {"idioma": "es"})
def abrir(args):
    global _servidor
    with _uno:
        if args and args.get("idioma"):
            _estado["idioma"] = "en" if str(args["idioma"]).startswith("en") else "es"
        if not _servidor:
            pedido = int(plugin.config.get("puerto") or 8790)
            for puerto in range(pedido, pedido + 10):
                try:
                    _servidor = http.server.ThreadingHTTPServer(("0.0.0.0", puerto), Pedido)
                    break
                except OSError:
                    continue
            if not _servidor:
                plugin.mostrar("problema", "puerto")
                return {"error": "no hay un puerto libre"}
            _servidor.daemon_threads = True
            threading.Thread(target=_servidor.serve_forever, name="fila", daemon=True).start()
        if not _estado["clave"] or time.time() - float(_estado.get("desde") or 0) > UN_ACTO:
            _estado.update(clave=secrets.token_urlsafe(18), desde=time.time())
        _estado["abierto"] = True
        guardar()
    contar()
    return {"enlace": enlace()} if enlace() else {"error": "este equipo no está en ninguna red"}


@plugin.control("cambiar", "Otro enlace: los teléfonos que tenían el anterior quedan afuera.")
def cambiar(args):
    _estado.update(clave=secrets.token_urlsafe(18), desde=time.time())
    _visto.clear()
    return abrir(args)


@plugin.control("cerrar", "Cierra la fila: el enlace deja de andar.")
def cerrar(args):
    global _servidor
    with _uno:
        if _servidor:
            _servidor.shutdown()
            _servidor.server_close()
            _servidor = None
        _estado.update(clave="", abierto=False)
        guardar()
    contar()
    return {"ok": True}


@plugin.cada(2)
def contar():
    # El equipo puede cambiar de red: el enlace que se muestra es siempre el de ahora.
    plugin.mostrar("enlace", enlace())
    plugin.mostrar("problema", "" if not _servidor or direccion() else "sin_red")
    plugin.mostrar("mirando", sum(time.monotonic() - t < MIRANDO for t in _visto.values()) if _servidor else 0)


@plugin.al_iniciar
def volver():
    """Si el programa se cerró en el medio, el teléfono sigue con el mismo enlace."""
    try:
        _estado.update(json.loads(GUARDADO.read_text(encoding="utf-8")))
    except (OSError, ValueError):
        return
    # Una clave de hace horas es de otro acto: no se vuelve a abrir sola, y al abrir se arma otra.
    if time.time() - float(_estado.get("desde") or 0) > UN_ACTO:
        _estado.update(clave="", abierto=False)
        guardar()
        return
    if _estado["abierto"]:
        abrir({})


if __name__ == "__main__":
    plugin.correr()

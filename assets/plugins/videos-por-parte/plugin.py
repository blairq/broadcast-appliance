"""Un video por parte: separa la grabación en un archivo por tema, sin volver a codificar.

Lo usan la pantalla «Terminar» de una sesión (un video por expediente) y cualquier otra que mande sus partes
al control «cortar». Las cuentas están en cortes.py; acá, hablar con la app y con ffmpeg.

Lo que no se puede mostrar (una sesión reservada, un cuarto intermedio) no se corta «más o menos»: el video
empieza en el primer cuadro clave DESPUÉS del resguardo, y si el archivo no dura lo que la app anotó más allá de
lo razonable (se pausó, se partió), esa grabación no se usa.
"""
import json
import os
import sys
import tempfile
import threading
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import ba_plugin as ba
import cortes
from ba_plugin import herramientas

plugin = ba.Plugin()

TOLERANCIA_MS = 10000  # más diferencia que esto entre lo anotado y lo que dura el archivo: no se usa
TEXTOS = {
    "es": {"cortar": "Separar los videos", "cancelar": "Cancelar", "avance": "Avance", "como": "Cómo va", "nada": "Todavía no se separó nada",
           "haciendo": "Separando «{0}»", "listo": "Listos {0} de {1} videos", "cancelado": "Cancelado", "carpeta": "Videos por tema",
           "sin_partes": "No hay ningún tema con su hora. Se anotan solos al ponerlos en tratamiento.",
           "sin_grabacion": "No hay una grabación terminada que sirva.", "ocupado": "Ya se están separando."},
    "en": {"cortar": "Split the videos", "cancelar": "Cancel", "avance": "Progress", "como": "Status", "nada": "Nothing split yet",
           "haciendo": "Splitting “{0}”", "listo": "{0} of {1} videos ready", "cancelado": "Cancelled", "carpeta": "Videos by item",
           "sin_partes": "No item has a time yet. Times are recorded when an item comes up for debate.",
           "sin_grabacion": "There is no finished recording to use.", "ocupado": "Already splitting."},
}
_lock = threading.Lock()
_parar = threading.Event()
_estado: dict = {"fase": "nada", "avance": 0.0, "texto": "", "carpeta": "", "videos": [], "descartadas": []}


def _t(clave: str, *a, idioma: str = "") -> str:
    tabla = TEXTOS.get(str(idioma or plugin.config.get("idioma", "es"))[:2], TEXTOS["en"])
    return tabla[clave].format(*a)


def _poner(**cambios) -> None:
    with _lock:
        _estado.update(cambios)
        foto = json.loads(json.dumps(_estado))
    plugin.mostrar("trabajo", foto)
    plugin.mostrar("avance", foto["avance"])
    plugin.mostrar("como", foto["texto"])


# --- ffmpeg ------------------------------------------------------------------------------------

def _ficha(archivo: str) -> dict:
    f = herramientas.probar(archivo)["format"]
    return {"inicio": float(f.get("start_time") or 0), "dura": float(f.get("duration") or 0)}


def _claves(archivo: str, inicio: float, cerca: float, ancho: float = 15.0) -> list[float]:
    """Los cuadros clave alrededor de `cerca`, en segundos desde que empieza el archivo."""
    a, b = max(0.0, cerca - ancho) + inicio, cerca + ancho + inicio
    r = herramientas.correr("ffprobe", "-v", "error", "-select_streams", "v:0", "-read_intervals", f"{a:.3f}%{b:.3f}",
                            "-show_entries", "packet=pts_time,flags", "-of", "csv=p=0", archivo, tope=120)
    out = []
    for linea in r.stdout.splitlines():
        campos = linea.split(",")
        if len(campos) >= 2 and "K" in campos[1] and campos[0] not in ("", "N/A"):
            out.append(float(campos[0]) - inicio)
    return sorted(out)


def _comienzo(t: dict, inicio: float) -> float | None:
    """Dónde empieza el tramo: el cuadro clave anterior, o el siguiente si antes hay algo que no se puede ver."""
    pedido = t["inicio"] / 1000
    claves = _claves(t["archivo"], inicio, pedido)
    if t["justo"]:
        return next((k for k in claves if k >= pedido), None)
    return max((k for k in claves if k <= pedido), default=0.0 if pedido < 15 else None)


def _ffmpeg(*args) -> None:
    r = herramientas.correr("ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y", *args, tope=3600)
    if r.returncode != 0:
        raise RuntimeError((r.stderr.strip().splitlines() or ["ffmpeg"])[-1][:300])


def _hacer(tramos: list, destino: Path, fichas: dict) -> float:
    """Escribe `destino` con esos tramos; devuelve cuánto dura."""
    with tempfile.TemporaryDirectory(prefix=".separando-", dir=destino.parent) as tmp:
        trozos = []
        for i, t in enumerate(tramos):
            inicio = _comienzo(t, fichas[t["archivo"]]["inicio"])
            if inicio is None or t["fin"] / 1000 - inicio < 0.5:
                continue
            trozo = Path(tmp) / f"{i}.mkv"
            # Al buscar en un MKV, ffmpeg cae en el cuadro clave que diga el índice, que puede ser anterior al pedido:
            # -copypriorss 0 tira todo lo de antes, y la centésima deja entrar al que se eligió.
            _ffmpeg("-ss", f"{max(0.0, inicio - 0.01):.3f}", "-i", t["archivo"], "-t", f"{t['fin'] / 1000 - inicio:.3f}",
                    "-copypriorss", "0", "-map", "0:v?", "-map", "0:a?", "-c", "copy", "-avoid_negative_ts", "make_zero", trozo)
            trozos.append(trozo)
        if not trozos:
            raise RuntimeError("vacio")
        lista = Path(tmp) / "lista.txt"
        lista.write_text("".join(f"file '{x.name}'\n" for x in trozos), encoding="utf-8")
        final = Path(tmp) / f"final{destino.suffix}"
        extra = ["-movflags", "+faststart"] if destino.suffix == ".mp4" else []
        _ffmpeg("-f", "concat", "-safe", "0", "-i", lista, "-map", "0", "-c", "copy", *extra, final)
        dura = _ficha(str(final))["dura"]
        os.replace(final, destino)
    return dura


# --- El trabajo ----------------------------------------------------------------------------------

def _grabaciones() -> tuple[list, list]:
    r = plugin.llamar("evento_grabaciones")
    sirven, no = [], []
    for g in (r or {}).get("grabaciones", []):
        archivo = g.get("archivo") or ""
        if not g.get("hasta_ms"):
            no.append({"archivo": archivo, "motivo": "grabando"})
        elif not archivo or not (os.path.isfile(archivo) or herramientas.tramos(archivo)):
            no.append({"archivo": archivo, "motivo": "no_esta"})
        else:
            sirven.append(g)
    return sirven, no


def _por_tramos(grabaciones: list) -> list:
    """Una grabación larga queda en varios archivos y la app anota uno solo, con la hora de toda: uno por archivo.

    Solo si entre todos duran lo anotado: con una pausa o un corte en el medio no se sabe a qué hora es cada
    cuadro, y queda como está para que se descarte."""
    r = []
    for g in grabaciones:
        todos = herramientas.tramos(g["archivo"])
        largo = sum(d for _, _, d in todos)
        if len(todos) < 2 or abs(g["hasta_ms"] - g["desde_ms"] - largo * 1000) > TOLERANCIA_MS:
            r.append({**g, "archivo": todos[0][0]} if len(todos) == 1 else g)
            continue
        ini = g["desde_ms"]
        r += [{**g, "archivo": a, "desde_ms": ini + round(d * 1000), "hasta_ms": ini + round((d + n) * 1000)} for a, d, n in todos]
    return r


def _trabajar(partes: list, fuera: list, grabaciones: list, descartadas: list, carpeta: str, idioma: str, margenes: dict) -> None:
    try:
        fichas, usables = {}, []
        for g in _por_tramos(grabaciones):
            f = _ficha(g["archivo"])
            corrimiento = abs((g["hasta_ms"] - g["desde_ms"]) - f["dura"] * 1000)
            if corrimiento > TOLERANCIA_MS:
                descartadas.append({"archivo": g["archivo"], "motivo": "dura_distinto"})
                continue
            fichas[g["archivo"]] = f
            usables.append({**g, "corrimiento": corrimiento})
        c = {**plugin.config, **margenes}
        partes = cortes.plan(partes, usables, fuera, int(float(c.get("antes_s", 2)) * 1000),
                             int(float(c.get("despues_s", 2)) * 1000), int(float(c.get("resguardo_s", 3)) * 1000))
        if not usables:
            _poner(fase="error", texto=_t("sin_grabacion", idioma=idioma), descartadas=descartadas)
            return
        destino = Path(carpeta or c.get("carpeta") or Path(usables[0]["archivo"]).parent / _t("carpeta", idioma=idioma))
        destino.mkdir(parents=True, exist_ok=True)
        indice = destino / "videos.json"
        try:
            propios = {v["archivo"] for v in json.loads(indice.read_text(encoding="utf-8"))["videos"] if v.get("archivo")}
        except (OSError, ValueError, KeyError, TypeError):
            propios = set()
        videos, usados = [], set()
        _poner(carpeta=str(destino), descartadas=descartadas)
        for i, p in enumerate(partes, 1):
            if _parar.is_set():
                break
            _poner(avance=(i - 1) / len(partes), texto=_t("haciendo", p.get("titulo") or i, idioma=idioma), videos=videos)
            v = {"n": p.get("n") or i, "titulo": p.get("titulo") or "", "expediente": p.get("expediente") or "",
                 "archivo": "", "segundos": 0, "motivo": p["motivo"]}
            if p["tramos"]:
                ext = ".mp4" if c.get("formato", "mp4") == "mp4" else Path(p["tramos"][0]["archivo"]).suffix
                base, k = cortes.nombre_de(i, p), 1
                archivo = destino / f"{base}{ext}"
                # Se pisa lo que separó este plugin antes; lo de otra persona, no.
                while str(archivo) in usados or (archivo.exists() and archivo.name not in propios):
                    k += 1
                    archivo = destino / f"{base} ({k}){ext}"
                usados.add(str(archivo))
                try:
                    v["segundos"] = round(_hacer(p["tramos"], archivo, fichas))
                    v["archivo"] = archivo.name
                except Exception as e:  # uno que falla no frena a los demás
                    plugin.log("no salió:", p.get("titulo"), e)
                    v["motivo"] = "error"  # la pantalla lo dice
            videos.append(v)
        # Esta carpeta se manda entera a un periodista: el índice no dice qué se trató en reserva.
        indice.write_text(json.dumps({"videos": [{k: x for k, x in v.items() if k != "motivo"} for v in videos if v["motivo"] != "reservada"]}, ensure_ascii=False, indent=1), encoding="utf-8")
        hechos = sum(1 for v in videos if v["archivo"])
        if _parar.is_set():
            _poner(fase="cancelado", texto=_t("cancelado", idioma=idioma), videos=videos)
        else:
            _poner(fase="listo", avance=1.0, texto=_t("listo", hechos, len(videos), idioma=idioma), videos=videos)
        plugin.evento("listo", {"carpeta": str(destino), "videos": videos})
    except Exception as e:
        plugin.log("error:", e)
        _poner(fase="error", texto=str(e))


def _si_esta(herramienta: str):
    """Lo que devuelve la herramienta, o None si es de un módulo que esta versión del programa no trae.

    OurMatch no trae la asamblea: no hay sesión ni orden del día, y entonces tampoco nada reservado que dejar
    afuera. El programa contesta con la estructura del error ({"modulo_no_incluido": "asamblea"}), que llega
    acá como el texto del RuntimeError. Cualquier otra falla sigue frenando el corte: si hay sesión y no se
    puede leer, no se sabe qué fue reservado."""
    try:
        return plugin.llamar(herramienta)
    except RuntimeError as e:
        if "modulo_no_incluido" in str(e):
            return None
        raise


@plugin.control("cortar", "Separa la grabación en un video por parte. Sin `partes`, usa el orden del día.",
                parametros={"partes": [], "carpeta": "", "idioma": "es", "antes_s": 2, "despues_s": 2})
def cortar(args=None):
    args = args or {}
    partes, carpeta, idioma = args.get("partes"), args.get("carpeta") or "", args.get("idioma") or ""
    margenes = {k: args[k] for k in ("antes_s", "despues_s") if isinstance(args.get(k), (int, float))}
    with _lock:
        if _estado["fase"] == "separando":
            raise RuntimeError(_t("ocupado", idioma=idioma))
        _estado["fase"] = "separando"
    _parar.clear()
    try:
        # Siempre, aunque las partes vengan de otro lado: lo reservado no va en ningún video.
        registro = (_si_esta("sesion_ver") or {}).get("registro") or []
        fuera = cortes.excluidos(registro)
        if not partes:
            partes = cortes.partes_del_orden((_si_esta("orden_del_dia_ver") or {}).get("puntos"), registro)
        partes = [p for p in partes or [] if p.get("desde_ms") and (p.get("hasta_ms") or 0) > p["desde_ms"]]
        if not partes:
            raise RuntimeError(_t("sin_partes", idioma=idioma))
        grabaciones, descartadas = _grabaciones()
        if not grabaciones:
            raise RuntimeError(_t("sin_grabacion", idioma=idioma))
    except Exception as e:
        _poner(fase="error", texto=str(e), videos=[], descartadas=[])
        raise
    _poner(fase="separando", avance=0.0, texto="", videos=[], descartadas=descartadas, carpeta="")
    threading.Thread(target=_trabajar, args=(partes, fuera, grabaciones, descartadas, carpeta, idioma, margenes), daemon=True).start()
    return {"partes": len(partes), "grabaciones": len(grabaciones)}


@plugin.control("estado", "Cómo va: fase, avance, carpeta y los videos hechos.")
def estado(args=None):
    with _lock:
        return json.loads(json.dumps(_estado))


@plugin.control("cancelar", "Deja de separar; lo que ya está hecho queda.")
def cancelar(args=None):
    _parar.set()
    return {"cancelando": True}


plugin.panel([
    ba.boton("cortar", _t("cortar"), al_tocar=lambda *_: cortar()),
    ba.boton("cancelar", _t("cancelar"), al_tocar=lambda *_: cancelar()),
    ba.medidor("avance", _t("avance"), 0, 1),
    ba.indicador("como", _t("como")),
], titulo=_t("cortar"))
plugin.mostrar("como", _t("nada"))

if __name__ == "__main__":
    plugin.correr()

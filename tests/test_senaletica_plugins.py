"""Los otros plugins de OurSigns: avisar afuera, mis locales y el cartel de emergencia."""
import importlib
import io
import json
import shutil
import subprocess
import sys
import urllib.error
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parents[1]
PLUGINS = RAIZ / "versiones/senaletica/plugins"
SDK = RAIZ / "src/plugins/sdk"


def modulo(monkeypatch, plugin, nombre):
    monkeypatch.syspath_prepend(str(PLUGINS / plugin))
    monkeypatch.delitem(sys.modules, nombre, raising=False)
    return importlib.import_module(nombre)


def cargar(monkeypatch, tmp_path, nombre):
    """El plugin de verdad, con el programa de mentira."""
    shutil.copy(PLUGINS / nombre / "plugin.json", tmp_path)
    monkeypatch.setenv("BA_PLUGIN_DIR", str(tmp_path))
    monkeypatch.syspath_prepend(str(PLUGINS / nombre))
    monkeypatch.syspath_prepend(str(SDK))
    ba = importlib.import_module("ba_plugin")
    monkeypatch.setattr(ba.Plugin, "mostrar", lambda self, k, v: self.valores.__setitem__(k, v))
    monkeypatch.setattr(ba.Plugin, "estado", lambda *_a, **_k: None)
    spec = importlib.util.spec_from_file_location(nombre.replace("-", "_"), PLUGINS / nombre / "plugin.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


# --- Avisar afuera ---------------------------------------------------------------------------

MIN = 60000


def vista(**estados):
    return {"pantallas": [{"id": k, "nombre": k.title()} for k in estados],
            "privado": {"teles": {k: {"estado": e, "vistaMs": ms} for k, (e, ms) in estados.items()}, "planilla": None}}


def test_que_se_avisa_y_que_no(monkeypatch):
    v = modulo(monkeypatch, "avisar-afuera", "vigia")
    ahora = 1000 * MIN
    x = vista(vidriera=("caida", 990 * MIN), caja=("caida", 998 * MIN), salon=("anda", ahora), nueva=("falta", 0))
    assert list(v.problemas(x, 5 * MIN, ahora, 0)) == ["vidriera"]
    # Se apagó anoche, con el programa cerrado: se le da el mismo rato para volver.
    assert not v.problemas(x, 5 * MIN, ahora, 998 * MIN)
    x["privado"]["planilla"] = {"avisar": True}
    assert set(v.problemas(x, 5 * MIN, ahora, 0)) == {"vidriera", "planilla"}
    assert v.en_horario("", "", 0) and v.en_horario("08:00", "20:00", 480) and not v.en_horario("08:00", "20:00", 1200)
    assert v.en_horario("20:00", "02:00", 60) and not v.en_horario("20:00", "02:00", 600)


def test_las_teles_apagadas_de_noche_no_avisan_cada_manana(monkeypatch):
    """Revisión adversarial, punto 10: dos días con el reloj simulado, local de 8 a 20, teles que se apagan a las 20 y
    se prenden a las 8:03 (y un día, una que no se prende)."""
    v = modulo(monkeypatch, "avisar-afuera", "vigia")
    dia = 1440 * MIN
    abrio = 0  # la computadora queda prendida
    avisado, salieron = {}, []
    prendida = {"vidriera": True, "caja": True}
    vista_ms = {"vidriera": 0, "caja": 0}
    for n in range(2):
        for minuto in range(0, 1440, 1):
            ahora = n * dia + minuto * MIN
            if not v.en_horario("08:00", "20:00", minuto):
                prendida = {k: False for k in prendida}
                continue
            if minuto == 8 * 60 + 3:
                prendida = {"vidriera": True, "caja": n == 0}  # el segundo día la caja no se prende
            for k, si in prendida.items():
                if si:
                    vista_ms[k] = ahora
            x = vista(**{k: ("anda" if prendida[k] else "caida", vista_ms[k]) for k in prendida})
            hace = v.abierto_hace("08:00", "20:00", minuto)
            mal = v.problemas(x, 5 * MIN, ahora, abrio, ahora - hace * MIN)
            textos, avisado = v.mensajes(avisado, mal, set(prendida), lambda _ms: "20:00", "es")
            salieron += [(n, minuto, t) for t in textos]
    # El primer día, nada. El segundo, solo la caja, a las 8:05 (cinco minutos después de abrir), una vez.
    assert [(n, m) for n, m, _ in salieron] == [(1, 8 * 60 + 5)] and "Caja" in salieron[0][2]
    assert v.abierto_hace("20:00", "02:00", 60) == 300 and v.abierto_hace("08:00", "20:00", 21 * 60) is None and v.abierto_hace("", "", 0) is None


def test_un_mensaje_por_problema(monkeypatch):
    v = modulo(monkeypatch, "avisar-afuera", "vigia")
    hora = lambda _ms: "20:14"
    mal = {"p1": {"nombre": "Vidriera", "desde": 1}}
    textos, avisado = v.mensajes({}, mal, {"p1"}, hora, "es")
    assert textos == ["La tele «Vidriera» no contesta desde las 20:14. Fijate si está prendida y conectada."]
    assert v.mensajes(avisado, mal, {"p1"}, hora, "es")[0] == []
    assert v.mensajes(avisado, {}, {"p1"}, hora, "es") == (["Se arregló: Vidriera."], {})
    assert v.mensajes(avisado, {}, set(), hora, "es")[0] == []  # se quitó de la lista
    varias, _ = v.mensajes({}, mal | {"p2": {"nombre": "Caja", "desde": 1}, "planilla": {"nombre": "", "desde": 0}}, {"p1", "p2"}, hora, "en")
    assert len(varias) == 2 and "Vidriera, Caja" in varias[0]
    assert v.TEXTOS["es"].keys() == v.TEXTOS["en"].keys()


def test_avisa_por_lo_que_ya_tiene_el_programa(monkeypatch, tmp_path):
    m = cargar(monkeypatch, tmp_path, "avisar-afuera")
    m.ABRIO_MS = 0
    pedidos, hay, llega = [], [], {"llegaron": [], "fallaron": [{"id": "n1", "detalle": "sin internet"}]}

    def llamar(h, a=None, timeout=30):
        pedidos.append((h, a))
        return {"oficio": {"vista": vista(vidriera=("caida", 1))}, "notificador_listar": {"notificadores": hay}, "notificador_enviar": llega}.get(h)
    monkeypatch.setattr(m.plugin, "llamar", llamar)
    m.plugin.config["local"] = "Centro"
    m.mirar()
    assert m.plugin.valores["estado"] == "sin_como" and not m.AVISADO.exists()  # sin por dónde, no se da por avisado
    hay += [{"id": "n1", "tiene_secreto": True}, {"id": "n2", "tiene_secreto": False}]
    m.mirar()
    mandado = next(a for h, a in pedidos if h == "notificador_enviar")
    assert mandado["titulo"] == "Centro" and mandado["ids"] == ["n1"] and "Vidriera" in mandado["texto"]
    assert m.plugin.valores["estado"] == "no_llega" and not m.AVISADO.exists()  # no llegó: no se da por avisado
    llega = {"llegaron": ["n1"], "fallaron": []}
    m.mirar()
    assert m.AVISADO.exists() and [h for h, _ in pedidos].count("notificador_enviar") == 2  # se volvió a probar
    n = len(pedidos)
    m.mirar()
    assert [h for h, _ in pedidos[n:]] == ["oficio"]


def test_no_avisa_que_se_arreglo_lo_que_nunca_llego(monkeypatch, tmp_path):
    m = cargar(monkeypatch, tmp_path, "avisar-afuera")
    m.ABRIO_MS = 0
    pedidos, estado = [], {"vidriera": ("caida", 1)}

    def llamar(h, a=None, timeout=30):
        pedidos.append((h, a))
        return {"oficio": {"vista": vista(**estado)}, "notificador_listar": {"notificadores": [{"id": "n1", "tiene_secreto": True}]},
                "notificador_enviar": {"llegaron": [], "fallaron": [{"id": "n1", "detalle": "sin internet"}]}}.get(h)
    monkeypatch.setattr(m.plugin, "llamar", llamar)
    m.mirar()
    estado["vidriera"] = ("anda", 1)
    n = len(pedidos)
    m.mirar()
    assert "notificador_enviar" not in [h for h, _ in pedidos[n:]]


# --- Mis locales -----------------------------------------------------------------------------

def test_el_enlace_de_un_local(monkeypatch):
    l = modulo(monkeypatch, "mis-locales", "locales")
    assert l.partir(" https://centro.example.org/evento/#k=0aF9 ") == ("https://centro.example.org", "0aF9")
    for malo in ["", "http://x.org/#k=0a", "https://x.org/", "https://u:c@x.org/#k=0a", "https://x.org/#k=zz", "https://x.org:a/#k=0a"]:
        with pytest.raises(ValueError):
            l.partir(malo)


def test_lo_que_dice_otro_local_no_se_cree_entero(monkeypatch):
    l = modulo(monkeypatch, "mis-locales", "locales")

    def con(cuerpo):
        def abrir(pedido, timeout):
            assert pedido.full_url == "https://x.org/api/v1/evento/reservado" and pedido.get_header("X-ba-pagina") == "0a"
            if isinstance(cuerpo, Exception):
                raise cuerpo
            return io.BytesIO(json.dumps(cuerpo).encode())
        return l.preguntar("https://x.org/#k=0a", abrir)
    bien = con({"oficio": {"datos": {"local": {"teles": [{"nombre": "Caja", "estado": "anda", "vistaMs": 5}, "x"], "planilla": {"estado": "bien", "distintos": "9"}, "dudas": True, "mas": 1}}}})
    assert bien == {"teles": [{"nombre": "Caja", "estado": "anda", "vistaMs": 5}], "planilla": {"estado": "bien", "desdeMs": 0, "distintos": 0}, "dudas": 0}
    for mal in [{}, {"oficio": None}, [], {"oficio": {"datos": {"local": []}}}, urllib.error.HTTPError("https://x.org", 403, "", None, None), TimeoutError()]:
        assert con(mal) is None


def test_un_local_que_no_contesta_deja_lo_ultimo(monkeypatch, tmp_path):
    m = cargar(monkeypatch, tmp_path, "mis-locales")
    pedidos, dice = [], {"https://a.org/#k=0a": {"teles": [], "planilla": None, "dudas": 0}}
    monkeypatch.setattr(m.plugin, "llamar", lambda h, a: pedidos.append((h, a)))
    monkeypatch.setattr(m.locales, "preguntar", lambda e: dice.get(e))
    m.plugin.config["locales"] = [{"nombre": "Centro", "enlace": "https://a.org/#k=0a"}, {"nombre": "Norte", "enlace": "https://b.org/#k=0b"}, {"nombre": "sin enlace"}]
    a, b = m.mirar()
    assert a["contesta"] and a["vistoMs"] > 0 and not b["contesta"] and b["vistoMs"] == 0
    dice.clear()
    a, _ = m.mirar()
    assert not a["contesta"] and a["vistoMs"] > 0 and a["local"]["teles"] == []
    assert pedidos[-1][0] == "oficio" and "https" not in json.dumps(pedidos)  # la clave de cada local no pasa por la cartelera


# --- El cartel de emergencia -----------------------------------------------------------------

def test_una_imagen_por_lista_y_por_forma(monkeypatch, tmp_path):
    m = cargar(monkeypatch, tmp_path, "cartel-emergencia")
    listas = [{"id": "l1", "titulo": "Café / Té", "items": [{"nombre": f"p{i}", "precio": "$ 1"} for i in range(16)]}, {"id": "l2", "titulo": "Vacía", "items": []}, {"id": "l3", "titulo": "cafe te", "items": [{"nombre": "x"}]}]
    capturas = tmp_path / "capturas"
    capturas.mkdir()
    urls = []

    def llamar(h, a=None, timeout=30):
        if h == "oficio":
            return {"vista": {"listas": listas}}
        urls.append(a["url"])
        f = capturas / f"{len(urls)}.jpg"
        f.write_bytes(b"jpg")
        return {"capturas": [str(f)]}
    monkeypatch.setattr(m.plugin, "llamar", llamar)
    assert m.hacer()["estado"] == "sin_base"
    m.plugin.config.update(base="http://192.168.0.10:8787", tema="cafe")
    r = m.hacer()
    carpeta = Path(r["carpeta"])
    fotos = lambda: sorted(x.name for x in carpeta.glob("*.jpg"))
    assert r["estado"] == "bien" and fotos() == ["Cafe  Te acostado 1.jpg", "Cafe  Te acostado 2.jpg", "Cafe  Te parado.jpg", "cafe te acostado.jpg", "cafe te parado.jpg"]
    assert all(u.startswith("http://127.0.0.1:8787/evento/_/propio/pantalla.html?cartel=l") and u.endswith("&tema=cafe") for u in urls)
    (carpeta / "mia.jpg").write_bytes(b"x")
    listas.pop()
    m.hacer()
    assert fotos() == ["Cafe  Te acostado 1.jpg", "Cafe  Te acostado 2.jpg", "Cafe  Te parado.jpg", "mia.jpg"]  # lo ajeno no se toca


@pytest.mark.parametrize("nombre", ["avisar-afuera", "mis-locales", "cartel-emergencia"])
def test_arranca_con_el_sdk(nombre, tmp_path):
    destino = tmp_path / nombre
    shutil.copytree(PLUGINS / nombre, destino, ignore=shutil.ignore_patterns("__pycache__", "datos"))
    r = subprocess.run([sys.executable, "-I", "-B", str(SDK / "ba_plugin/probar.py"), str(destino), "--segundos", "1"], capture_output=True, text=True, timeout=60)
    informe = json.loads(r.stdout)
    assert informe.get("ok"), informe

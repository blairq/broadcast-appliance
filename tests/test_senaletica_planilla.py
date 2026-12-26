"""El plugin «Precios de una planilla» de OurSigns: qué lee, qué manda y qué hace cuando algo falla."""
import importlib
import io
import json
import shutil
import subprocess
import sys
import urllib.error
from email.message import Message
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parents[1]
CARPETA = RAIZ / "versiones/senaletica/plugins/precios-planilla"
SDK = RAIZ / "src/plugins/sdk"

HOJA = "Precios del mes,,\nLista,Producto,Detalle,Precio\nCafé,Café con leche,con medialuna,$ 3.200\n,Cortado,,$ 2.100\nTartas,Tarta de manzana,,$ 5.000\n"


@pytest.fixture
def planilla(monkeypatch):
    monkeypatch.syspath_prepend(str(CARPETA))
    monkeypatch.delitem(sys.modules, "planilla", raising=False)
    return importlib.import_module("planilla")


class Respuesta(io.BytesIO):
    def __init__(self, cuerpo: bytes, tipo="text/csv", url="https://x.example/p.csv"):
        super().__init__(cuerpo)
        self.headers = Message()
        self.headers["Content-Type"] = tipo
        self._url = url

    def geturl(self):
        return self._url


def test_los_enlaces_de_google_como_se_copian(planilla):
    base = "https://docs.google.com/spreadsheets/d/AbC-1_x/export?format=csv"
    assert planilla.direccion(" https://docs.google.com/spreadsheets/d/AbC-1_x/edit?usp=sharing ") == base
    assert planilla.direccion("https://docs.google.com/spreadsheets/d/AbC-1_x/edit#gid=77") == base + "&gid=77"
    assert planilla.direccion("https://docs.google.com/spreadsheets/u/0/d/AbC-1_x/edit?gid=77#gid=77") == base + "&gid=77"
    assert planilla.direccion("https://docs.google.com/spreadsheets/d/e/2PAC-z/pubhtml?gid=5") == \
        "https://docs.google.com/spreadsheets/d/e/2PAC-z/pub?output=csv&single=true&gid=5"
    assert planilla.direccion("https://ejemplo.com/p.csv") == "https://ejemplo.com/p.csv"


@pytest.mark.parametrize("malo", ["", "hola", "http://ejemplo.com/p.csv", "file:///etc/passwd", "https://", "https://[x/p.csv",
                                  "https://x:ab/p", "https://docs.google.com/document/d/1/edit"])
def test_un_enlace_que_no_sirve(planilla, malo):
    with pytest.raises(planilla.NoSePudo) as e:
        planilla.direccion(malo)
    assert e.value.codigo == "enlace"


def test_lo_que_puede_salir_mal_al_bajar(planilla):
    def con(r):
        def abrir(_pedido, timeout):
            if isinstance(r, Exception):
                raise r
            return r
        with pytest.raises(planilla.NoSePudo) as e:
            planilla.bajar("https://x.example/p.csv", abrir)
        return e.value.codigo

    assert con(urllib.error.HTTPError("https://x", 403, "", None, None)) == "permiso"
    assert con(urllib.error.HTTPError("https://x", 500, "", None, None)) == "red"
    assert con(TimeoutError()) == "red"
    assert con(Respuesta(b"<!DOCTYPE html><html>", "text/html")) == "permiso"  # la página para entrar a la cuenta
    assert con(Respuesta(b"a,b", url="http://x.example/p.csv")) == "enlace"  # la mandaron a una dirección sin cifrar
    assert con(Respuesta(b"x" * (planilla.TOPE + 1))) == "grande"
    assert planilla.bajar("https://x.example/p.csv", lambda *_a, **_k: Respuesta("Café".encode("cp1252"))) == "Café"


def precios(leida):
    return {(f["lista"], f["producto"]): "agotado" if f["agotado"] else f["precio"] for f in leida["filas"]}


def test_leer(planilla):
    leida = planilla.leer(HOJA)
    assert precios(leida) == {("Café", "Café con leche"): "$ 3.200", ("Café", "Cortado"): "$ 2.100", ("Tartas", "Tarta de manzana"): "$ 5.000"}
    assert leida["filas"][0]["detalle"] == "con medialuna" and not leida["sinTomar"] and not leida["locales"]
    # Excel en español separa con punto y coma; en inglés cambian los nombres.
    assert precios(planilla.leer("PRODUCTO;PRECIO\nTé;1.500,50\n")) == {("", "Té"): "1.500,50"}
    assert precios(planilla.leer("Name,Price\nTea,$3.50\nCake,sold out\n")) == {("", "Tea"): "$3.50", ("", "Cake"): "agotado"}
    # Un precio vacío o una cuenta rota no llega a la tele, y se dice cuál es.
    rara = planilla.leer("Producto,Precio\nTé,\nMate,#REF!\nPan,consultar\nAgua,900\nTarta,-\n")
    assert precios(rara) == {("", "Agua"): "900", ("", "Tarta"): "agotado"} and rara["sinTomar"] == ["Té", "Mate", "Pan"]
    for texto, codigo in [("", "columnas"), ("a,b\n1,2\n", "columnas"), ("Producto,Precio\n", "vacia"), ("Producto,Precio\nTé,#REF!\n", "vacia")]:
        with pytest.raises(planilla.NoSePudo) as e:
            planilla.leer(texto)
        assert e.value.codigo == codigo


def test_cada_local_toma_lo_suyo(planilla):
    hoja = 'Producto,Precio,Local\nAgua,900,\nCafé,3200,Centro\nCafé,3000,\nTé,2000,"Palermo, Núñez"\n'
    assert precios(planilla.leer(hoja, "centro")) == {("", "Agua"): "900", ("", "Café"): "3200"}
    assert precios(planilla.leer(hoja, "NUÑEZ")) == {("", "Agua"): "900", ("", "Café"): "3000", ("", "Té"): "2000"}
    assert planilla.leer(hoja, "Centro")["locales"] == ["Centro", "Palermo", "Núñez"]
    with pytest.raises(planilla.NoSePudo) as e:
        planilla.leer("Producto,Precio,Local\nTé,2000,Centro\n", "Otro")
    assert e.value.codigo == "local"


@pytest.mark.parametrize("local", ["", "Sentro"])
def test_un_local_sin_elegir_o_mal_escrito_se_dice(planilla, local):
    """Revisión adversarial, punto 18: antes tomaba callado solo los renglones generales."""
    with pytest.raises(planilla.NoSePudo) as e:
        planilla.leer('Producto,Precio,Local\nAgua,900,\nCafé,3200,Centro\n', local)
    assert e.value.codigo == "local" and e.value.locales == ["Centro"]


def test_lo_que_pasaba_callado(planilla):
    """Revisión adversarial, punto 18: encabezados con símbolos, dos columnas de precio, repetidos y lo que no es un precio."""
    assert precios(planilla.leer("Producto,Precio ($)\nTé,2000\n")) == {("", "Té"): "2000"}
    assert precios(planilla.leer("Producto,Valor,Precio\nTé,1000,3200\n")) == {("", "Té"): "3200"}
    leida = planilla.leer("Producto,Precio\nTé,2000\nTé,2100\nMate,18:00\nPan,1/3/2026\nAgua,0\nSoda,-500\nJugo,$ 0,00\nTorta,\n")
    assert precios(leida) == {("", "Té"): "2100"}
    assert leida["dudosos"] == [{"producto": "Té", "motivo": "repetido"}]
    assert leida["sinTomar"] == ["Mate", "Pan", "Agua", "Soda", "Jugo", "Torta"]
    # Un precio de verdad con ceros sigue siendo un precio.
    assert precios(planilla.leer("Producto,Precio\nTé,$ 1.000\nCafé,\"0,50\"\n")) == {("", "Té"): "$ 1.000", ("", "Café"): "0,50"}


@pytest.fixture
def plugin(planilla, monkeypatch, tmp_path):
    """El plugin de verdad, con la planilla y el programa de mentira."""
    shutil.copy(CARPETA / "plugin.json", tmp_path)
    monkeypatch.setenv("BA_PLUGIN_DIR", str(tmp_path))
    monkeypatch.syspath_prepend(str(SDK))
    ba = importlib.import_module("ba_plugin")
    spec = importlib.util.spec_from_file_location("precios_planilla", CARPETA / "plugin.py")
    m = importlib.util.module_from_spec(spec)
    monkeypatch.setattr(ba.Plugin, "mostrar", lambda self, k, v: self.valores.__setitem__(k, v))
    monkeypatch.setattr(ba.Plugin, "estado", lambda *_a, **_k: None)
    spec.loader.exec_module(m)
    m.pedidos = []
    m.hoja = HOJA
    monkeypatch.setattr(m.plugin, "llamar", lambda h, a: m.pedidos.append((h, a["accion"], a["datos"])))
    monkeypatch.setattr(m.planilla, "bajar", lambda _e: m.hoja)
    return m


def test_el_recorrido(plugin):
    assert plugin.leer_ahora()["estado"] == "apagado" and plugin.pedidos[-1][2]["estado"] == "apagado"
    plugin.plugin.config["enlace"] = "https://x.example/a.csv"
    assert plugin.leer_ahora() == {"estado": "bien", "productos": 3, "sin_tomar": []}
    herramienta, accion, datos = plugin.pedidos[-1]
    assert (herramienta, accion, datos["sinDeshacer"]) == ("oficio", "planilla", True) and len(datos["filas"]) == 3
    assert "x.example" not in json.dumps(datos)  # el enlace abre toda la planilla: no se anda copiando
    plugin.plugin.config["local"] = "Centro"
    plugin.leer_ahora()
    assert plugin.pedidos[-1][2]["de"] != datos["de"]  # otro local: se toma de nuevo


def test_si_falla_se_dice_y_a_la_tercera_avisa(plugin, monkeypatch):
    plugin.plugin.config["enlace"] = "https://x.example/a.csv"
    plugin.hoja = "cualquier cosa"
    assert [plugin.leer_ahora()["estado"] for _ in range(3)] == ["columnas"] * 3
    assert [p[2]["avisar"] for p in plugin.pedidos] == [False, False, True] and "filas" not in plugin.pedidos[-1][2]
    plugin.hoja = HOJA
    assert plugin.leer_ahora()["estado"] == "bien"
    plugin.hoja = ""
    plugin.leer_ahora()
    assert plugin.pedidos[-1][2]["avisar"] is False  # de nuevo desde la primera

    def no(*_a):
        raise RuntimeError("no hay un evento abierto")
    monkeypatch.setattr(plugin.plugin, "llamar", no)
    plugin.hoja = HOJA
    assert plugin.leer_ahora()["estado"] == "programa"


def test_arranca_con_el_sdk(tmp_path):
    destino = tmp_path / "precios-planilla"
    shutil.copytree(CARPETA, destino, ignore=shutil.ignore_patterns("__pycache__", "datos"))
    r = subprocess.run([sys.executable, "-I", "-B", str(SDK / "ba_plugin/probar.py"), str(destino), "--segundos", "1"],
                       capture_output=True, text=True, timeout=60)
    informe = json.loads(r.stdout)
    assert informe.get("ok"), informe

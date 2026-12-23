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


def test_leer(planilla):
    assert planilla.leer(HOJA) == {("Café", "Café con leche"): ("con medialuna", "$ 3.200"), ("Café", "Cortado"): ("", "$ 2.100"),
                                   ("Tartas", "Tarta de manzana"): ("", "$ 5.000")}
    # Excel en español separa con punto y coma; en inglés cambian los nombres.
    assert planilla.leer("PRODUCTO;PRECIO\nTé;1.500,50\n") == {("", "Té"): ("", "1.500,50")}
    assert planilla.leer("Name,Price\nTea,$3.50\n") == {("", "Tea"): ("", "$3.50")}
    # Un precio vacío o una cuenta rota no llega a la tele.
    assert planilla.leer("Producto,Precio\nTé,\nMate,#REF!\nPan,consultar\nAgua,900\n") == {("", "Agua"): ("", "900")}
    for texto, codigo in [("", "columnas"), ("a,b\n1,2\n", "columnas"), ("Producto,Precio\n", "vacia"), ("Producto,Precio\nTé,#REF!\n", "vacia")]:
        with pytest.raises(planilla.NoSePudo) as e:
            planilla.leer(texto)
        assert e.value.codigo == codigo


def test_solo_lo_que_cambio_y_como_se_pega(planilla):
    antes = planilla.leer(HOJA)
    ahora = planilla.leer(HOJA.replace("2.100", "2.300"))
    assert planilla.cambios({}, antes) == antes
    assert planilla.cambios(antes, antes) == {}
    assert planilla.cambios(ahora, {}) == {}  # borrado de la planilla: acá no se borra nada
    assert planilla.para_pegar(planilla.cambios(antes, ahora)) == "# Café\nCortado\t$ 2.300"
    assert planilla.para_pegar({("Té", "- Té: "): ("en hebras", "900"), ("", "#Pan"): ("", "500")}) == "Pan\t500\n# Té\nTé\ten hebras\t900"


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
    monkeypatch.setattr(m.plugin, "llamar", lambda h, a: m.pedidos.append((h, a["accion"], a["datos"]["texto"])))
    monkeypatch.setattr(m.planilla, "bajar", lambda _e: m.hoja)
    return m


def test_el_recorrido(plugin):
    assert plugin.leer_ahora()["estado"] == "apagado" and not plugin.pedidos
    plugin.plugin.config["enlace"] = "https://x.example/a.csv"
    assert plugin.leer_ahora() == {"estado": "bien", "cambiados": 3, "productos": 3}
    assert plugin.leer_ahora()["cambiados"] == 0 and len(plugin.pedidos) == 1  # sin cambios no molesta al programa
    plugin.hoja = HOJA.replace("5.000", "5.500")
    assert plugin.leer_ahora()["cambiados"] == 1
    assert plugin.pedidos[-1] == ("oficio", "importar", "# Tartas\nTarta de manzana\t$ 5.500")
    plugin.plugin.config["enlace"] = "https://x.example/otra.csv"  # otra planilla: se lee entera
    assert plugin.leer_ahora()["cambiados"] == 3


def test_si_falla_se_dice_y_despues_se_vuelve_a_intentar(plugin, monkeypatch):
    plugin.plugin.config["enlace"] = "https://x.example/a.csv"
    plugin.hoja = "cualquier cosa"
    assert plugin.leer_ahora()["estado"] == "columnas" and not plugin.pedidos
    assert plugin.plugin.valores["estado"] == "columnas"
    plugin.hoja = HOJA

    def no(*_a):
        raise RuntimeError("no hay un evento abierto")
    bueno = plugin.plugin.llamar
    monkeypatch.setattr(plugin.plugin, "llamar", no)
    assert plugin.leer_ahora()["estado"] == "programa"
    monkeypatch.setattr(plugin.plugin, "llamar", bueno)
    assert plugin.leer_ahora()["cambiados"] == 3  # nada se dio por mandado
    plugin.ULTIMA.write_text("{roto", "utf-8")
    assert plugin.leer_ahora()["estado"] == "bien"


def test_arranca_con_el_sdk(tmp_path):
    destino = tmp_path / "precios-planilla"
    shutil.copytree(CARPETA, destino, ignore=shutil.ignore_patterns("__pycache__", "datos"))
    r = subprocess.run([sys.executable, "-I", "-B", str(SDK / "ba_plugin/probar.py"), str(destino), "--segundos", "1"],
                       capture_output=True, text=True, timeout=60)
    informe = json.loads(r.stdout)
    assert informe.get("ok"), informe

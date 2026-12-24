"""El plugin de la fila en un teléfono (assets/plugins/fila-egresados): quién entra, qué ve y qué puede tocar."""

import http.client
import importlib.util
import json
import os
import pathlib
import re

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
CARPETA = RAIZ / "assets/plugins/fila-egresados"


def persona(i, estado="pendiente", **otros):
    return {"id": f"p{i}", "nombre": f"Persona {i}", "grupo": "6.º A", "estado": estado, "seLlama": True, "nota": "secreto", "imagen": "no",
            "foto": "/x/secreto.jpg", **otros}


@pytest.fixture
def fila(tmp_path, monkeypatch):
    """El plugin andando, con una lista de mentira en lugar del programa."""
    monkeypatch.setenv("BA_PLUGIN_DIR", str(tmp_path))
    monkeypatch.syspath_prepend(str(RAIZ / "src/plugins/sdk"))
    ficha = importlib.util.spec_from_file_location("fila_egresados", CARPETA / "plugin.py")
    m = importlib.util.module_from_spec(ficha)
    ficha.loader.exec_module(m)
    m.pedidos = []

    def llamar(herramienta, args, timeout=30.0):
        assert herramienta == "oficio"
        if args["accion"] == "ver":
            return {"vista": {"privado": {"actual": persona(1, "llamado"), "siguiente": persona(2, pie="esta"), "despues": [persona(3)],
                                          "grupos": [{"personas": [persona(1, "llamado"), persona(4, "ausente", pie="no_vino")]}],
                                          "van": 1, "total": 4, "tema": "gala"}}}
        m.pedidos.append(args)
        if args["datos"]["id"] == "p1":
            raise RuntimeError("Ya se lo nombró.")
        return {}

    monkeypatch.setattr(m.plugin, "llamar", llamar)
    monkeypatch.setattr(m, "direccion", lambda: "127.0.0.1")
    monkeypatch.setitem(m.plugin.config, "puerto", 18790)
    m.enlace_de_prueba = m.abrir({"idioma": "es"})["enlace"]
    yield m
    m.cerrar({})


def pedir(m, metodo, ruta, clave=None, cuerpo=None):
    c = http.client.HTTPConnection("127.0.0.1", m._servidor.server_address[1], timeout=5)
    c.request(metodo, ruta, body=None if cuerpo is None else json.dumps(cuerpo), headers={"X-Fila": clave} if clave else {})
    r = c.getresponse()
    datos = r.read().decode()
    c.close()
    return r.status, datos, r


def test_sin_la_clave_no_hay_ningun_nombre(fila):
    for ruta in ("/", "/fila.js", "/fila.css", "/estado", "/../plugin.py", "/datos/enlace.json"):
        codigo, datos, r = pedir(fila, "GET", ruta, "otra" if ruta == "/estado" else None)
        assert "Persona" not in datos and fila._estado["clave"] not in datos
        assert codigo == (200 if ruta in fila.ARCHIVOS else 403 if ruta == "/estado" else 404)
        assert r.getheader("Cache-Control") == "no-store" and "default-src 'none'" in r.getheader("Content-Security-Policy")
    assert pedir(fila, "POST", "/marcar", None, {"id": "p2", "que": "no_vino"})[0] == 403 and not fila.pedidos
    assert "#" + fila._estado["clave"] in fila.enlace_de_prueba and len(fila._estado["clave"]) >= 24, "va detrás del «#»: no viaja en la dirección"


def test_ve_lo_justo(fila):
    codigo, datos, _ = pedir(fila, "GET", "/estado", fila._estado["clave"])
    v = json.loads(datos)
    assert codigo == 200 and "secreto" not in datos and "imagen" not in datos, "ni notas, ni permisos, ni fotos"
    assert [p["nombre"] for p in v["siguen"]] == ["Persona 2", "Persona 3"] and v["siguen"][0]["pie"] == "esta"
    assert [p["nombre"] for p in v["ausentes"]] == ["Persona 4"] and v["actual"]["nombre"] == "Persona 1"


def test_marca_y_nada_mas(fila):
    k = fila._estado["clave"]
    assert pedir(fila, "POST", "/marcar", k, {"id": "p2", "que": "no_vino"})[0] == 200
    assert fila.pedidos == [{"accion": "pie", "datos": {"id": "p2", "que": "no_vino", "sinDeshacer": True}}]
    for malo in ({"id": "p2", "que": "siguiente"}, {"que": "esta"}, ["x"], {"id": "p2", "que": "esta", "x": "y" * 2000}):
        assert pedir(fila, "POST", "/marcar", k, malo)[0] == 400, "desde un teléfono no se nombra a nadie"
    codigo, datos, _ = pedir(fila, "POST", "/marcar", k, {"id": "p1", "que": "no_vino"})
    assert codigo == 409 and "Ya se lo nombró" in datos
    assert len(fila.pedidos) == 2


def test_cambiar_el_enlace_deja_afuera_al_anterior(fila):
    vieja, puerto = fila._estado["clave"], fila._servidor.server_address[1]
    fila.cambiar({})
    assert pedir(fila, "GET", "/estado", vieja)[0] == 403 and pedir(fila, "GET", "/estado", fila._estado["clave"])[0] == 200
    guardado = json.loads(fila.GUARDADO.read_text("utf-8"))
    assert guardado["clave"] == fila._estado["clave"], "si el programa se cierra, el teléfono sigue con el mismo enlace"
    assert os.name == "nt" or fila.GUARDADO.stat().st_mode & 0o077 == 0
    fila.cerrar({})
    with pytest.raises(OSError):
        http.client.HTTPConnection("127.0.0.1", puerto, timeout=2).request("GET", "/")
    assert json.loads(fila.GUARDADO.read_text("utf-8"))["clave"] == ""


def test_no_se_puede_ir_probando_claves(fila):
    codigos = [pedir(fila, "GET", "/estado", f"x{i}")[0] for i in range(22)]
    assert codigos[:20] == [403] * 20 and codigos[20:] == [429] * 2


def test_los_mismos_colores_y_los_dos_idiomas():
    def temas(css):
        return {t: dict(re.findall(r"--([a-z-]+): (#[0-9a-f]{6});", c)) for t, c in re.findall(r'html\[data-tema="(\w+)"\] \{(.*?)\}', css)}

    aca = temas((CARPETA / "pagina/fila.css").read_text("utf-8"))
    version = temas((RAIZ / "versiones/actos/web/tema.css").read_text("utf-8"))
    assert set(aca) == set(version) == {"patio", "otono", "primavera", "gala"}
    for t, cs in aca.items():
        assert cs == {k: version[t][k] for k in cs}, t
    js = (CARPETA / "pagina/fila.js").read_text("utf-8")
    es, en = (set(re.findall(r"(?:^ ?|[{,] ?|\n\s+)(\w+): (?:\"|\()", b)) for b in re.findall(r"  (?:es|en): \{(.*?)\},\n", js, re.S))
    assert es == en and len(es) > 20
    assert "innerHTML" not in js, "los nombres vienen de una planilla: van siempre como texto"

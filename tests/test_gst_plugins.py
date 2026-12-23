"""Qué plugins de GStreamer van en el programa: de siempre, a pedido y repetidos (cmake/BaGstPlugins.cmake)."""

import json
import re
import subprocess
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
REPETIDOS = RAIZ / "cmake/gst-plugins-repetidos.txt"
A_PEDIDO = RAIZ / "datos/gst-a-pedido.json"
FUENTES = {".cpp", ".hpp", ".h", ".mm", ".py", ".qml", ".js", ".json"}
CADENA = re.compile(r'"((?:[^"\\\n]|\\.)*)"|\'((?:[^\'\\\n]|\\.)*)\'')
# Nombran elementos a pedido sin crearlos: la revisión del arranque (los da por presentes), el
# catálogo de tarjetas (los carga motor/APedido) y las listas de los de ASIO para apagarlos.
SOLO_LOS_NOMBRAN = {"src/app/video/ElementosGst.cpp", "datos/gst-modulos.json", "datos/gst-a-pedido.json"}


def _repetidos():
    """plugin → (sus elementos, el elemento que hace lo mismo)"""
    r = {}
    for linea in REPETIDOS.read_text(encoding="utf-8").splitlines():
        if linea and not linea.startswith("#"):
            plugin, resto = linea.split(":")
            elementos, mismo = resto.split("=")
            r[plugin] = (elementos.split(), mismo.strip())
    return r


def _a_pedido():
    return json.loads(A_PEDIDO.read_text(encoding="utf-8"))["plugins"]


def _usados(texto, elementos):
    """Los elementos nombrados adentro de un texto entre comillas: solos o en un pipeline.
    «regex» solo es una palabra corriente: ese cuenta nada más que en un pipeline."""
    usados = set()
    for m in CADENA.finditer(texto):
        t = (m[1] or m[2] or "").strip()
        for tramo in t.split("!") if "!" in t else [t]:
            palabras = tramo.split()
            if not palabras or palabras[0] not in elementos:
                continue
            if "!" in t or "=" in tramo or (len(palabras) == 1 and palabras[0] != "regex"):
                usados.add(palabras[0])
    return usados


def test_reconoce_un_elemento_usado():
    e = {"x265enc", "regex"}
    assert _usados('make("x265enc", nullptr)', e) == {"x265enc"}
    assert _usados('"videoconvert ! x265enc bitrate=1 ! fakesink"', e) == {"x265enc"}
    assert _usados('"x265enc name=c"', e) == {"x265enc"}
    assert _usados('"a ! regex ! b"', e) == {"regex"}
    assert _usados('std::regex r; campo("regex"); // x265enc', e) == set()


def _archivos():
    salida = subprocess.run(
        ["git", "ls-files", "-z", "src", "assets", "datos", "versiones"], cwd=RAIZ, capture_output=True, text=True, check=True
    ).stdout.split("\0")
    return [a for a in salida if Path(a).suffix in FUENTES and "/tests/" not in a and (RAIZ / a).is_file()]


def test_el_programa_no_cuenta_con_ninguno_de_los_dos_grupos():
    """Lo que el código usa por su cuenta va con los de siempre."""
    elementos = {e: p for p, (es, _) in _repetidos().items() for e in es}
    elementos |= {e: p for p, x in _a_pedido().items() for e in x["elementos"] if p != "asio"}
    mal = []
    for a in _archivos():
        if a in SOLO_LOS_NOMBRAN:
            continue
        for e in _usados((RAIZ / a).read_text(encoding="utf-8", errors="ignore"), elementos):
            mal.append(f"{a}: «{e}» es del plugin «{elementos[e]}»")
    assert not mal, "pasar el plugin a los de siempre (o crearlo con motor::asegurarElemento):\n" + "\n".join(sorted(mal))


def test_la_lista_a_pedido_esta_completa():
    plugins = _a_pedido()
    assert not set(plugins) & set(_repetidos())
    vistos = set()
    for nombre, p in plugins.items():
        assert p["elementos"] and p["paquete"] and p["licencia"], nombre
        assert set(p.get("necesita", [])) <= set(plugins) - {nombre}, nombre
        for e, ficha in p["elementos"].items():
            assert e not in vistos, f"«{e}» está dos veces"
            vistos.add(e)
            assert ficha["nombre"] and ficha["clase"] and ficha["descripcion"], e


def test_lo_que_reemplaza_a_un_repetido_no_es_otro_que_falta():
    faltan = {e for es, _ in _repetidos().values() for e in es} | {e for p in _a_pedido().values() for e in p["elementos"]}
    assert not {mismo for _, mismo in _repetidos().values()} & faltan


def test_directshow_no_vuelve():
    """Mete en el proceso cualquier códec instalado en Windows: ni a pedido."""
    assert "directshow" in _repetidos() and "directshow" not in _a_pedido()


@pytest.mark.parametrize("prefijo,ext", [("gst", ".dll"), ("libgst", ".so"), ("libgst", ".dylib")])
def test_cada_plugin_se_instala_en_su_carpeta(tmp_path, prefijo, ext):
    plugins = tmp_path / "g/lib/gstreamer-1.0"
    plugins.mkdir(parents=True)
    for p in ("claxon", "nice", "coreelements", "rsnice"):  # repetido, a pedido y dos de siempre
        (plugins / f"{prefijo}{p}{ext}").touch()
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(g LANGUAGES NONE)\n"
        f'include("{RAIZ}/cmake/BaGstPlugins.cmake")\n'
        'install(DIRECTORY "${CMAKE_SOURCE_DIR}/g/" DESTINATION g COMPONENT bundle ${BA_GST_PLUGINS_APARTE})\n'
        'ba_gst_a_pedido("${CMAKE_SOURCE_DIR}/g/lib" "g/lib" COMPONENT bundle)\n',
        encoding="utf-8",
    )
    for orden in (["cmake", "-S", tmp_path, "-B", tmp_path / "b"],
                  ["cmake", "--install", tmp_path / "b", "--prefix", tmp_path / "i", "--component", "bundle"]):
        r = subprocess.run(orden, capture_output=True, text=True)
        assert r.returncode == 0, r.stderr
    lib = tmp_path / "i/g/lib"
    assert {f.name for f in (lib / "gstreamer-1.0").iterdir()} == {f"{prefijo}coreelements{ext}", f"{prefijo}rsnice{ext}"}
    assert {f.name for f in (lib / "gstreamer-1.0-a-pedido").iterdir()} == {f"{prefijo}nice{ext}", "gst-a-pedido.json"}

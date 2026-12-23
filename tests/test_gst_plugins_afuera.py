"""Los plugins de GStreamer que no van en el programa (cmake/gst-plugins-afuera.txt) no los usa nadie."""

import json
import re
import subprocess
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
LISTA = RAIZ / "cmake/gst-plugins-afuera.txt"
FUENTES = {".cpp", ".hpp", ".h", ".mm", ".py", ".qml", ".js", ".json"}
CADENA = re.compile(r'"((?:[^"\\\n]|\\.)*)"|\'((?:[^\'\\\n]|\\.)*)\'')


def _lista():
    r = {}
    for linea in LISTA.read_text(encoding="utf-8").splitlines():
        if linea and not linea.startswith("#"):
            plugin, elementos = linea.split(":")
            assert plugin not in r, f"«{plugin}» está dos veces"
            r[plugin] = elementos.split()
    return r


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


def test_nadie_usa_los_de_afuera():
    elementos = {e: p for p, es in _lista().items() for e in es}
    # Los de ASIO se nombran para apagarlos: el plugin ya se saca del registro al arrancar.
    for e in ("asiosrc", "asiosink", "asiodeviceprovider"):
        elementos.pop(e)
    archivos = subprocess.run(
        ["git", "ls-files", "-z", "src", "assets", "datos", "versiones"], cwd=RAIZ, capture_output=True, text=True, check=True
    ).stdout.split("\0")
    mal = []
    for a in archivos:
        ruta = RAIZ / a
        if ruta.suffix not in FUENTES or "/tests/" in a or not ruta.is_file():
            continue
        for e in _usados(ruta.read_text(encoding="utf-8", errors="ignore"), elementos):
            mal.append(f"{a}: «{e}» es del plugin «{elementos[e]}»")
    assert not mal, "sacar el plugin de cmake/gst-plugins-afuera.txt:\n" + "\n".join(sorted(mal))


def test_no_estan_en_el_catalogo():
    catalogo = json.loads((RAIZ / "datos/gst-modulos.json").read_text(encoding="utf-8"))["modulos"]
    assert not {e for es in _lista().values() for e in es} & set(catalogo)


def test_van_todos_los_que_se_sacan_al_arrancar():
    t = (RAIZ / "src/core/platform/GstEntorno.hpp").read_text(encoding="utf-8")
    sacados = re.findall(r'"(\w+)"', re.search(r"kPluginsDelSistema\[\] = \{(.*?)\}", t)[1])
    assert sacados and set(sacados) <= set(_lista())


def test_lo_que_no_se_compila_en_linux_esta_en_la_lista():
    """Un plugin apagado en la compilación de Linux tiene que faltar también en Windows y Mac."""
    t = (RAIZ / "tools/deps/gstreamer-linux.sh").read_text(encoding="utf-8")
    apagados = re.search(r"^AFUERA=\((.*?)^\)", t, re.S | re.M)[1]
    r = subprocess.run(["bash", "-c", f"printf '%s\\n' {' '.join(apagados.split())}"], capture_output=True, text=True, check=True)
    nombres = re.findall(r"^-D[\w-]+:(\w+)=disabled$", r.stdout, re.M)
    assert len(nombres) == len(r.stdout.split()) and nombres
    assert set(nombres) <= set(_lista())


@pytest.mark.parametrize("prefijo,ext", [("gst", ".dll"), ("libgst", ".so"), ("libgst", ".dylib")])
def test_la_instalacion_los_saltea(tmp_path, prefijo, ext):
    """Se instala de verdad una carpeta con uno de afuera y dos que se quedan."""
    plugins = tmp_path / "g/lib/gstreamer-1.0"
    plugins.mkdir(parents=True)
    for p in ("nice", "coreelements", "rsnice"):
        (plugins / f"{prefijo}{p}{ext}").touch()
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(g LANGUAGES NONE)\n"
        f'include("{RAIZ}/cmake/BaGstPluginsAfuera.cmake")\n'
        'install(DIRECTORY "${CMAKE_SOURCE_DIR}/g/" DESTINATION g ${BA_GST_PLUGINS_AFUERA})\n',
        encoding="utf-8",
    )
    for orden in (["cmake", "-S", tmp_path, "-B", tmp_path / "b"], ["cmake", "--install", tmp_path / "b", "--prefix", tmp_path / "i"]):
        r = subprocess.run(orden, capture_output=True, text=True)
        assert r.returncode == 0, r.stderr
    quedan = {f.name for f in (tmp_path / "i").rglob("*") if f.is_file()}
    assert quedan == {f"{prefijo}coreelements{ext}", f"{prefijo}rsnice{ext}"}

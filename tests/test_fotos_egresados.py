"""El plugin de las fotos de cada egresado (assets/plugins/fotos-egresados)."""

import importlib.util
import json
import pathlib
import shutil
import subprocess
import sys

import pytest

RAIZ = pathlib.Path(__file__).resolve().parents[1]
SDK = RAIZ / "src/plugins/sdk"


def cargar(nombre, tmp_path, monkeypatch):
    monkeypatch.setenv("BA_PLUGIN_DIR", str(tmp_path))
    monkeypatch.syspath_prepend(str(SDK))
    ficha = importlib.util.spec_from_file_location(nombre.replace("-", "_"), RAIZ / "assets/plugins" / nombre / "plugin.py")
    m = importlib.util.module_from_spec(ficha)
    ficha.loader.exec_module(m)
    return m


@pytest.fixture
def fotos(tmp_path, monkeypatch):
    pytest.importorskip("numpy")
    return cargar("fotos-egresados", tmp_path, monkeypatch)


def test_las_fotos_no_muestran_a_quien_no_quiere(fotos):
    def c(nombre, desde, hasta, imagen=""):
        return {"nombre": nombre, "archivo": "a.mkv", "desde": desde - 8, "nombrado": desde, "hasta": hasta, "imagen": imagen}
    t = fotos.tramos([c("Ana", 100, 140), c("Beto", 140, 180, "no"), c("Eva", 180, 220), c("Leo", 220, 223)])
    assert [(x["nombre"], d, h) for x, d, h in t] == [("Ana", 102, 134), ("Eva", 186, 218), ("Leo", 222, 221)]


def test_se_eligen_cuadros_nitidos_y_separados(fotos):
    import numpy as np
    azar = np.random.default_rng(1)
    c = np.full((20, *fotos.CHICO), 120, np.uint8)
    c[4:7] = azar.integers(60, 200, fotos.CHICO, np.uint8)
    c[14:17] = azar.integers(80, 180, fotos.CHICO, np.uint8)
    c[18:] = 5
    e = fotos.elegir(fotos.puntajes(c), 2)
    assert e == [5, 15], "el del medio de cada parte quieta"


@pytest.mark.skipif(not shutil.which("ffmpeg"), reason="sin ffmpeg")
def test_las_fotos_de_una_grabacion_de_verdad(fotos, tmp_path):
    video = tmp_path / "acto.mkv"
    subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "testsrc2=s=1280x720:r=25:d=40", "-metadata", "title=privado",
                    "-c:v", "mpeg4", "-q:v", "3", str(video)], check=True, timeout=60)
    cortes = [{"nombre": n, "grupo": "6.º A", "archivo": str(video), "desde": d, "nombrado": d, "hasta": d + 12, "imagen": i}
              for n, d, i in (("Ana: Paz", 0, ""), ("Beto", 12, "no"), ("Eva", 24, "si"))]
    cortes.append(dict(cortes[2], nombre="Leo", desde=36, nombrado=36, hasta=38))
    fotos.trabajar(cortes, "Fotos", 1)
    quedan = sorted((tmp_path / "Fotos").iterdir())
    assert [f.name for f in quedan] == ["6.º A - Ana Paz 1.jpg", "6.º A - Eva 1.jpg"]
    assert all(f.read_bytes()[:2] == b"\xff\xd8" and b"privado" not in f.read_bytes() for f in quedan)
    assert fotos.plugin.valores["fase"] == "listo" and fotos.plugin.valores["hechas"] == 2
    assert fotos.plugin.valores["total"] == 3 and (fotos.plugin.valores["quien"], fotos.plugin.valores["problema"]) == ("Leo", "rapido"), "a quien no se pudo, se lo dice"


def test_arranca_con_el_probador_del_programa(tmp_path):
    pytest.importorskip("numpy")
    nombre = "fotos-egresados"
    copia = tmp_path / nombre
    shutil.copytree(RAIZ / "assets/plugins" / nombre, copia)
    r = subprocess.run([sys.executable, "-I", "-B", str(SDK / "ba_plugin/probar.py"), str(copia)], capture_output=True, text=True,
                       timeout=60)
    informe = json.loads(r.stdout)
    assert informe.get("ok"), informe

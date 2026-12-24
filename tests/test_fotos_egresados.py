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


con_ffmpeg = pytest.mark.skipif(not shutil.which("ffmpeg") or not shutil.which("ffprobe"), reason="sin ffmpeg")


def corte(nombre, desde, hasta, archivo="a.mkv", **otros):
    """Un tramo como lo calcula la lista del acto (src/app/oficio/Nombres.cpp, «cortes»)."""
    return {"id": nombre, "nombre": nombre, "grupo": "6.º A", "salida": f"6.º A - {nombre}", "archivo": str(archivo),
            "desde": desde, "nombrado": desde, "hasta": hasta, "imagen": "", "margen": 6, "tras": False, "ante": False,
            "vecino": False, **otros}


def grabar(destino, *partes, sonido="aac"):
    """Una grabación de mentira: partes de ffmpeg (lavfi), una atrás de la otra, con un cuadro clave por segundo."""
    entradas = [x for p in partes for x in ("-f", "lavfi", "-i", p)]
    junta = "".join(f"[{i}:v]" for i in range(len(partes))) + f"concat=n={len(partes)}:v=1[v]"
    subprocess.run(["ffmpeg", "-v", "error", *entradas, "-f", "lavfi", "-i", "sine=440", "-filter_complex", junta, "-map", "[v]",
                    "-map", f"{len(partes)}:a", "-shortest", "-metadata", "title=privado", "-c:v", "mpeg4", "-q:v", "3", "-g", "25",
                    "-c:a", sonido, str(destino)], check=True, timeout=60)
    return destino


CAMARA = "testsrc2=s=1280x720:r=25:d=%d"
PLACA = "smptebars=s=1280x720:r=25:d=%d"


@pytest.fixture
def anotado(fotos, monkeypatch):
    """Lo que el plugin deja escrito en la lista del acto."""
    hechos = {}

    def llamar(herramienta, args):
        assert herramienta == "oficio" and args["accion"] == "separado" and args["datos"]["sinDeshacer"]
        hechos.update({h["id"]: h for h in args["datos"]["lista"]})
    monkeypatch.setattr(fotos.plugin, "llamar", llamar)
    return hechos


def test_las_fotos_no_muestran_a_quien_no_quiere(fotos):
    ana, beto, eva = corte("Ana", 100, 134, ante=True), corte("Beto", 140, 180, imagen="no"), corte("Eva", 180, 220, tras=True)
    assert [c["nombre"] for c in fotos.a_separar([ana, beto, eva, corte("Leo", 1, 9, archivo="")])] == ["Ana", "Eva"]
    assert fotos.tramo_de_fotos(ana) == (102, 134) and fotos.tramo_de_fotos(eva) == (186, 218)
    eva["margen"] = 12
    assert fotos.tramo_de_fotos(eva) == (192, 218), "el margen se puede cambiar"


def test_se_eligen_cuadros_nitidos_y_separados(fotos):
    import numpy as np
    azar = np.random.default_rng(1)
    c = np.full((20, *fotos.CHICO), 120, np.uint8)
    c[4:7] = azar.integers(60, 200, fotos.CHICO, np.uint8)
    c[14:17] = azar.integers(80, 180, fotos.CHICO, np.uint8)
    c[18:] = 5
    e = fotos.elegir(fotos.puntajes(c), 2)
    assert e == [5, 15], "el del medio de cada parte quieta"


def test_una_placa_no_es_una_foto(fotos):
    import numpy as np
    c = np.random.default_rng(1).integers(0, 255, (20, *fotos.CHICO), np.uint8)
    c[10:] = c[10]
    assert all(i < 10 for i in fotos.elegir(fotos.puntajes(c), 3))


@con_ffmpeg
def test_una_carpeta_por_persona(fotos, anotado, tmp_path):
    video = grabar(tmp_path / "acto.mkv", CAMARA % 40, sonido="pcm_s16le")
    fotos.trabajar([corte("Ana: Paz", 0, 12, video), corte("Beto", 12, 24, video, imagen="no"),
                    corte("Eva", 24, 36, video, tras=True, vecino=True), corte("Leo", 36, 38, video)], cuantas=1)
    raiz = tmp_path / "Egresados"
    assert sorted(str(f.relative_to(raiz)) for f in raiz.rglob("*.*") if f.is_file()) == [
        "6.º A - Ana Paz/6.º A - Ana Paz 1.jpg", "6.º A - Ana Paz/6.º A - Ana Paz.mp4", "6.º A - Leo/6.º A - Leo.mp4",
        "Para mirar/6.º A - Eva/6.º A - Eva 1.jpg", "Para mirar/6.º A - Eva/6.º A - Eva.mp4"]
    for f in raiz.rglob("*.*"):
        assert not f.is_file() or b"privado" not in f.read_bytes()
    info = fotos.herramientas.probar(str(raiz / "6.º A - Ana Paz/6.º A - Ana Paz.mp4"))
    assert "mp4" in info["format"]["format_name"] and [s["codec_type"] for s in info["streams"]] == ["video", "audio"]
    v = fotos.plugin.valores
    assert (v["fase"], v["hechas"], v["total"], v["quien"], v["problema"]) == ("listo", 2, 3, "Leo", "rapido")
    assert anotado["Ana: Paz"]["video"].endswith(".mp4") and anotado["Ana: Paz"]["fotos"] == 1
    assert anotado["Eva"]["mirar"] and "Beto" not in anotado
    assert anotado["Leo"]["fotos"] == 0 and anotado["Leo"]["problema"] == "rapido", "a quien no se pudo, se lo dice"


@con_ffmpeg
def test_despues_de_alguien_sin_permiso_se_empieza_justo(fotos, tmp_path):
    video = grabar(tmp_path / "acto.mkv", CAMARA % 20)
    c = corte("Eva", 4.4, 12, video, tras=True)
    assert 5 <= fotos.comienzo(c) < 5.1, "en el primer cuadro clave que ya no muestra al de antes"
    assert fotos.comienzo(corte("Ana", 4.4, 12, video)) == 4.4


@con_ffmpeg
def test_dos_tocayas_y_un_corrimiento(fotos, anotado, tmp_path):
    video = grabar(tmp_path / "acto.mkv", CAMARA % 40)
    dos = [corte("Camila Benítez", 0, 18, video, id="p1", salida="6.º A - Camila Benítez (n.º 1)"),
           corte("Camila Benítez", 18, 36, video, id="p7", salida="6.º A - Camila Benítez (n.º 7)")]
    fotos.trabajar(dos, cuantas=3)
    raiz = tmp_path / "Egresados"
    assert len(list(raiz.rglob("*.jpg"))) == 6 and len(list(raiz.rglob("*.mp4"))) == 2
    # Se corrigieron los segundos y ahora pasó pegada a alguien sin permiso: lo de antes no queda dando vueltas.
    fotos.trabajar([dict(dos[0], desde=2, nombrado=2, hasta=8, vecino=True), dos[1]], cuantas=1, ids=["p1"])
    assert not (raiz / "6.º A - Camila Benítez (n.º 1)").exists()
    assert len(list((raiz / "Para mirar").rglob("*.jpg"))) == 1 and len(list(raiz.rglob("*.jpg"))) == 4
    assert (anotado["p1"]["desde"], anotado["p1"]["hasta"], anotado["p7"]["fotos"]) == (2, 8, 3)


@con_ffmpeg
def test_despues_de_la_camara_viene_una_placa(fotos, tmp_path):
    video = grabar(tmp_path / "acto.mkv", CAMARA % 16, PLACA % 30)
    carpeta = tmp_path / "x"
    carpeta.mkdir()
    elegidos = fotos.elegir(fotos.puntajes(fotos.mirar(str(video), 2, 44)), 3)
    assert len(elegidos) == 3 and all(2 + i / fotos.POR_SEGUNDO <= 16 for i in elegidos)
    with pytest.raises(fotos.Falla, match="placa"):
        fotos.sacar_fotos(corte("Leo", 18, 40, video), carpeta, "x", 3)


def test_la_grabacion_ya_no_esta(fotos, anotado, tmp_path):
    fotos.trabajar([corte("Zoe", 0, 20, tmp_path / "se-movio.mkv")])
    assert anotado["Zoe"]["problema"] == "no_esta" and not (tmp_path / "Egresados").exists()


def test_arranca_con_el_probador_del_programa(tmp_path):
    pytest.importorskip("numpy")
    nombre = "fotos-egresados"
    copia = tmp_path / nombre
    shutil.copytree(RAIZ / "assets/plugins" / nombre, copia)
    r = subprocess.run([sys.executable, "-I", "-B", str(SDK / "ba_plugin/probar.py"), str(copia)], capture_output=True, text=True,
                       timeout=60)
    informe = json.loads(r.stdout)
    assert informe.get("ok"), informe

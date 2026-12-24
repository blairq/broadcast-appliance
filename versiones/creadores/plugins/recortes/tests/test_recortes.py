"""Los recortes de verdad, con ffmpeg: python3 -m pytest versiones/creadores/plugins/recortes/tests"""
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

import pytest

AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI))
import cortes  # noqa: E402

FF = shutil.which("ffmpeg")


def test_en_que_tramo_cae():
    assert cortes.tramo_de([900, 900, 300], 100, 130) == [(0, 100, 130)]
    assert cortes.tramo_de([900, 900, 300], 885, 915) == [(0, 885, 900), (1, 0, 15)]
    assert cortes.tramo_de([900], -10, 20) == [(0, 0, 20)]  # marcado apenas se empezó
    assert cortes.tramo_de([60], 55, 90) == [(0, 55, 60)]  # y justo antes de cortar
    assert cortes.tramo_de([60], 70, 90) == []


def test_el_nombre_sirve_en_los_tres_sistemas():
    assert cortes.nombre_de(3754, 'El salto: ¿imposible?/"sí"') == "01.02.34 El salto ¿imposiblesí"
    assert cortes.nombre_de(4, "") == "00.00.04"
    assert cortes.nombre_de(5, "fin...") == "00.00.05 fin"


def test_los_tramos_de_una_grabacion(tmp_path):
    for n in ("ba-1798063000-00000.mkv", "ba-1798063000-00000.mp4", "ba-1798063000-00001.mp4", "ba-1798063000-parte2-00000.mkv",
              "ba-1798069999-00000.mkv", "ba-1798063000-00001.txt"):
        (tmp_path / n).touch()
    assert [f.name for f in cortes.tramos(tmp_path / "ba-1798063000-00000.mkv")] == ["ba-1798063000-00000.mp4", "ba-1798063000-00001.mp4"]
    assert [f.name for f in cortes.tramos(tmp_path / "ba-1798063000-parte2-00000.mkv")] == ["ba-1798063000-parte2-00000.mkv"]
    assert cortes.tramos(tmp_path / "no-esta.mkv") == []


@pytest.mark.skipif(not FF, reason="sin ffmpeg")
def test_corta_entre_dos_tramos_y_sale_vertical(tmp_path):
    for n in range(2):
        subprocess.run([FF, "-y", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=640x360:r=30:d=4", "-f", "lavfi", "-i",
                        "sine=d=4", "-c:v", "libx264", "-preset", "ultrafast", "-c:a", "aac", "-shortest", str(tmp_path / f"ba-1798063000-{n:05d}.mkv")], check=True)
    # El plugin entero, hablándole como le habla el programa.
    sdk = AQUI.parents[3] / "src/plugins/sdk"
    copia = tmp_path / "recortes"
    shutil.copytree(AQUI, copia)
    p = subprocess.Popen([sys.executable, str(copia / "plugin.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=copia,
                         env={"PATH": str(Path(FF).parent), "PYTHONPATH": str(sdk), "BA_PLUGIN_DIR": str(copia), "HOME": str(tmp_path)})
    momentos = [{"titulo": "Entre dos", "desdeSeg": 2, "dura": 4, "archivo": str(tmp_path / "ba-1798063000-00000.mkv"), "escena": "Charla"},
                {"titulo": "Con cámara", "desdeSeg": 5, "archivo": str(tmp_path / "ba-1798063000-00001.mkv"), "escena": "Juego"},
                {"titulo": "Sin mirar", "desdeSeg": 1, "archivo": str(tmp_path / "ba-1798063000-00000.mkv"), "cuidado": True},
                {"titulo": "Sin grabar", "desdeSeg": -1, "archivo": ""}]
    try:
        p.stdin.write(json.dumps({"t": "pedido", "n": 1, "accion": "control",
                                  "args": {"nombre": "recortar", "args": {"momentos": momentos}}}) + "\n")
        p.stdin.flush()
        fin = time.time() + 50
        donde = tmp_path / "Recortes"
        while time.time() < fin and len([f for f in donde.rglob("*.mp4") if "parcial" not in f.name]) < 2:
            time.sleep(0.3)
    finally:
        p.kill()
    hechos = sorted(f for f in donde.rglob("*.mp4") if "parcial" not in f.name)
    assert [f.name for f in hechos] == ["00.00.02 Entre dos.mp4", "00.00.05 Con cámara.mp4"]
    for f, dura in zip(hechos, (4, 3)):
        d = json.loads(subprocess.run([shutil.which("ffprobe"), "-v", "error", "-of", "json", "-show_streams", "-show_format", str(f)],
                                      capture_output=True, text=True, check=True).stdout)
        v = next(s for s in d["streams"] if s["codec_type"] == "video")
        assert (v["width"], v["height"]) == (1080, 1920)
        assert abs(float(d["format"]["duration"]) - dura) < 0.5
        assert any(s["codec_type"] == "audio" for s in d["streams"])


def test_no_corta_dos_veces_lo_mismo(tmp_path):
    a, b, c = (tmp_path / f"{n}.mp4" for n in ("uno", "otro nombre", "más largo"))
    a.write_bytes(b"x")
    cortes.anotar(tmp_path, "k", [2, 33, None], a)
    assert cortes.ya_estaba(tmp_path, "k", [2, 33, None], a)
    assert not cortes.ya_estaba(tmp_path, "k", [2, 43, None], a)
    assert cortes.ya_estaba(tmp_path, "k", [2, 33, None], b) and b.is_file() and not a.exists()
    c.write_bytes(b"xx")
    cortes.anotar(tmp_path, "k", [2, 43, None], c)
    assert [f.name for f in tmp_path.glob("*.mp4")] == ["más largo.mp4"]
    c.write_bytes(b"editado")  # quien edita guardó encima: no se borra
    a.write_bytes(b"x")
    cortes.anotar(tmp_path, "k", [2, 33, None], a)
    assert c.is_file()


@pytest.mark.skipif(not FF, reason="sin ffmpeg")
@pytest.mark.parametrize("camara", [[0.02, 0.71, 0.26, 0.26], [0.7, 0.05, 0.28, 0.28]])
def test_la_cara_arriba_y_ni_un_pedazo_de_camara_en_el_juego(tmp_path, camara):
    x, y, w, h = camara
    salida = tmp_path / "s.png"
    subprocess.run([FF, "-y", "-loglevel", "error", "-f", "lavfi", "-i",
                    f"color=blue:s=1280x720:d=0.1,drawbox=x=iw*{x}:y=ih*{y}:w=iw*{w}:h=ih*{h}:color=red:t=fill,format=yuv420p[v];[v]" + cortes.filtro(camara)[3:]
                    .replace("[fv]", "") + ",scale=108:192", "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", str(salida)], check=True)
    datos = salida.read_bytes()
    rojo = [datos[i] > 120 for i in range(0, len(datos), 3)]
    assert all(rojo[108 * 5:108 * 55])  # arriba, la cámara
    assert not any(rojo[108 * 64:])  # abajo, solo el juego


@pytest.mark.skipif(not FF, reason="sin ffmpeg")
def test_mirarlo_antes_y_la_mencion_entera(tmp_path):
    for n in range(2):
        subprocess.run([FF, "-y", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=640x360:r=30:d=4", "-c:v", "libx264", "-preset", "ultrafast",
                        str(tmp_path / f"ba-1798063000-{n:05d}.mkv")], check=True)
    copia = tmp_path / "recortes"
    shutil.copytree(AQUI, copia, ignore=shutil.ignore_patterns("datos"))
    # El momento anota el archivo que se estaba grabando, que no siempre es donde empieza.
    m = {"id": "k1", "titulo": "La marca", "desdeSeg": 3, "dura": 3, "archivo": str(tmp_path / "ba-1798063000-00001.mkv")}
    pedidos = [("ubicar", {"momento": m}), ("ubicar", {"momento": {**m, "archivo": str(tmp_path / "ba-1-00000.mkv")}}),
               ("idioma", {"idioma": "en_US"}), ("mencion", {"momento": m})]
    p = subprocess.Popen([sys.executable, str(copia / "plugin.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=copia,
                         env={"PATH": str(Path(FF).parent), "PYTHONPATH": str(AQUI.parents[3] / "src/plugins/sdk"), "BA_PLUGIN_DIR": str(copia), "HOME": str(tmp_path)})
    dichos = []
    try:
        for n, (nombre, args) in enumerate(pedidos, 1):
            p.stdin.write(json.dumps({"t": "pedido", "n": n, "accion": "control", "args": {"nombre": nombre, "args": args}}) + "\n")
        p.stdin.flush()
        fin = time.time() + 40
        for linea in p.stdout:
            dichos.append(linea)
            if '"ruta"' in linea or time.time() > fin:
                break
    finally:
        p.kill()
    todo = "".join(dichos)
    assert json.dumps(str(tmp_path / "ba-1798063000-00000.mkv"), ensure_ascii=False) in todo and "sin_archivo" in todo
    assert "Vertical clips" in todo and (copia / "datos/idioma.txt").read_text() == "en"
    hecho = next(tmp_path.rglob("Menciones/00.00.03 La marca.mp4"))
    v = json.loads(subprocess.run([shutil.which("ffprobe"), "-v", "error", "-of", "json", "-show_streams", "-show_format", str(hecho)],
                                  capture_output=True, text=True, check=True).stdout)
    assert v["streams"][0]["width"] == 640 and abs(float(v["format"]["duration"]) - 3) < 0.3

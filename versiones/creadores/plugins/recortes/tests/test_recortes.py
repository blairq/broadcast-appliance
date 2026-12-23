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
    assert cortes.nombre_de(3, 'El salto: ¿imposible?/"sí"') == "03 El salto ¿imposiblesí"
    assert cortes.nombre_de(4, "") == "04"
    assert cortes.nombre_de(5, "fin...") == "05 fin"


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
    assert [f.name for f in hechos] == ["01 Entre dos.mp4", "02 Con cámara.mp4"]
    for f, dura in zip(hechos, (4, 3)):
        d = json.loads(subprocess.run([shutil.which("ffprobe"), "-v", "error", "-of", "json", "-show_streams", "-show_format", str(f)],
                                      capture_output=True, text=True, check=True).stdout)
        v = next(s for s in d["streams"] if s["codec_type"] == "video")
        assert (v["width"], v["height"]) == (1080, 1920)
        assert abs(float(d["format"]["duration"]) - dura) < 0.5
        assert any(s["codec_type"] == "audio" for s in d["streams"])

"""La foto del pizarrón: python3 -m pytest versiones/maestros/plugins/pizarron/tests"""
import base64
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

import pytest

np = pytest.importorskip("numpy")
AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI))
import limpiar  # noqa: E402

FF = shutil.which("ffmpeg")
VERDE, TIZA = (34, 74, 58), (232, 236, 228)


def pizarron(alto=360, ancho=640):
    """Un pizarrón verde con tres renglones de tiza; devuelve la foto y dónde hay tiza."""
    f = np.zeros((alto, ancho, 3), np.float32) + VERDE
    tiza = np.zeros((alto, ancho), bool)
    for y in (90, 180, 270):
        for x in range(80, 560, 24):
            tiza[y:y + 4, x:x + 16] = True
    f[tiza] = TIZA
    return f, tiza


def con_sombra(f):
    """La ventana a la izquierda: de un lado hay el triple de luz que del otro."""
    luz = np.linspace(1.5, 0.5, f.shape[1])[None, :, None]
    return np.clip(f * luz, 0, 255).astype(np.uint8)


def test_quien_pasa_por_delante_no_queda():
    f, _ = pizarron()
    limpio, tomas = con_sombra(f), []
    for n in range(7):
        t = limpio.copy()
        t[60:, 40 + n * 80:160 + n * 80] = (180, 120, 90)  # una persona que camina
        tomas.append(t)
    assert np.array_equal(limpiar.sin_gente(tomas), limpio)


def test_la_luz_queda_pareja_y_la_tiza_se_lee_igual_en_los_dos_lados():
    f, tiza = pizarron()
    claro = limpiar.limpiar(con_sombra(f), "claro").astype(float).mean(axis=2)
    izq, der = np.s_[:, 60:200], np.s_[:, 440:580]
    assert abs(claro[izq][~tiza[izq]].mean() - claro[der][~tiza[der]].mean()) < 4
    for lado in (izq, der):
        assert claro[lado][tiza[lado]].mean() - claro[lado][~tiza[lado]].mean() > 90
    papel = limpiar.limpiar(con_sombra(f), "papel").astype(float).mean(axis=2)
    assert papel[~tiza].mean() > 250 and papel[tiza].mean() < 150


def test_un_pizarron_blanco_tambien_y_la_tinta_conserva_su_color():
    f = np.zeros((360, 640, 3), np.float32) + 205
    f[100:106, 80:560], f[200:206, 80:560] = (190, 30, 30), (30, 50, 180)
    r = limpiar.limpiar(con_sombra(np.minimum(f, 165)), "papel").astype(int)
    assert r[300, 300].min() > 250
    rojo, azul = r[103, 300], r[203, 300]
    assert rojo[0] > rojo[2] + 60 and azul[2] > azul[0] + 60


def test_derecho():
    # Un cuadrado blanco visto de costado vuelve a llenar la foto.
    foto = np.zeros((400, 600, 3), np.uint8)
    esquinas = [[0.2, 0.2], [0.8, 0.1], [0.8, 0.9], [0.2, 0.8]]
    x = np.linspace(0.2, 0.8, 361)
    for u in x:
        t = (u - 0.2) / 0.6
        foto[round((0.2 - 0.1 * t) * 399):round((0.8 + 0.1 * t) * 399) + 1, round(u * 599)] = 255
    r = limpiar.enderezar(foto, esquinas)
    assert r.shape[1] >= 350 and (r[6:-6, 6:-6] > 250).mean() > 0.99
    assert limpiar.enderezar(foto, limpiar.ENTERO) is foto
    for mal in ([[0, 0], [1, 0], [1, 1]], [[0, 0], [1, 1], [1, 0], [0, 1]], [[0.5, 0.5]] * 4):
        with pytest.raises(ValueError):
            limpiar.enderezar(foto, mal)


@pytest.mark.skipif(not FF, reason="sin ffmpeg")
def test_el_plugin_entero(tmp_path):
    """Hablándole como el programa: saca, corrige, y suma la foto al tema que se está dando."""
    copia = tmp_path / "pizarron"
    shutil.copytree(AQUI, copia)
    alto, ancho = 360, 640
    jpg = subprocess.run([FF, "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{ancho}x{alto}", "-i", "-", "-f", "image2pipe",
                          "-c:v", "mjpeg", "-q:v", "2", "-"], input=con_sombra(pizarron()[0]).tobytes(), capture_output=True, check=True).stdout
    p = subprocess.Popen([sys.executable, str(copia / "plugin.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=copia,
                         env={"PATH": str(Path(FF).parent), "PYTHONPATH": str(AQUI.parents[3] / "src/plugins/sdk"), "BA_PLUGIN_DIR": str(copia), "HOME": str(tmp_path)})
    pedidos = []

    def mandar(d):
        p.stdin.write(json.dumps(d) + "\n")
        p.stdin.flush()

    def hasta(estado):
        fin = time.time() + 40
        while time.time() < fin:
            m = json.loads(p.stdout.readline())
            if m.get("t") == "llamar":
                pedidos.append((m["herramienta"], m["args"]))
                r = {"foto_fuente": {"texto": "", "imagen": base64.b64encode(jpg).decode(), "tipo": "image/jpeg"},
                     "oficio": {"vista": {"momentos": [{"id": "m1", "clave": "b1", "titulo": "Qué es", "estado": "hecho"},
                                                       {"id": "m2", "clave": "b2", "titulo": "Las partes", "estado": "actual"}]}}}
                mandar({"t": "respuesta", "n": m["n"], "ok": True, "resultado": r.get(m["herramienta"], {})})
            foto = ((m.get("valores") or {}).get("foto") or {}) if isinstance(m.get("valores"), dict) else {}
            if foto.get("estado") == estado:
                return foto
        raise AssertionError(f"no llegó a {estado}")

    def pedir(control, **args):
        mandar({"t": "pedido", "n": 100 + len(pedidos), "accion": "control", "args": {"nombre": control, "args": args}})

    try:
        pedir("sacar")
        assert hasta("error")["error"] == "camara"
        pedir("sacar", camara="Cámara del aula")
        lista = hasta("lista")
        assert Path(lista["archivo"]).read_bytes()[:2] == b"\xff\xd8"
        assert [h for h, _ in pedidos] == ["foto_fuente"] * 7  # y no se publicó nada
        pedir("ajustar", modo="papel", esquinas=[[0.1, 0.1], [0.9, 0.1], [0.9, 0.9], [0.1, 0.9]])
        assert hasta("lista")["archivo"] != lista["archivo"]
        pedir("sumar")
        assert hasta("sumada")["tema"] == "Las partes"
    finally:
        p.kill()
    herramienta, datos = pedidos[-1]
    assert herramienta == "documento_agregar" and datos["secciones"] == ["b2"] and datos["titulo"] == "Pizarrón: Las partes"
    assert json.loads((copia / "datos/ajustes.json").read_text(encoding="utf-8"))["camara"] == "Cámara del aula"

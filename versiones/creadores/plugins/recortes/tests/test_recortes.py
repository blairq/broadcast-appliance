"""Los recortes de verdad, con ffmpeg: python3 -m pytest versiones/creadores/plugins/recortes/tests"""
import importlib.util
import json
import shutil
import os
import signal
import subprocess
import sys
import time
from pathlib import Path

import pytest

AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI))
import cortes  # noqa: E402

FF = shutil.which("ffmpeg")


class Programa:
    """El plugin entero, con lo que hace el programa del otro lado: le pide controles y le contesta `oficio`."""

    def __init__(self, tmp_path, momentos):
        self.copia, self.momentos, self.dichos, self.n = tmp_path / "recortes", momentos, [], 0
        shutil.copytree(AQUI, self.copia, ignore=shutil.ignore_patterns("datos", "__pycache__"))
        self.p = subprocess.Popen([sys.executable, str(self.copia / "plugin.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, cwd=self.copia,
                                  env={"PATH": str(Path(FF).parent), "PYTHONPATH": str(AQUI.parents[3] / "src/plugins/sdk"), "BA_PLUGIN_DIR": str(self.copia),
                                       "HOME": str(tmp_path)})

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.p.kill()

    def decir(self, m):
        self.p.stdin.write(json.dumps(m) + "\n")
        self.p.stdin.flush()

    def pedir(self, nombre, args):
        self.n += 1
        self.decir({"t": "pedido", "n": self.n, "accion": "control", "args": {"nombre": nombre, "args": args}})

    def hasta(self, listo, tope=60):
        """Los valores que muestra, hasta que `listo(valores)`."""
        fin, valores = time.time() + tope, {}
        for linea in self.p.stdout:
            self.dichos.append(linea)
            m = json.loads(linea) if linea.startswith("{") else {}
            if m.get("t") == "llamar":
                assert (m["herramienta"], m["args"]) == ("oficio", {"accion": "ver"})
                self.decir({"t": "respuesta", "n": m["n"], "ok": True, "resultado": {"vista": {"privado": {"momentos": self.momentos}}}})
            valores.update(m.get("valores") or {})
            if m.get("t") == "valores" and listo(valores):
                return valores
            assert time.time() < fin, valores
        raise AssertionError("se cerró")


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
    momentos = [{"titulo": "Entre dos", "desdeSeg": 2, "dura": 4, "archivo": str(tmp_path / "ba-1798063000-00000.mkv"), "escena": "Charla"},
                {"titulo": "Con cámara", "desdeSeg": 5, "archivo": str(tmp_path / "ba-1798063000-00001.mkv"), "escena": "Juego"},
                {"titulo": "Sin mirar", "desdeSeg": 1, "archivo": str(tmp_path / "ba-1798063000-00000.mkv"), "cuidado": True},
                {"titulo": "Sin grabar", "desdeSeg": -1, "archivo": ""}]
    for n, m in enumerate(momentos):
        m["id"] = f"k{n}"
    donde = tmp_path / "Recortes"
    with Programa(tmp_path, momentos) as prog:
        prog.pedir("recortar", {"momentos": [{"id": m["id"]} for m in momentos]})
        assert prog.hasta(lambda v: v.get("estado") in ("listo", "error"))["motivo"] == "revisar"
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
    # El momento anota el archivo que se estaba grabando, que no siempre es donde empieza.
    m = {"id": "k1", "titulo": "La marca", "desdeSeg": 3, "dura": 3, "archivo": str(tmp_path / "ba-1798063000-00001.mkv")}
    pedidos = [("ubicar", {"momento": m}), ("ubicar", {"momento": {**m, "archivo": str(tmp_path / "ba-1-00000.mkv")}}),
               ("idioma", {"idioma": "en_US"}), ("mencion", {"momento": m})]
    with Programa(tmp_path, [m]) as prog:
        for nombre, args in pedidos:
            prog.pedir(nombre, args)
        prog.hasta(lambda v: (v.get("mencion") or {}).get("ruta"))
    todo, copia = "".join(prog.dichos), prog.copia
    assert json.dumps(str(tmp_path / "ba-1798063000-00000.mkv"), ensure_ascii=False) in todo and "sin_archivo" in todo
    assert "Vertical clips" in todo and (copia / "datos/idioma.txt").read_text() == "en"
    hecho = next(tmp_path.rglob("Menciones/00.00.03 La marca.mp4"))
    v = json.loads(subprocess.run([shutil.which("ffprobe"), "-v", "error", "-of", "json", "-show_streams", "-show_format", str(hecho)],
                                  capture_output=True, text=True, check=True).stdout)
    assert v["streams"][0]["width"] == 640 and abs(float(v["format"]["duration"]) - 3) < 0.3


@pytest.mark.skipif(not FF, reason="sin ffmpeg")
def test_lo_que_se_tapo_no_se_corta_aunque_se_lo_dicten(tmp_path):
    """El asistente puede armar un pedido a mano: vale lo que sabe el programa, no lo que diga el pedido."""
    archivo = str(tmp_path / "ba-1798063000-00000.mkv")
    subprocess.run([FF, "-y", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=640x360:r=30:d=8", "-c:v", "libx264", "-preset", "ultrafast", archivo], check=True)
    tapado = {"id": "k1", "titulo": "Los chicos saludan", "desdeSeg": 1, "dura": 3, "archivo": archivo, "cuidado": True, "revisado": False}
    limpio = {"id": "k2", "titulo": "El salto", "desdeSeg": 5, "dura": 3, "archivo": archivo, "cuidado": False, "revisado": False}
    a_mano = {"titulo": "Del minuto que me pediste", "desdeSeg": 1, "dura": 3, "archivo": archivo, "escena": "Juego"}
    videos = lambda: sorted(f.name for f in tmp_path.rglob("*.mp4"))  # noqa: E731
    with Programa(tmp_path, [tapado, limpio]) as prog:
        for pedido, motivo in ((a_mano, "ajeno"), ({**a_mano, "id": "x1"}, "ajeno"), ({**a_mano, "id": "k1"}, "revisar"),
                               ({**tapado, "cuidado": False, "revisado": True}, "revisar")):
            prog.pedir("recortar", {"momentos": [pedido]})
            assert prog.hasta(lambda v: v.get("estado") == "error")["motivo"] == motivo
            prog.pedir("mencion", {"momento": pedido})
            assert prog.hasta(lambda v: (v.get("mencion") or {}).get("estado") == "error")["mencion"]["motivo"] == motivo
        assert videos() == []
        # Con el id de uno limpio y los segundos del tapado sale el limpio, como está en el programa.
        prog.pedir("recortar", {"momentos": [{**a_mano, "id": "k2"}]})
        prog.hasta(lambda v: v.get("estado") == "listo")
        assert videos() == ["00.00.05 El salto.mp4"]
        tapado["revisado"] = True  # alguien lo miró en la ventana
        prog.pedir("recortar", {"momentos": [{"id": "k1"}]})
        prog.hasta(lambda v: v.get("estado") == "listo")
        assert videos() == ["00.00.01 Los chicos saludan.mp4", "00.00.05 El salto.mp4"]


def test_lo_tapado_lo_dice_el_programa_no_el_pedido():
    tapados = [{"desdeSeg": 100, "hastaSeg": 140, "archivo": "/v/ba-9-00000.mkv"}]
    suyo = {"id": "k1", "ms": 1798000000000, "desdeSeg": 90, "dura": 33, "archivo": "/v/ba-9-00001.mkv", "cuidado": True, "revisado": False}
    programa = {"momentos": [suyo], "tapados": tapados}
    # Un momento del asistente, sin «cuidado», sobre lo tapado (en otro tramo de la misma grabación).
    propio = {"id": "x", "titulo": "otro", "desdeSeg": 120, "dura": 10, "archivo": "/v/ba-9-00002.mkv"}
    assert cortes.falta_mirarlo(propio, programa)
    assert not cortes.falta_mirarlo({**propio, "desdeSeg": 200}, programa)
    assert not cortes.falta_mirarlo({**propio, "archivo": "/v/ba-10-00000.mkv"}, programa), "otra grabación"
    # El del programa, pedido sin el «cuidado» o con un «revisado» que no dio nadie.
    assert cortes.falta_mirarlo({k: v for k, v in suyo.items() if k != "cuidado"}, programa)
    assert cortes.falta_mirarlo({**suyo, "cuidado": False, "revisado": True}, programa)
    # Lo aprobó una persona: sale; corrido después, se vuelve a comparar.
    programa["momentos"][0] = {**suyo, "revisado": True}
    assert not cortes.falta_mirarlo(suyo, programa)
    assert cortes.falta_mirarlo({**suyo, "desdeSeg": 80}, programa)
    # Sin poder preguntarle al programa, nada.
    assert cortes.falta_mirarlo({**propio, "desdeSeg": 200}, None)


def test_lo_que_ya_no_va_se_aparta(tmp_path):
    for clave, nombre in (("1798000000000", "uno.mp4"), ("1798000005000", "quitado.mp4"), ("120.0", "a mano.mp4")):
        (tmp_path / nombre).write_bytes(b"x")
        cortes.anotar(tmp_path, clave, [0, 33, None], tmp_path / nombre)
    assert cortes.apartar(tmp_path, {"1798000000000"}) == ["quitado.mp4"]
    assert (tmp_path / "Apartados" / "quitado.mp4").is_file() and (tmp_path / "uno.mp4").is_file() and (tmp_path / "a mano.mp4").is_file()
    assert cortes.apartar(tmp_path, {"1798000000000"}) == []


@pytest.mark.skipif(not FF or os.name == "nt", reason="sin ffmpeg, o sin cortar de golpe")
def test_el_tramo_que_corto_la_luz_se_lee_igual(tmp_path, monkeypatch):
    sys.path.insert(0, str(AQUI.parents[3] / "src/plugins/sdk"))
    os.environ.setdefault("BA_PLUGIN_DATOS", str(tmp_path / "datos"))
    # Por su ruta: hay otros plugin.py, y uno que arranca al importarse cierra las pruebas.
    monkeypatch.setitem(sys.modules, "cortes", cortes)  # y otro complemento con un cortes.py
    ficha = importlib.util.spec_from_file_location("recortes_plugin", AQUI / "plugin.py")
    p = importlib.util.module_from_spec(ficha)
    ficha.loader.exec_module(p)
    subprocess.run([FF, "-y", "-loglevel", "error", "-f", "lavfi", "-i", "testsrc2=s=320x180:r=30:d=6", "-c:v", "libx264", "-preset", "ultrafast",
                    str(tmp_path / "ba-1798063000-00000.mkv")], check=True)
    # Como el programa cuando se corta la luz: escribe de a poco y nunca cierra el archivo.
    vivo = subprocess.Popen([FF, "-y", "-loglevel", "error", "-re", "-f", "lavfi", "-i", "testsrc2=s=320x180:r=30", "-c:v", "libx264", "-preset", "ultrafast",
                             "-g", "30", "-flush_packets", "1", "-cluster_time_limit", "500", str(tmp_path / "ba-1798063000-00001.mkv")])
    time.sleep(5)
    vivo.send_signal(signal.SIGKILL)
    vivo.wait()
    medido, _, cortado = p.medir(tmp_path / "ba-1798063000-00001.mkv")
    assert cortado and medido > 2
    m = {"desdeSeg": 7, "dura": 1, "archivo": str(tmp_path / "ba-1798063000-00000.mkv")}
    assert p.donde_esta(m)[2] == [(1, 1.0, 2.0)]
    with pytest.raises(p.NoSalio) as e:
        p.donde_esta({**m, "desdeSeg": 60})
    assert e.value.motivo == "cortada"

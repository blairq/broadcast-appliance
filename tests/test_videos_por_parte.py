"""El plugin «Un video por parte»: qué corta y, sobre todo, qué no deja pasar.

La grabación de prueba es verde con silencio en lo público y roja con un tono en lo reservado: si en un
video aparece un cuadro rojo o se oye el tono, se filtró algo que no se podía ver."""
import importlib.util
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
CARPETA = RAIZ / "assets" / "plugins" / "videos-por-parte"
T0 = 1_800_000_000_000


def _modulo(nombre, archivo):
    spec = importlib.util.spec_from_file_location(nombre, archivo)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


cortes = _modulo("cortes", CARPETA / "cortes.py")


def reg(*pares):
    return [{"que": q, "ms": ms} for q, ms in pares]


def test_lo_excluido():
    assert cortes.excluidos(reg(("abre", 0), ("intermedio", 10), ("reanuda", 20), ("reservada", 30), ("publica", 40))) == [(10, 20), (30, 40)]
    # De un cuarto intermedio directo a reservada: un solo rato.
    assert cortes.excluidos(reg(("intermedio", 10), ("reservada", 15), ("publica", 40))) == [(10, 40)]
    assert cortes.excluidos(reg(("reservada", 10)))[0] == (10, cortes.SIN_FIN)


def test_restar_agranda_con_el_resguardo():
    assert cortes.restar(0, 100, [(40, 50)], 5) == [{"desde": 0, "hasta": 35, "justo": False}, {"desde": 55, "hasta": 100, "justo": True}]
    assert cortes.restar(42, 48, [(40, 50)], 5) == []
    # Lo reservado terminó justo antes: igual se deja el resguardo.
    assert cortes.restar(52, 100, [(40, 50)], 5) == [{"desde": 55, "hasta": 100, "justo": True}]


def test_partes_del_orden():
    puntos = [{"n": 1, "titulo": "A", "inicio_ms": 10, "fin_ms": 20}, {"n": 2, "titulo": "B", "inicio_ms": 20, "fin_ms": 0},
              {"n": 3, "titulo": "sin tratar", "inicio_ms": 0}]
    p = cortes.partes_del_orden(puntos, reg(("levanta", 50)))
    assert [(x["n"], x["desde_ms"], x["hasta_ms"]) for x in p] == [(1, 10, 20), (2, 20, 50)]


def test_un_punto_que_se_retoma():
    puntos = [{"n": 1, "titulo": "A", "inicio_ms": 10_000, "fin_ms": 50_000,
               "veces": [{"desde": 10_000, "hasta": 20_000}, {"desde": 40_000, "hasta": 50_000}]},
              {"n": 2, "titulo": "B", "inicio_ms": 20_000, "fin_ms": 40_000, "veces": [{"desde": 20_000, "hasta": 40_000}]}]
    g = [{"archivo": "g.mkv", "desde_ms": 0, "hasta_ms": 60_000}]
    a, b = cortes.plan(cortes.partes_del_orden(puntos, []), g, [])
    assert [(t["inicio"], t["fin"]) for t in a["tramos"]] == [(10_000, 20_000), (40_000, 50_000)]
    assert [(t["inicio"], t["fin"]) for t in b["tramos"]] == [(20_000, 40_000)]


def test_reabierta_en_reserva_sigue_tapada():
    r = reg(("abre", 0), ("reservada", 10), ("levanta", 20), ("reabre", 30), ("publica", 40), ("levanta", 50), ("reabre", 60))
    assert cortes.excluidos(r) == [(10, 40)]


def test_nombres():
    assert cortes.nombre_de(1, {"n": 2, "expediente": "118/26", "titulo": 'Obras: "primera" etapa?'}) == "02 - 118-26 - Obras primera etapa"
    assert len(cortes.nombre_de(1, {"titulo": "ñandú " * 80}).encode()) <= 150


@pytest.fixture(scope="module")
def grabacion(tmp_path_factory):
    if not shutil.which("ffmpeg"):
        pytest.skip("sin ffmpeg")
    d = tmp_path_factory.mktemp("grab")
    a = d / "sesion.mkv"
    # 60 s, un cuadro clave cada 2 s; de 25 a 40, lo reservado.
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "color=c=green:s=160x90:r=25:d=60", "-f", "lavfi", "-i",
                    "sine=f=800:d=60", "-vf", "drawbox=c=red:t=fill:enable='between(t,25,40)'", "-af",
                    "volume=0:enable='not(between(t,25,40))'", "-c:v", "libx264", "-preset", "ultrafast", "-g", "50", "-bf", "2",
                    "-c:a", "aac", str(a)], check=True)
    return a


@pytest.fixture
def plugin(tmp_path, monkeypatch):
    destino = tmp_path / "videos-por-parte"
    shutil.copytree(CARPETA, destino, ignore=shutil.ignore_patterns("__pycache__"))
    monkeypatch.syspath_prepend(str(RAIZ / "src" / "plugins" / "sdk"))
    monkeypatch.syspath_prepend(str(destino))
    monkeypatch.chdir(destino)
    monkeypatch.setattr(sys, "argv", [str(destino / "plugin.py")])
    sys.modules.pop("cortes", None)
    m = _modulo("videos_plugin", destino / "plugin.py")
    m.plugin.config = json.loads((destino / "plugin.json").read_text(encoding="utf-8"))["config"]
    return m


def correr(m, grabaciones, puntos, registro, **args):
    m.plugin.llamar = lambda h, a=None, timeout=30: {
        "sesion_ver": {"registro": registro}, "orden_del_dia_ver": {"puntos": puntos}, "evento_grabaciones": {"grabaciones": grabaciones}}[h]
    m.cortar(args)
    fin = time.monotonic() + 60
    while m.estado()["fase"] == "separando" and time.monotonic() < fin:
        time.sleep(0.05)
    return m.estado()


def hay_rojo(archivo):
    crudo = subprocess.run(["ffmpeg", "-v", "error", "-i", str(archivo), "-vf", "scale=1:1", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"],
                           capture_output=True, check=True).stdout
    assert crudo
    return any(crudo[i] > 100 for i in range(0, len(crudo), 3))


def hay_tono(archivo):
    crudo = subprocess.run(["ffmpeg", "-v", "error", "-i", str(archivo), "-ac", "1", "-f", "s16le", "-"], capture_output=True, check=True).stdout
    return max(abs(int.from_bytes(crudo[i:i + 2], "little", signed=True)) for i in range(0, len(crudo) - 1, 2)) > 200


def test_el_que_siguio_en_reserva_lleva_su_rato_publico(plugin, grabacion, tmp_path):
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    rato = {"desde": T0 + 5_000, "hasta": T0 + 25_000}
    puntos = [{"n": 1, "titulo": "Obras", "estado": "reservado", "inicio_ms": rato["desde"], "fin_ms": rato["hasta"], "veces": [rato]}]
    e = correr(plugin, g, puntos, reg(("abre", T0), ("reservada", T0 + 25_000), ("publica", T0 + 40_000)), carpeta=str(tmp_path / "sal"))
    (uno,) = e["videos"]
    assert uno["archivo"] == "01 - Obras.mp4" and 15 <= uno["segundos"] <= 21  # hasta el resguardo de antes de la reserva
    assert not hay_rojo(tmp_path / "sal" / uno["archivo"]) and not hay_tono(tmp_path / "sal" / uno["archivo"])


def test_corta_sin_dejar_pasar_lo_reservado(plugin, grabacion, tmp_path):
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    puntos = [{"n": 1, "titulo": "Obras", "expediente": "118/26", "inicio_ms": T0 + 5_000, "fin_ms": T0 + 15_000},
              {"n": 2, "titulo": "Bicisenda", "inicio_ms": T0 + 15_000, "fin_ms": T0 + 55_000},
              {"n": 3, "titulo": "Sumario", "inicio_ms": T0 + 27_000, "fin_ms": T0 + 38_000}]
    e = correr(plugin, g, puntos, reg(("abre", T0), ("reservada", T0 + 25_000), ("publica", T0 + 40_000)), carpeta=str(tmp_path / "sal"))
    assert e["fase"] == "listo", e
    uno, dos, tres = e["videos"]
    assert uno["archivo"] == "01 - 118-26 - Obras.mp4" and 12 <= uno["segundos"] <= 17
    assert 15 <= dos["segundos"] <= 24  # de 13 a 22 y de 43 a 57
    assert tres["archivo"] == "" and tres["motivo"] == "reservada"
    # La carpeta se manda a la prensa: no dice qué se trató en reserva.
    indice = (tmp_path / "sal" / "videos.json").read_text(encoding="utf-8")
    assert "Bicisenda" in indice and "Sumario" not in indice and "reservada" not in indice
    for v in (uno, dos):
        assert not hay_rojo(tmp_path / "sal" / v["archivo"]) and not hay_tono(tmp_path / "sal" / v["archivo"])
    # Otra vez: pisa los suyos y no los duplica.
    ajeno = tmp_path / "sal" / "ajeno.mp4"
    ajeno.write_bytes(b"x")
    correr(plugin, g, puntos, [], carpeta=str(tmp_path / "sal"))
    assert len(list((tmp_path / "sal").glob("*.mp4"))) == 4 and ajeno.read_bytes() == b"x"


def test_si_el_archivo_no_dura_lo_anotado_no_corta(plugin, grabacion, tmp_path):
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 90_000}]
    e = correr(plugin, g, [{"n": 1, "titulo": "Obras", "inicio_ms": T0 + 5_000, "fin_ms": T0 + 15_000}], [], carpeta=str(tmp_path / "sal"))
    assert e["fase"] == "error" and e["descartadas"][0]["motivo"] == "dura_distinto"


def test_una_grabacion_larga_queda_en_varios_archivos(plugin, grabacion, tmp_path, monkeypatch):
    """La app anota el último, con la hora de toda la grabación: se usan todos, y lo que cruza se une."""
    monkeypatch.setattr(plugin, "TOLERANCIA_MS", 1500)
    subprocess.run(["ffmpeg", "-v", "error", "-i", str(grabacion), "-c", "copy", "-f", "segment", "-segment_time", "6",
                    "-reset_timestamps", "1", str(tmp_path / "ba-1791388471-%05d.mkv")], check=True)
    partes = sorted(tmp_path.glob("ba-1791388471-*.mkv"))
    assert len(partes) > 1
    total = plugin.herramientas.duracion(grabacion)
    fila = {"archivo": str(partes[-1]), "desde_ms": 0, "hasta_ms": round(total * 1000)}
    por = plugin._por_tramos([fila])
    assert [Path(g["archivo"]) for g in por] == partes and por[0]["desde_ms"] == 0 and por[1]["desde_ms"] == por[0]["hasta_ms"]
    # Con una pausa en el medio no se sabe a qué hora es cada cuadro: queda como estaba, y se descarta.
    assert plugin._por_tramos([{**fila, "hasta_ms": fila["hasta_ms"] + 60000}]) == [{**fila, "hasta_ms": fila["hasta_ms"] + 60000}]
    archivo, desde, hasta = plugin.herramientas.en_tramo(str(partes[-1]), 1, 3)
    assert (Path(archivo), desde, hasta) == (partes[0], 1, 3)


def test_partes_de_otro_sistema(plugin, grabacion, tmp_path):
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    partes = [{"titulo": "Set 1", "desde_ms": T0 + 2_000, "hasta_ms": T0 + 12_000}]
    e = correr(plugin, g, [], [], partes=partes, carpeta=str(tmp_path / "sal"), idioma="en")
    assert e["texto"] == "1 of 1 videos ready" and e["videos"][0]["archivo"] == "01 - Set 1.mp4"


def test_mientras_graba_lo_dice(plugin, grabacion):
    with pytest.raises(RuntimeError):
        correr(plugin, [{"archivo": str(grabacion), "desde_ms": T0}], [{"n": 1, "titulo": "A", "inicio_ms": T0, "fin_ms": T0 + 9}], [])
    assert plugin.estado()["fase"] == "error"


def test_el_corte_no_empieza_antes_de_lo_permitido(plugin, grabacion, tmp_path):
    """Sin resguardo que lo tape: justo después de lo reservado, el primer cuadro ya es de lo público."""
    plugin.plugin.config.update(antes_s=0, despues_s=0, resguardo_s=0.2)
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    registro = reg(("reservada", T0 + 25_000), ("publica", T0 + 40_000))
    puntos = [{"n": i, "titulo": f"P{i}", "inicio_ms": T0 + 30_000, "fin_ms": T0 + f} for i, f in ((1, 48_000), (2, 55_000))]
    puntos.append({"n": 3, "titulo": "P3", "inicio_ms": T0 + 18_000, "fin_ms": T0 + 33_000})
    e = correr(plugin, g, puntos, registro, carpeta=str(tmp_path / "sal"))
    assert all(v["archivo"] for v in e["videos"]), e
    for v in e["videos"]:
        assert not hay_rojo(tmp_path / "sal" / v["archivo"]) and not hay_tono(tmp_path / "sal" / v["archivo"]), v


def _sin_asamblea(grabaciones, falla="{\"modulo_no_incluido\": \"asamblea\"}"):
    """Como contesta el programa sin el módulo de la asamblea (OurMatch): Plugins.cpp manda como error la
    estructura que arma McpCore para una herramienta de un módulo que la versión no trae."""
    def llamar(h, a=None, timeout=30):
        if h in ("sesion_ver", "orden_del_dia_ver"):
            raise RuntimeError(falla)
        return {"evento_grabaciones": {"grabaciones": grabaciones}}[h]
    return llamar


def test_sin_el_modulo_de_la_asamblea_corta_igual(plugin, grabacion, tmp_path):
    """OurMatch 2.1.0: «Separar en N videos» daba error y no separaba nada, porque pedía la sesión."""
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    plugin.plugin.llamar = _sin_asamblea(g)
    partes = [{"titulo": "Norte - Sur", "desde_ms": T0 + 2_000, "hasta_ms": T0 + 12_000}]
    plugin.cortar({"partes": partes, "carpeta": str(tmp_path / "sal")})
    fin = time.monotonic() + 60
    while plugin.estado()["fase"] == "separando" and time.monotonic() < fin:
        time.sleep(0.05)
    e = plugin.estado()
    assert e["fase"] == "listo" and e["videos"][0]["archivo"] == "01 - Norte - Sur.mp4"
    # Sin partes y sin orden del día, dice que no hay qué cortar (no el error de la herramienta).
    with pytest.raises(RuntimeError) as sin:
        plugin.cortar({})
    assert "modulo_no_incluido" not in str(sin.value)


def test_si_la_sesion_no_se_puede_leer_no_corta(plugin, grabacion):
    """Con la asamblea presente, una falla al leer la sesión sigue frenando: no se sabe qué fue reservado."""
    g = [{"archivo": str(grabacion), "desde_ms": T0, "hasta_ms": T0 + 60_000}]
    plugin.plugin.llamar = _sin_asamblea(g, falla="«sesion_ver» no contestó en 30 s")
    with pytest.raises(RuntimeError):
        plugin.cortar({"partes": [{"titulo": "A", "desde_ms": T0 + 2_000, "hasta_ms": T0 + 12_000}]})
    assert plugin.estado()["fase"] == "error"

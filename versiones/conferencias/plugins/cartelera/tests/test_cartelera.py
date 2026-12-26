"""Lo que se dibuja, sin el programa: python3 -m pytest versiones/conferencias/plugins/cartelera/tests"""
import json
import re
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI))
import datos_de_pantalla as dp  # noqa: E402


def test_los_renglones_de_la_agenda():
    r = dp.renglones("09:00 | Apertura | Ana | ahora\n\n10:00 | Café |  | pausa\nsuelto")
    assert r == [{"hora": "09:00", "titulo": "Apertura", "quien": "Ana", "estado": "ahora"},
                 {"hora": "10:00", "titulo": "Café", "quien": "", "estado": "pausa"}]


def test_los_temas_son_los_de_la_ventana():
    qml = (AQUI.parents[3] / "src/app/qml/interfaces/Conferencias.qml").read_text("utf-8")
    for ident, colores in dp.TEMAS.items():
        suyos = dict(re.findall(r'(\w+): "(#[0-9a-f]{6})"', re.search(rf'id: "{ident}".*?color: \{{(.*?)\}}', qml, re.S)[1]))
        assert {k: suyos[k] for k in colores} == colores


def test_se_lee_en_todos_y_con_colores_elegidos():
    elegidos = [{"tema": t} for t in dp.TEMAS] + [{"fondo": f, "destacado": d} for f in ("#ffffff", "#000000", "#ff8261", "#777777") for d in ("#ffff00", "#101010", "#8a8a8a")]
    for v in elegidos:
        c = dp.colores(v)
        assert dp.contraste(c["tinta"], c["fondo"]) >= 4.5 and dp.contraste(c["sobreAcento"], c["acento"]) >= 4.4, v


def test_un_valor_raro_no_rompe():
    assert dp.colores({"tema": "otro", "fondo": "rojo"}) == dp.TEMAS["escenario"]
    assert dp.cuantos({"cuantas": "muchas"}) == 7 and dp.cuantos({"cuantas": 99}) == 10


def test_los_logos_que_ya_no_estan_se_saltean(tmp_path):
    for n in ("uno.png", "dos á.svg"):
        (tmp_path / n).write_bytes(b"x")
    r = dp.logos(f"{tmp_path / 'uno.png'}\n\n/no/esta.png\n{tmp_path / 'dos á.svg'}")
    assert len(r) == 2 and all(x.startswith("file:///") for x in r) and "%C3%A1" in r[1]
    assert len(dp.logos("\n".join([str(tmp_path / "uno.png")] * 20))) == 8


def test_los_datos_entran_en_los_dibujos():
    malo = {"titulo": 'Comillas "\\ y </script> ({}) /*DATOS*/', "renglones": []}
    for archivo in ("programa.qml", "ahora.qml", "auspiciantes.qml"):
        qml = dp.armar((AQUI / archivo).read_text("utf-8"), malo)
        assert json.loads(re.search(r"var d: \((.*)\)\n", qml)[1]) == malo

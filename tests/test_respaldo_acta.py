"""El plugin «respaldo-acta»: la carpeta que se entrega cuando alguien discute el acta."""
import hashlib
import importlib.util
import json
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parents[1]
_ficha = importlib.util.spec_from_file_location("respaldo", RAIZ / "assets/plugins/respaldo-acta/respaldo.py")
respaldo = importlib.util.module_from_spec(_ficha)
_ficha.loader.exec_module(respaldo)


@pytest.fixture
def reunion(tmp_path):
    acta, video = tmp_path / "acta-2026-10-03.html", tmp_path / "video" / "asamblea.mkv"
    video.parent.mkdir()
    acta.write_text("<h1>Acta</h1>", encoding="utf-8")
    video.write_bytes(b"\x1aE\xdf\xa3" * 5000)
    return tmp_path / "respaldo", acta, video


def test_se_arma_y_da_igual_al_comprobarla(reunion):
    carpeta, acta, video = reunion
    pasos = []
    r = respaldo.armar(str(carpeta), [str(acta)], [str(video)], avisar=lambda q, p: pasos.append(p))
    assert not (carpeta / "grabaciones").exists(), "sin pedirlo no se copia el video"
    huellas = (carpeta / "huellas.txt").read_text(encoding="utf-8")
    assert f"{hashlib.sha256(video.read_bytes()).hexdigest()}  asamblea.mkv\n" in huellas
    assert r["codigo"] in (carpeta / "constancia.html").read_text(encoding="utf-8")
    assert r["codigo"].replace(" ", "").lower() == hashlib.sha256(huellas.encode()).hexdigest()[:32]
    assert pasos == sorted(pasos) and pasos[-1] == 1.0
    c = respaldo.comprobar(str(carpeta), [str(video)])
    assert c["ok"] and c["codigo"] == r["codigo"]


def test_se_nota_lo_que_cambia_y_lo_que_falta(reunion):
    carpeta, acta, video = reunion
    respaldo.armar(str(carpeta), [str(acta)], [str(video)], copiar=True)
    assert respaldo.comprobar(str(carpeta))["ok"], "con el video adentro no hace falta nada más"
    (carpeta / acta.name).write_text("<h1>Otra</h1>", encoding="utf-8")
    (carpeta / "grabaciones" / "asamblea.mkv").unlink()
    c = respaldo.comprobar(str(carpeta))
    assert not c["ok"] and c["cambiaron"] == [acta.name] and c["faltan"] == ["grabaciones/asamblea.mkv"]


def test_junta_lo_de_ese_dia_y_nunca_los_codigos(tmp_path):
    for n in ("acta-2026-10-03.html", "acta-2026-10-03 firmada.pdf", "resumen-2026-10-03.txt", "votaciones-2026-10-03.json", "acta-2025-10-01.html", "codigos-2026-10-03.html"):
        (tmp_path / n).write_text(n, encoding="utf-8")
    assert [Path(p).name for p in respaldo.juntar(str(tmp_path), "2026-10-03")] == [
        "acta-2026-10-03 firmada.pdf", "acta-2026-10-03.html", "resumen-2026-10-03.txt", "votaciones-2026-10-03.json"]
    assert len(respaldo.juntar(str(tmp_path), "2026-10-03", incluir=())) == 2, "solo el acta"
    with pytest.raises(ValueError, match="hacer el acta"):
        respaldo.juntar(str(tmp_path), "2024-01-01")


def test_retocar_la_lista_no_engania(reunion):
    """Quien cambia el acta puede rehacer huellas.txt: el código que se saca de los archivos ya no es el firmado."""
    carpeta, acta, video = reunion
    firmado = respaldo.armar(str(carpeta), [str(acta)], [str(video)])["codigo"]
    assert respaldo.comprobar(str(carpeta))["codigo"] == firmado, "sin el video a mano se usa su huella anotada"
    viejo = hashlib.sha256((carpeta / acta.name).read_bytes()).hexdigest()
    (carpeta / acta.name).write_text("<h1>Otra</h1>", encoding="utf-8")
    assert respaldo.comprobar(str(carpeta))["codigo"] != firmado
    lista = carpeta / "huellas.txt"
    lista.write_text(lista.read_text(encoding="utf-8").replace(viejo, hashlib.sha256(b"<h1>Otra</h1>").hexdigest()), encoding="utf-8")
    c = respaldo.comprobar(str(carpeta), [str(video)])
    assert c["ok"] and c["codigo"] != firmado
    assert firmado not in (carpeta / "comprobar.html").read_text(encoding="utf-8"), "la página no trae el código escrito"


def test_la_firmada_no_se_pisa(reunion):
    carpeta, acta, _ = reunion
    uno = respaldo.armar(str(carpeta), [str(acta)])
    acta.write_text("<h1>Corregida</h1>", encoding="utf-8")
    dos = respaldo.armar(str(carpeta), [str(acta)])
    assert dos["carpeta"] == str(carpeta) + "-2" and dos["codigo"] != uno["codigo"]
    assert respaldo.comprobar(str(carpeta))["codigo"] == uno["codigo"]


def test_dice_de_quien_es_con_su_color_y_su_logo(reunion):
    carpeta, acta, _ = reunion
    votos, logo = acta.with_name("votaciones-2026-10-03.json"), acta.with_name("logo.png")
    votos.write_text(json.dumps({"entidad": "Los <Tilos>", "tipo": "ordinaria", "dia": "2026-10-03", "votaciones": []}), encoding="utf-8")
    logo.write_bytes(b"\x89PNG")
    respaldo.armar(str(carpeta), [str(acta), str(votos)], marca={"color": "#2f6b35", "logo": str(logo)})
    for n in ("constancia.html", "comprobar.html"):
        t = (carpeta / n).read_text(encoding="utf-8")
        assert "Los &lt;Tilos&gt; · Asamblea ordinaria del 03/10/2026" in t and "--color:#2f6b35" in t and "data:image/png;base64," in t
    otra = respaldo.armar(str(carpeta), [str(acta)], marca={"color": "red;}", "logo": "/no/existe.png"})
    assert "--color:#111111" in Path(otra["constancia"]).read_text(encoding="utf-8")


def test_dos_con_el_mismo_nombre(tmp_path):
    for d in ("a", "b"):
        (tmp_path / d).mkdir()
        (tmp_path / d / "acta & nota.html").write_text(d, encoding="utf-8")
    r = respaldo.armar(str(tmp_path / "r"), [str(tmp_path / d / "acta & nota.html") for d in ("a", "b")])
    assert [x["archivo"] for x in r["archivos"]] == ["acta & nota.html", "acta & nota-2.html"]
    assert "acta &amp; nota.html" in (tmp_path / "r" / "constancia.html").read_text(encoding="utf-8")


def test_una_lista_retocada_no_lee_afuera(reunion):
    carpeta, acta, _ = reunion
    respaldo.armar(str(carpeta), [str(acta)])
    (carpeta / "huellas.txt").write_text("0" * 64 + "  ../acta-2026-10-03.html\n", encoding="utf-8")
    assert respaldo.comprobar(str(carpeta))["cambiaron"] == ["../acta-2026-10-03.html"]


def test_sin_acta_o_sin_respaldo_lo_dice_en_su_idioma(tmp_path):
    with pytest.raises(ValueError, match="hacer el acta"):
        respaldo.armar(str(tmp_path / "r"), [str(tmp_path / "no.html")])
    with pytest.raises(ValueError, match="no backup"):
        respaldo.comprobar(str(tmp_path), idioma="en")


def test_los_dos_idiomas_dicen_lo_mismo():
    assert respaldo.TEXTOS["es"].keys() == respaldo.TEXTOS["en"].keys()
    assert all(respaldo.TEXTOS["en"].values())

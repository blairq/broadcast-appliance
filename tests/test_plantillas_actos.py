"""Las plantillas de un acto: nada por completar llega a la pantalla, y las escenas del apuro están a mano."""
import json
import pathlib

import pytest

DEMO = pathlib.Path(__file__).resolve().parents[1] / "assets/demo"
ACTOS = [DEMO / x for x in ("es/Colación de grado", "es/Acto institucional o colación",
                            "en/Graduation ceremony", "en/Official ceremony or graduation")]


def evento(d):
    return json.loads(next((d / "Eventos").glob("*/evento.json")).read_text(encoding="utf-8"))


@pytest.mark.parametrize("d", ACTOS, ids=lambda d: d.name)
def test_nada_por_completar_sale_al_aire(d):
    cues = [c for b in evento(d)["bloques"] for c in b["cues"]]
    for c in cues:
        assert "‹" not in json.dumps(c.get("datos"), ensure_ascii=False), c["texto"]
        assert c["datos"].get("grafico") != "zocalo", "quién habla sale de la lista de autoridades"
    assert "‹" not in (d / "Config/app.json").read_text(encoding="utf-8")


@pytest.mark.parametrize("d", ACTOS, ids=lambda d: d.name)
def test_las_escenas(d):
    escenas = json.loads((d / "Config/app.json").read_text(encoding="utf-8"))["scenes"]
    assert len(escenas) <= 9, "las que un acto no usa tapan a las que se buscan en un apuro"
    lamina = escenas[-1]
    assert [x["settings"].get("grafico") for x in lamina["sources"]][1:] == ["lamina-egresado"], "la del salón va última, sin zócalo encima"
    mural = next(e for e in escenas if e["name"] == "Mural")
    assert len(mural["sources"]) == 2, "solo el fondo y los nombres: la bandera tapaba el título"
    elegidas = json.loads((d / "Config/oficio.json").read_text(encoding="utf-8"))["nombres"]["opciones"]
    assert {elegidas["escenaEntrega"], elegidas["escenaSinImagen"]} <= {e["name"] for e in escenas}


@pytest.mark.parametrize("d", ACTOS, ids=lambda d: d.name)
def test_el_mural_tiene_su_momento_antes_del_cierre(d):
    penultimo = evento(d)["bloques"][-2]
    assert any(c["datos"].get("escena") == "Mural" for c in penultimo["cues"])

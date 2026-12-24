"""Las plantillas de OurSummit: lo que la ventana busca en ellas está, y no traen gente ni guion de relleno."""
import json
import re

import pytest

NOMBRES = {"es": ("Láminas", "Programa", "Auspiciantes"), "en": ("Slides", "Programme", "Sponsors")}


@pytest.mark.parametrize("idioma", NOMBRES)
def test_las_cuatro_traen_lo_que_usa_la_ventana(repo_root, idioma):
    propias = sorted((repo_root / "versiones/conferencias/plantillas" / idioma).iterdir())
    version = json.loads((repo_root / "versiones/conferencias/version.json").read_text(encoding="utf-8"))
    assert {json.loads((p / "configuracion.json").read_text(encoding="utf-8"))["plantillaDatos"]["escenario"] for p in propias} == set(version["plantillas"])
    for p in propias:
        madre = repo_root / "assets/demo" / idioma / p.name
        assert madre.is_dir(), p.name  # se instala encima de esa: los gráficos y las imágenes salen de ahí
        t = (p / "Config/app.json").read_text(encoding="utf-8")
        escenas = {s["name"]: s["sources"] for s in json.loads(t)["scenes"]}
        assert set(NOMBRES[idioma]) <= set(escenas)
        for s in json.loads((madre / "Config/app.json").read_text(encoding="utf-8"))["scenes"]:
            assert s["name"] in escenas or s["name"] == "PDF"
        graficos = {f["settings"]["grafico"] for fs in escenas.values() for f in fs if "grafico" in f["settings"]}
        assert {"pregunta", "zocalo", "plugin-cartelera-programa", "plugin-cartelera-auspiciantes"} <= graficos
        assert all((madre / "Graficos" / g).is_dir() for g in graficos if not g.startswith("plugin-"))
        assert all((madre / a).is_file() for a in re.findall(r"Media/[\w.-]+", t))
        assert json.loads((p / "Config/plugins.json").read_text(encoding="utf-8"))["activos"] == ["cartelera"]
        for e in (madre / "Eventos").iterdir():
            suyo = p / "Eventos" / e.name
            assert json.loads((suyo / "padron.json").read_text(encoding="utf-8")) == {"gente": []}
            assert json.loads((suyo / "evento.json").read_text(encoding="utf-8"))["bloques"] == []


def test_la_ventana_las_busca_con_esos_nombres(repo_root):
    qml = repo_root / "src/app/qml/interfaces"
    assert 'qsTr("Programa")' in (qml / "Conferencias.qml").read_text(encoding="utf-8")
    assert 'qsTr("Auspiciantes")' in (qml / "trabajo/Auspiciantes.qml").read_text(encoding="utf-8")

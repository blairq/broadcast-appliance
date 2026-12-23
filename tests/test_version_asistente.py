"""El asistente de cada versión (versiones/<id>/asistente/): su flujo de trabajo y su prompt."""

import json
import re
import sys
import xml.etree.ElementTree as ET

import pytest

from test_versiones import DERIVADOS, INTERFACES, RAIZ, _afuera

sys.path.insert(0, str(RAIZ / "tools/generar"))
import workflows  # noqa: E402

IDIOMAS = ("es", "en")
FIJAS = {"es": {"Inicio", "Trabajo", "Salir en vivo"}, "en": {"Start", "Work", "Go live"}}
ETAPAS = ["dias_antes", "una_hora_antes", "durante", "imprevistos", "cierre", "despues"]
# Las de los flujos que su responsable todavía no reescribió: se borran cuando no quede ninguno.
ETAPAS_VIEJAS = ["antes", "durante", "despues"]
# Lo que tiene que decir de la transmisión todo sistema que trae YouTube, y en qué etapa.
TRANSMISION = {
    "transmision_cuenta": "dias_antes",
    "transmision_vivo": "dias_antes",
    "transmision_prueba": "una_hora_antes",
    "transmision_senal": "una_hora_antes",
    "transmision_aire": "durante",
    "transmision_control": "durante",
    "transmision_corte": "imprevistos",
    "transmision_fin": "cierre",
    "transmision_revisar": "despues",
}
# La hace el hilo de los datos de cada oficio (src/app/oficio): los prompts la nombran con un «si la tenés».
OPCIONALES = {"oficio"}


def _carpeta(ident, idioma):
    return RAIZ / "versiones" / ident / "asistente" / idioma


def _flujo(ident, idioma):
    return json.loads((_carpeta(ident, idioma) / "workflow.json").read_text(encoding="utf-8"))


def _pasos(w):
    return [p for e in w["etapas"] for p in e["pasos"]]


def _pantallas(ident, idioma):
    """Los títulos de `pasos` de la ventana del oficio, en ese idioma."""
    oficio = DERIVADOS[ident]["interfaz"]
    t = (INTERFACES / f"{oficio}.qml").read_text(encoding="utf-8")
    titulos = re.findall(r'\{ titulo: qsTr\("([^"]+)"', t[t.index("    pasos: [") :])
    if idioma == "es":
        return set(titulos)
    raiz = ET.parse(RAIZ / f"i18n/ba_{idioma}.ts").getroot()
    ctx = next(c for c in raiz.iter("context") if c.findtext("name") == oficio)
    traducidos = {m.findtext("source"): m.findtext("translation") for m in ctx.iter("message")}
    return {traducidos.get(x) for x in titulos}


def _herramientas():
    """{herramienta: módulo o ""}: las que registra el programa y de quién es cada una."""
    nombres = set()
    for f in (RAIZ / "src/app").rglob("*.cpp"):
        if "tests" not in f.parts:
            nombres |= set(re.findall(r'\bname = "([a-z_0-9]+)"', f.read_text(encoding="utf-8")))
    t = (RAIZ / "src/core/modulos/Modulos.cpp").read_text(encoding="utf-8")
    t = t[t.index("c = {") : t.index("return c;")]
    de = {}
    for m in re.split(r'\n        \{"', t)[1:]:
        de[m.split('"')[0]] = re.findall(r'"([a-z_0-9]+)"', re.findall(r"\{([^{}]*)\}\}", m)[-1])
    return {n: next((m for m, l in de.items() if any(n == h or (h.endswith("_") and n.startswith(h)) for h in l)), "") for n in nombres}


HERRAMIENTAS = _herramientas()


@pytest.mark.parametrize("idioma", IDIOMAS)
@pytest.mark.parametrize("ident", DERIVADOS)
def test_el_flujo_esta_completo(ident, idioma):
    w = _flujo(ident, idioma)
    assert set(w) == {"titulo", "objetivo", "resultado", "roles", "etapas"}
    etapas = [e["id"] for e in w["etapas"]]
    nuevo = etapas != ETAPAS_VIEJAS
    assert not nuevo or etapas == ETAPAS
    roles, pasos = {r["id"] for r in w["roles"]}, _pasos(w)
    assert len({p["id"] for p in pasos}) == len(pasos)
    de = {p["id"]: e["id"] for e in w["etapas"] for p in e["pasos"]}
    for p in pasos:
        campos = {"id", "nombre", "quien", "pantalla", "que", "resultado"} | ({"toca", "comprueba"} if nuevo else set())
        campos |= {"cuando"} if de[p["id"]] == "imprevistos" else set()
        assert set(p) - {"falta"} == campos, p["id"]
        assert p["quien"] and set(p["quien"]) <= roles, p["id"]
        assert all(p[c].strip() for c in set(p) - {"quien"}), p["id"]
    assert {q for p in pasos for q in p["quien"]} == roles, "un rol que no hace nada"
    if nuevo and "youtube" not in _afuera(DERIVADOS[ident]):
        assert {i: de.get(i) for i in TRANSMISION} == TRANSMISION, "los pasos de la transmisión"


@pytest.mark.parametrize("idioma", IDIOMAS)
@pytest.mark.parametrize("ident", DERIVADOS)
def test_cada_paso_nombra_una_pantalla_que_existe(ident, idioma):
    hay = FIJAS[idioma] | _pantallas(ident, idioma)
    assert {p["pantalla"] for p in _pasos(_flujo(ident, idioma))} - hay == set()


@pytest.mark.parametrize("ident", DERIVADOS)
def test_los_idiomas_dicen_lo_mismo(ident):
    forma = [[(p["id"], p["quien"], "falta" in p) for p in _pasos(_flujo(ident, i))] for i in IDIOMAS]
    assert forma[0] == forma[1]
    nombradas = [set(re.findall(r"`([^`]+)`", (_carpeta(ident, i) / "prompt.md").read_text(encoding="utf-8"))) for i in IDIOMAS]
    assert nombradas[0] == nombradas[1]


@pytest.mark.parametrize("idioma", IDIOMAS)
@pytest.mark.parametrize("ident", DERIVADOS)
def test_el_prompt_nombra_herramientas_que_la_version_trae(ident, idioma):
    t = (_carpeta(ident, idioma) / "prompt.md").read_text(encoding="utf-8")
    nombradas = set(re.findall(r"`([a-z]+(?:_[a-z]+)+|status|invitacion|oficio)`", t)) - OPCIONALES
    assert nombradas
    assert sorted(nombradas - set(HERRAMIENTAS)) == []
    assert sorted(n for n in nombradas if HERRAMIENTAS[n] in _afuera(DERIVADOS[ident])) == []


def test_cada_prompt_es_propio():
    textos = [(_carpeta(i, "es") / "prompt.md").read_text(encoding="utf-8") for i in DERIVADOS]
    primeros = [t.split("\n")[1] for t in textos]
    assert len(set(primeros)) == len(DERIVADOS)
    for idioma in IDIOMAS:
        marco = (RAIZ / f"assets/idiomas/{idioma}/prompts/sistema.md").read_text(encoding="utf-8")
        assert set(re.findall(r"%\d", marco)) == {"%1", "%2", "%3", "%4"}
        for i in DERIVADOS:
            t = (_carpeta(i, idioma) / "prompt.md").read_text(encoding="utf-8")
            assert DERIVADOS[i]["nombre"] not in t, "el nombre sale de version.json"


def test_el_documento_esta_al_dia():
    assert workflows.SALIDA.read_text(encoding="utf-8") == workflows.documento(), "corré tools/generar/workflows.py"

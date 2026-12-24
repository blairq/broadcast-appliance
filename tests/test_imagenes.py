"""Los prompts de las ilustraciones (docs/IMAGE-PROMPTS.md) salen de assets/imagenes/pedidos.json y están completos."""
import pathlib
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(RAIZ / "tools/generar"))
import imagenes  # noqa: E402


def test_los_documentos_estan_al_dia():
    viejos = [str(r.relative_to(RAIZ)) for r, t in imagenes.documentos().items() if not r.is_file() or r.read_text(encoding="utf-8") != t]
    assert not viejos, "corré tools/generar/imagenes.py"


def test_cada_ilustracion_tiene_su_prompt():
    inicio = RAIZ / "src/app/qml/interfaces/inicio"
    for sistema in imagenes.P["sistemas"]:
        con = {x["archivo"] for x in imagenes.trabajos(sistema)} | {"carga.jpg"}  # la de carga es un recorte
        assert {f.name for f in (inicio / sistema).glob("*.jpg")} <= con, sistema

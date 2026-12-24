"""La página web propia de cada versión (versiones/<id>/web/): que esté completa, que los colores
sean los de su ventana y que no salga al público lo que no tiene que salir."""

import json
import re
import subprocess
import sys

import pytest

from test_versiones import DERIVADOS, RAIZ

sys.path.insert(0, str(RAIZ / "tools/web"))
import vista  # noqa: E402

CON_PAGINA = [v for v in sorted(DERIVADOS) if (RAIZ / "versiones" / v / "web/portada.html").is_file()]
# Lo que publica el programa (evento/EventoWeb.cpp): una regla sobre otra clave no taparía nada.
CLAVES = {"nombre", "bajada", "seccion", "siguiente", "secciones", "habla", "oradores", "preguntas", "votacion", "vivos", "aviso",
          "documentos", "ordenDelDia", "quorum", "asistencia", "asamblea", "oficio", "info", "enLaSala", "inscripcion"}


def _web(ident, archivo):
    return (RAIZ / "versiones" / ident / "web" / archivo).read_text(encoding="utf-8")


def test_reglas_de_todas():
    for ident in DERIVADOS:
        r = json.loads(_web(ident, "reglas.json"))
        assert set(r) == {"ocultar", "con_clave"}, ident
        assert {x.split(".")[0] for x in r["ocultar"]} <= CLAVES, ident
        assert {x for x in r["con_clave"] if not x.startswith("oficio.")} <= CLAVES, f"{ident}: con_clave lleva claves de arriba o una parte del oficio"


def test_colores_al_dia():
    r = subprocess.run([sys.executable, str(RAIZ / "tools/web/temas.py"), "--revisar"], capture_output=True, text=True, check=False)
    assert r.returncode == 0, r.stdout + "corré tools/web/temas.py"


@pytest.mark.parametrize("ident", CON_PAGINA)
def test_archivos_de_la_pagina(ident):
    html = _web(ident, "portada.html")
    # Todo sale de la sala: nada de otro sitio (anda sin internet y no le avisa a nadie quién mira).
    for url in re.findall(r'(?<![\w-])(?:src|href)="([^"]+)"', html):
        assert url.startswith(("/", "#")) and not url.startswith("//"), url
        if m := re.match(r"/evento/_/propio/(.+)", url):
            assert (RAIZ / "versiones" / ident / "web" / m[1]).is_file(), url
    assert "style=" not in html and "onclick=" not in html
    pagina = _web(ident, "pagina.js")
    cajas = set(re.findall(r'data-caja="([\w-]+)"', html))
    assert cajas, "la portada no tiene ninguna caja"
    faltan = {c for c in cajas if not re.search(rf'(?<![\w.]){re.escape(c)}(?=\s*[:,(\n])|"{re.escape(c)}"\s*:', pagina[pagina.rindex("Oficio.pagina("):])}
    assert not faltan, f"cajas que pagina.js no llena: {faltan}"
    assert "innerHTML" not in pagina, "el texto lo escribe una persona: va con h(), nunca como HTML"


def _textos(v):
    """Todo texto del ejemplo que una persona reconocería (los ids y las palabras de estado, no)."""
    if isinstance(v, dict):
        return {t for k, x in v.items() if k != "estado" for t in _textos(x)}
    if isinstance(v, list):
        return {t for x in v for t in _textos(x)}
    return {v} if isinstance(v, str) and len(v) > 8 else set()


@pytest.mark.parametrize("ident", CON_PAGINA)
@pytest.mark.parametrize("idioma", ["es", "en"])
def test_lo_reservado_no_se_publica(ident, idioma):
    assert (RAIZ / f"tests/paginas/{ident}.{idioma}.json").is_file(), "falta el evento de ejemplo"
    e = vista.ejemplo(ident, idioma)
    publico, reservado = vista.recortar(ident, e)
    secreto = _textos(reservado)
    afuera = json.dumps(publico, ensure_ascii=False)
    assert not [t for t in secreto if json.dumps(t, ensure_ascii=False)[1:-1] in afuera]
    if "nombre" in json.loads(_web(ident, "reglas.json"))["con_clave"]:
        # El título del evento también es reservado: no puede quedar escrito en el HTML.
        assert "{{titulo}}" not in _web(ident, "portada.html") and "{{descripcion}}" not in _web(ident, "portada.html")

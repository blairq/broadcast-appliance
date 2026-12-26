"""El tablero de la votación (assets/graficos/tablero-votacion) carga y dibuja en todas sus formas."""
from __future__ import annotations

import json
import os
from pathlib import Path

import pytest

GENTE = [("Rosa Medina", "afirmativo"), ("Julián Ferreyra Ocampo", "negativo"), ("Silvina Gauna", "abstencion"),
         ("Pablo Ríos", "no_participa"), ("Nora Ibáñez", "")]


@pytest.fixture(scope="module")
def grafico(repo_root: Path):
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    pytest.importorskip("PySide6.QtQuick")
    from PySide6.QtCore import QUrl
    from PySide6.QtGui import QGuiApplication
    from PySide6.QtQuick import QQuickView

    app = QGuiApplication.instance() or QGuiApplication([])
    vista = QQuickView()
    avisos: list[str] = []
    vista.engine().warnings.connect(lambda l: avisos.extend(w.toString() for w in l))
    vista.setSource(QUrl.fromLocalFile(str(repo_root / "assets/graficos/tablero-votacion/grafico.qml")))
    assert vista.rootObject() is not None, [e.toString() for e in vista.errors()]
    return app, vista, avisos


def _textos(item) -> list[str]:
    t = item.property("text") if item.isVisible() else None
    out = [t] if isinstance(t, str) and t else []
    for h in item.childItems():
        out += _textos(h)
    return out


def _poner(grafico, votos, forma="auto", **mas):
    app, vista, avisos = grafico
    avisos.clear()
    raiz = vista.rootObject()
    datos = dict(sinEntrada=True, avance=1.0, forma=forma, asunto="Bicisenda", votos=json.dumps(votos), afirmativos="1",
                 negativos="1", abstenciones="1", noParticipan="1", resultado="", aprobado="", coloresVersion="", reservado="", opciones="")
    for k, v in (datos | mas).items():
        raiz.setProperty(k, v)
    vista.show()
    app.processEvents()
    assert not avisos, avisos
    return _textos(raiz)


def _votos(con_lugar: bool):
    return [{"nombre": n, "grupo": "Vecinal", "banca": str(i + 1), "voto": v}
            | ({"x": i * 1.4 - 2.8, "y": -2.0 - (i % 2)} if con_lugar else {}) for i, (n, v) in enumerate(GENTE)]


def test_todas_las_formas(grafico, repo_root: Path):
    ficha = json.loads((repo_root / "assets/graficos/tablero-votacion/grafico.json").read_text(encoding="utf-8"))
    formas = next(p["opciones"] for p in ficha["parametros"] if p["clave"] == "forma")
    assert "auto" in formas
    for f in formas:
        for lugar in (True, False):
            assert "Bicisenda" in " ".join(_poner(grafico, _votos(lugar), f))


def test_la_sala_y_la_lista(grafico):
    """En la sala, cada banca con su número; en la lista, cada uno con su nombre."""
    sala = _poner(grafico, _votos(True))
    assert {str(i + 1) for i in range(len(GENTE))} <= set(sala)
    lista = " ".join(_poner(grafico, _votos(True), "lista", resultado="APROBADO", aprobado="si"))
    for n, _ in GENTE:
        assert n in lista


def test_mientras_se_vota_no_se_sabe_que(grafico):
    """Cambiar un voto no cambia lo que se lee hasta proclamar."""
    unos = _votos(True)
    otros = [v | {"voto": "negativo" if v["voto"] else ""} for v in unos]
    for f in ("auto", "lista", "totales", "franja"):
        assert _poner(grafico, unos, f) == _poner(grafico, otros, f)


def test_colores_rotos_no_lo_tiran(grafico):
    assert _poner(grafico, _votos(True), coloresVersion="{no es json")


def test_reparto_reservado_sin_barras_en_cero(grafico):
    """Una secreta con muy pocos votos no dice el reparto: no salen «A favor 0», «En contra 0» al aire."""
    nota = "Fue secreta y votaron muy pocos: no se dice cuántos votos tuvo cada opción."
    for f in ("totales", "franja"):
        texto = _poner(grafico, [], f, resultado="Resultó elegido: Lista Azul", afirmativos="", negativos="", abstenciones="",
                       noParticipan="0", reservado=nota)
        assert "Resultó elegido: Lista Azul" in texto
        assert "A favor" not in texto and "En contra" not in texto and "0" not in texto, (f, texto)
    assert nota in _poner(grafico, [], "totales", resultado="Aprobado", reservado=nota)

"""La pantalla de trabajo de los carteles sin ninguna lista de precios (una sala de espera): el buscador
escondido y su fila se corrían el ancho uno al otro sin parar, y la ventana no respondía más.
La abre con tools/dev/ver-interfaz.py; sin PySide6 se saltea."""
import importlib.util
import json
import subprocess
import sys
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
VISTA = {"listas": [], "cambios": [], "pie": "", "moneda": "$", "turnos": [], "avisos": [], "placas": [], "pantallas": [], "feriados": [],
         "privado": {"faltan": [], "guardadas": [], "dudas": [], "planilla": None, "volver": "", "prueba": None, "programados": [],
                     "proximos": [], "historial": [], "teles": [], "avisos": []}}


def test_sin_listas_de_precios_la_pantalla_abre(tmp_path):
    if importlib.util.find_spec("PySide6") is None:
        pytest.skip("sin PySide6")
    (tmp_path / "datos.json").write_text(json.dumps({"oficio.vista": VISTA}), encoding="utf-8")
    try:
        r = subprocess.run([sys.executable, str(RAIZ / "tools/dev/ver-interfaz.py"), "Senaletica", "--pantalla", "trabajo",
                            "--datos", str(tmp_path / "datos.json"), "--salida", str(tmp_path)],
                           capture_output=True, text=True, encoding="utf-8", timeout=60)
    except subprocess.TimeoutExpired:
        pytest.fail("la pantalla de trabajo sin listas de precios no termina de acomodarse")
    if "cannot open shared object" in r.stderr:
        pytest.skip(r.stderr[-200:])
    assert list(tmp_path.glob("Senaletica-*-trabajo.png")), r.stdout[-1500:] + r.stderr[-1500:]

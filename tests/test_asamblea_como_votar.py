"""El panel «Para votar» de la sala (AsambleaComoVotar.qml) no queda cortado abajo.

Sin internet suma un aviso y «Volver a probar con internet»: en una ventana baja (1700×1025) el
último botón, «Mostrar en un televisor», quedaba debajo del borde. Va dentro de un Flickable que llega
hasta abajo y se desliza cuando no entra.
"""
import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
SALA = REPO / "src" / "app" / "qml" / "interfaces" / "trabajo" / "AsambleaSala.qml"


def test_el_panel_para_votar_se_desliza_si_no_entra():
    qml = SALA.read_text(encoding="utf-8")
    m = re.search(r"Flickable \{\s*id: comoVotar(.*?)\n    \}", qml, re.S)
    assert m, "AsambleaComoVotar va dentro de un Flickable"
    caja = m.group(1)
    assert "AsambleaComoVotar" in caja
    assert re.search(r"anchors \{[^}]*bottom: parent\.bottom", caja), "llega hasta abajo: si no, no sabe cuánto lugar tiene"
    assert "clip: true" in caja and "interactive: contentHeight > height" in caja
    assert caja.count("AsambleaComoVotar") == 1 and qml.count("AsambleaComoVotar {") == 1, "uno solo, el de adentro"

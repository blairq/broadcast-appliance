"""El tablero de la votación de OurAssembly sale con los colores de la ventana.

Los temas están en QML y el tablero se arma en C++ (oficio/Acreditacion.cpp, coloresDelTablero): si se
retoca un tema y no la tabla, la escena queda de otro color que la ventana.
"""
import re
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
QML = (RAIZ / "src/app/qml/interfaces/Asambleas.qml").read_text(encoding="utf-8")
CPP = (RAIZ / "src/app/oficio/Acreditacion.cpp").read_text(encoding="utf-8")


def test_los_colores_son_los_del_tema():
    temas = re.findall(r'id: "(\w+)", nombre:.*?color: \{(.*?)\} \}', QML, re.S)
    assert [t for t, _ in temas] == ["voto", "barrio", "cooperativa", "noche"]
    tabla = CPP[CPP.index("json coloresDelTablero"):]
    tabla = tabla[:tabla.index("\n}\n")]
    # «voto» es el de fábrica: va sin nombre, al final.
    filas = {t or "voto": re.findall(r'"(#\w{6})"', c) for t, c in re.findall(r'(?:tema == "(\w+)"\) )?return son\((.*?)\);', tabla)}
    for tema, texto in temas:
        c = dict(re.findall(r'(\w+): "(#\w{6})"', texto))
        assert filas[tema][:4] == [c["fondo"], c["tinta"], c["tenue"], c["linea"]], tema
        assert filas[tema][4] in (c["principal"], c["acento"]), tema

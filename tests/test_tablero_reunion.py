"""El tablero de la reunión (assets/graficos/tablero-reunion): sus temas son los de la ventana de OurMeet, y
su ficha, su dibujo y los datos que le manda la herramienta «acuerdos» usan los mismos nombres."""
import json
import re

GRAFICO = "assets/graficos/tablero-reunion"


def test_los_temas_son_los_de_la_ventana(repo_root):
    def temas(texto, patron):
        return {m[1]: dict(re.findall(r'(\w+): "(#[0-9a-f]{6})"', m[2])) for m in re.finditer(patron, texto, re.S)}

    ventana = temas((repo_root / "src/app/qml/interfaces/Reuniones.qml").read_text(encoding="utf-8"),
                    r'\{ id: "(\w+)", nombre.*?color: \{(.*?)\}')
    tablero = temas((repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8"), r"^        (\w+): \{(.*?)\}(?:,|$)".replace("^", "(?m:^)").replace("$", "(?m:$)"))
    assert set(tablero) == set(ventana) and len(tablero) == 4
    for t, colores in tablero.items():
        for c in ("fondo", "tinta", "tenue", "linea"):
            assert colores[c] == ventana[t][c], f"{t}: {c}"
        assert colores["acento"] in (ventana[t]["acento"], ventana[t]["principal"]), t


def test_ficha_dibujo_y_datos(repo_root):
    ficha = json.loads((repo_root / GRAFICO / "grafico.json").read_text(encoding="utf-8"))
    qml = (repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8")
    claves = {p["clave"] for p in ficha["parametros"]}
    assert claves <= set(re.findall(r"^    property \w+ (\w+):", qml, re.M))
    cpp = (repo_root / "src/app/oficio/Acuerdos.cpp").read_text(encoding="utf-8")
    datos = re.search(r'return \{\{"ahora", ahora\}.*?;', cpp)[0]
    assert set(re.findall(r'\{"(\w+)",', datos)) <= claves
    assert ficha["cambio"] is True and "sinEntrada" in qml

"""La pantalla del aula (assets/graficos/pantalla-aula): sus temas son los de la ventana de OurClass, y su
ficha, su dibujo y lo que le manda la ventana usan los mismos nombres. Nunca lleva el nombre de un alumno."""
import json
import re

GRAFICO = "assets/graficos/pantalla-aula"


def test_los_temas_son_los_de_la_ventana(repo_root):
    def temas(texto, patron):
        return {m[1]: dict(re.findall(r'(\w+): "(#[0-9a-f]{6})"', m[2])) for m in re.finditer(patron, texto, re.S)}

    ventana = temas((repo_root / "src/app/qml/interfaces/Maestros.qml").read_text(encoding="utf-8"),
                    r'\{ id: "(\w+)", nombre.*?color: \{(.*?)\}')
    pantalla = temas((repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8"), r"(?m:^)        (\w+): \{(.*?)\}")
    assert set(pantalla) == set(ventana) and len(pantalla) == 4
    for t, colores in pantalla.items():
        for c in ("fondo", "tinta", "tenue", "tarjeta", "linea"):
            assert colores[c] == ventana[t][c], f"{t}: {c}"
        assert colores["acento"] in (ventana[t]["acento"], ventana[t]["principal"]), t


def test_ficha_dibujo_y_datos(repo_root):
    ficha = json.loads((repo_root / GRAFICO / "grafico.json").read_text(encoding="utf-8"))
    qml = (repo_root / GRAFICO / "grafico.qml").read_text(encoding="utf-8")
    assert {p["clave"] for p in ficha["parametros"]} <= set(re.findall(r"^    property \w+ (\w+):", qml, re.M))
    ventana = (repo_root / "src/app/qml/interfaces/Maestros.qml").read_text(encoding="utf-8")
    manda = re.search(r"readonly property string paraElAula: \{(.*?)return JSON", ventana, re.S)[1]
    claves = set(re.findall(r"(\w+):", re.search(r"const d = \{(.*?)\}\n", manda)[1]))
    assert claves == set(re.findall(r"dato\.(\w+)", qml))
    assert "nombre:" not in manda and ficha["cambio"] is True

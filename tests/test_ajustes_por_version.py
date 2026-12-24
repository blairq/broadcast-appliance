"""Un ajuste que cambia según la versión se lee de la tabla (Registro.cpp), sin otro valor de fábrica al lado.

`ajustes::siNo("clave", true)` mira lo guardado y, si no hay nada, devuelve ese `true`: lo que la tabla
dice para una versión no se lee nunca. Los que dependen de la versión van con `siNoDeLaVersion` y
`enteroDeLaVersion`. Qué da cada una lo corre src/app/tests/test_ajustes_por_version.cpp.
"""
import pathlib
import re

RAIZ = pathlib.Path(__file__).resolve().parent.parent
TABLA = (RAIZ / "src/core/ajustes/Registro.cpp").read_text(encoding="utf-8")


def por_version():
    claves = set()
    for linea in TABLA.splitlines():
        fila = re.match(r'\s*\{"([\w.]+)", "', linea)
        if fila and re.search(r"salvoEn\(\{|programa::id\(\)", linea):
            claves.add(fila[1])
    return claves


def test_se_leen_de_la_tabla():
    claves = por_version()
    assert {"evento.documentosPublicos", "evento.acreditarseSolo", "evento.nombresEnPreguntas"} <= claves
    leidas, mal = set(), []
    for f in sorted((RAIZ / "src").rglob("*.cpp")):
        if "tests" in f.parts:
            continue
        for funcion, clave in re.findall(r'\b(\w+)\(\s*"([\w.]+)"', f.read_text(encoding="utf-8", errors="replace")):
            if clave not in claves:
                continue
            if funcion.endswith("DeLaVersion"):
                leidas.add(clave)
            elif funcion in ("siNo", "entero", "entero64", "numero", "texto", "sAMs", "sANs", "msANs"):
                mal.append(f"{f.relative_to(RAIZ)}: {funcion}(\"{clave}\", …)")
    assert not mal, mal
    assert leidas == claves, f"no los lee nadie: {claves - leidas}"

"""Lo que cmake/BaBiblioteca.cmake exige al configurar, sin tener que compilar: el .cpp de una
biblioteca cuyo header lleva Q_OBJECT termina con #include "moc_<nombre>.cpp"."""
import re
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent


def fuentes():
    """Los .cpp nombrados en cada ba_biblioteca(...), con su ruta."""
    for lista in (RAIZ / "src").rglob("CMakeLists.txt"):
        texto = re.sub(r"#[^\n]*", "", lista.read_text(encoding="utf-8"))
        for m in re.finditer(r"\bba_biblioteca\(([^)]*)\)", texto):
            for f in re.findall(r"[\w./-]+\.cpp", m[1]):
                yield lista.parent / f


def test_cada_fuente_incluye_su_moc():
    vistas, faltan = 0, []
    for cpp in fuentes():
        hpp = cpp.with_suffix(".hpp")
        if not cpp.exists() or not hpp.exists():
            continue
        if not re.search(r"^[ \t]*(Q_OBJECT|Q_GADGET|Q_NAMESPACE)([ \t]|$)", hpp.read_text(encoding="utf-8"), re.M):
            continue
        vistas += 1
        if f'\n#include "moc_{cpp.stem}.cpp"' not in cpp.read_text(encoding="utf-8"):
            faltan.append(str(cpp.relative_to(RAIZ)))
    assert vistas > 50, f"solo se encontraron {vistas}: ¿cambió la forma de declarar las bibliotecas?"
    assert not faltan, f'les falta al final #include "moc_<nombre>.cpp": {faltan}'

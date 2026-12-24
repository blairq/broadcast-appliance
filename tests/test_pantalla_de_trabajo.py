"""La pantalla de trabajo (interfaces/Trabajo.qml) con el dedo rápido: dos toques seguidos hacen una sola
cosa, las teclas del pasador no tocan lo que no deben y dejar de grabar pregunta. Abre las ventanas de
verdad con tools/dev/ver-interfaz.py; sin PySide6 se saltea."""
import importlib.util
import json
import re
import subprocess
import sys
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
BUSCAR = """
    const ver = (o, n) => { if (o.objectName === n) return o
                            for (const h of Array.from(o.children || [])) { const r = ver(h, n); if (r) return r }
                            return null }
    const trabajo = (o) => { if (o && o.hacerPrincipal && o.teclas !== undefined) return o
                             for (const h of Array.from(o.children || [])) { const r = trabajo(h); if (r) return r }
                             return null }
    const t = trabajo(contentItem)
"""


def correr(tmp_path, interfaz, codigo, datos=None):
    if importlib.util.find_spec("PySide6") is None:
        pytest.skip("sin PySide6")
    args = [sys.executable, str(RAIZ / "tools/dev/ver-interfaz.py"), interfaz, "--pantalla", "trabajo", "--salida", str(tmp_path),
            "--ejecutar", "(function() {" + BUSCAR + codigo + "})()"]
    if datos:
        (tmp_path / "datos.json").write_text(json.dumps(datos), encoding="utf-8")
        args += ["--datos", str(tmp_path / "datos.json")]
    r = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", timeout=120)
    m = re.search(r"^→ (.*)$", r.stdout, re.M)
    if m is None and "No module" in r.stderr:
        pytest.skip(r.stderr[-200:])
    assert m, r.stdout[-1500:] + r.stderr[-1500:]
    return json.loads(m[1])


def test_dos_toques_hacen_una_sola_cosa(tmp_path):
    veces = correr(tmp_path, "Maestros", """
        let n = 0
        t.dato = Object.assign({}, t.dato, { principal: () => ({ texto: "x", activo: true, hace: () => { ++n } }) })
        t.hacerPrincipal(); t.hacerPrincipal(); ver(t, "trabajo:principal").clicked()
        return JSON.stringify(n)""")
    assert veces == 1


@pytest.mark.parametrize("interfaz, tiene", [("Maestros", True), ("Iglesias", True), ("Conferencias", False), ("Actos", False),
                                             ("Gobierno", False), ("Asambleas", False), ("Deportes", False), ("Reuniones", False),
                                             ("Creadores", False)])
def test_las_teclas_del_pasador(tmp_path, interfaz, tiene):
    """En las que no: terminarían la charla, nombrarían a dos chicos o cerrarían una votación."""
    assert bool(correr(tmp_path, interfaz, "return JSON.stringify(Array.from(t.teclas))")) is tiene


def test_apretada_no_se_repite():
    texto = (RAIZ / "src/app/qml/interfaces/Trabajo.qml").read_text(encoding="utf-8")
    atajos = re.findall(r"^\s*Shortcut \{.*$", texto, re.M)
    assert atajos and all("autoRepeat: false" in a for a in atajos)


def test_dejar_de_grabar_pregunta(tmp_path):
    dijo = correr(tmp_path, "Maestros", """
        const antes = JSON.stringify(Studio.hecho)
        ver(t, "trabajo:grabar").tocado()
        const d = Array.from(data).concat(Array.from(contentItem.data)).find(x => x && x.acceptText !== undefined && x.opened)
        return JSON.stringify({ igual: JSON.stringify(Studio.hecho) === antes, pregunta: d ? d.title : "" })""",
                  {"aire.recording": True})
    assert dijo["igual"] and "grabar" in dijo["pregunta"]

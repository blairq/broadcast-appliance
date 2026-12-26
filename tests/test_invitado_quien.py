"""La página del invitado nombra a quien lo recibe con la palabra de cada sistema (guest/quien.js)."""
import json
import pathlib
import re
import shutil
import subprocess

import pytest

REPO = pathlib.Path(__file__).resolve().parent.parent
GUEST = REPO / "assets" / "web" / "guest"


def con_quien(*casos):
    if not shutil.which("node"):
        pytest.skip("no hay node")
    js = f"const {{conQuien}}=require({json.dumps(str(GUEST / 'quien.js'))});" \
         f"console.log(JSON.stringify({json.dumps(casos)}.map(c=>conQuien(...c))))"
    return json.loads(subprocess.run(["node", "-e", js], capture_output=True, text=True, check=True).stdout)


def test_la_palabra_de_cada_sistema():
    assert con_quien(
        ["Ya avisamos que llegaste. El operador te ve.", "gobierno", "es"],
        ["Esperando al operador", "maestros", "es-AR"],
        ["Los datos del operador", "asambleas", "es"],
        ["Waiting for the operator", "maestros", "en"],
        ["El operador te sacó de la conferencia.", "completa", "es"],
        ["En attente de l'opérateur", "maestros", "fr"],
        ["Conferencia", "maestros", "es"],
        ["La conferencia está cerrada. Solo lo ve la producción.", "gobierno", "es"],
        ["You left the conference. Only the production team sees it.", "reuniones", "en"],
        ["PIN o conferencia incorrectos.", "completa", "es"],
    ) == [
        "Ya avisamos que llegaste. La mesa te ve.", "Esperando a tu docente", "Los datos de la mesa",
        "Waiting for your teacher", "El operador te sacó de la conferencia.", "En attente de l'opérateur",
        "Clase", "La sesión está cerrada. Solo lo ve la mesa.",
        "You left the meeting. Only the organizer sees it.", "PIN o conferencia incorrectos.",
    ]


def test_a_una_familia_no_se_le_pide_el_telefono():
    if not shutil.which("node"):
        pytest.skip("no hay node")
    js = f"const {{pideDatos}}=require({json.dumps(str(GUEST / 'quien.js'))});" \
         "console.log(['maestros','asambleas','completa','conferencias'].map(pideDatos).join())"
    assert subprocess.run(["node", "-e", js], capture_output=True, text=True, check=True).stdout.strip() == "false,false,true,true"


def test_ningun_texto_de_la_pagina_se_queda_con_operador():
    """Si un texto nuevo lo nombra de otra forma («un operador»), en una clase quedaría suelto."""
    textos = []
    for f in ("app.js", "index.html", "ayuda.html"):
        s = (GUEST / f).read_text(encoding="utf-8")
        textos += re.findall(r'\bt\("([^"]*operador[^"]*)"', s) + re.findall(r'data-i18n[a-z-]*="([^"]*operador[^"]*)"', s)
    assert textos
    quedan = [t for t in con_quien(*[[t, "maestros", "es"] for t in textos]) if "operador" in t.lower()]
    assert not quedan, quedan


def test_las_versiones_nombradas_existen():
    ids = set(re.findall(r"^    (\w+): \{ es:", (GUEST / "quien.js").read_text(encoding="utf-8"), re.M))
    assert ids and all((REPO / "versiones" / i / "version.json").is_file() for i in ids)

"""tools/ci/llevar-a-carpeta.sh: el bundle de Windows a la carpeta de prueba de la PC."""

import os
import shutil
import subprocess
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
GUION = RAIZ / "tools/ci/llevar-a-carpeta.sh"
pytestmark = pytest.mark.skipif(
    os.name == "nt" or not shutil.which("rsync") or b"GNU" not in subprocess.run(["find", "--version"], capture_output=True).stdout,
    reason="se corre en WSL: pide rsync y el find de GNU",
)


@pytest.fixture
def banco(tmp_path):
    """Un bundle, la carpeta de pruebas, y robocopy y wslpath de mentira."""
    de = tmp_path / "ba/release-win"
    for ruta, texto in {
        "app.exe": "1",
        "bin/64bit/ba-app.exe": "motor",
        "data/ñandú con espacio.txt": "a",
        "manifest.json": "m1",
    }.items():
        (de / ruta).parent.mkdir(parents=True, exist_ok=True)
        (de / ruta).write_text(texto)
    (de / "vacia").mkdir()
    bin_ = tmp_path / "bin"
    bin_.mkdir()
    (bin_ / "wslpath").write_text('#!/bin/sh\necho "$2"\n')
    # Como el de verdad: 1 es que copió. Deja constancia de que lo llamaron.
    (bin_ / "robocopy").write_text(
        f'#!/bin/sh\necho "$1" >>"{tmp_path}/robocopias"\n'
        'cp -a "$1/." "$2/"; rm -rf "$2/Config" "$2/Logs" "$2/Recordings" "$2/manifest.json"; exit 1\n'
    )
    for f in bin_.iterdir():
        f.chmod(0o755)
    pruebas = tmp_path / "pruebas"
    pruebas.mkdir()

    def llevar(id_, **entorno):
        r = subprocess.run(
            ["bash", str(GUION), str(de), str(pruebas / id_)],
            env={
                **os.environ,
                "PATH": f"{bin_}:{os.environ['PATH']}",
                "BA_CARPETAS_PRUEBA": str(pruebas),
                "BA_ROBOCOPY": str(bin_ / "robocopy"),
                **entorno,
            },
            capture_output=True,
            text=True,
        )
        assert r.returncode == 0, r.stderr
        return r.stdout

    return de, pruebas, llevar, tmp_path / "robocopias"


def igual(de, a):
    assert {p.relative_to(de) for p in de.rglob("*")} <= {p.relative_to(a) for p in a.rglob("*")}
    for p in de.rglob("*"):
        if p.is_file():
            assert (a / p.relative_to(de)).read_bytes() == p.read_bytes(), p


def test_la_segunda_vuelta_copia_solo_lo_que_cambio_y_no_toca_lo_del_programa(banco):
    de, pruebas, llevar, _ = banco
    (de / "Config").mkdir()
    (de / "Config/fabrica.json").write_text("{}")
    llevar("maestros")
    a = pruebas / "maestros"
    igual(de, a)
    (a / "Config/fabrica.json").write_text("lo cambió el programa")
    (a / "Logs/app.log").write_text("x")
    # El mismo tamaño: se nota por la fecha.
    (de / "app.exe").write_text("2")
    (de / "data/ñandú con espacio.txt").write_text("b")
    (de / "manifest.json").write_text("m2")
    assert "archivos copiados: 2 (sin comparar" in llevar("maestros")
    assert (a / "app.exe").read_text() == "2"
    assert (a / "data/ñandú con espacio.txt").read_text() == "b"
    assert (a / "manifest.json").read_text() == "m2"
    assert (a / "Config/fabrica.json").read_text() == "lo cambió el programa"
    assert (a / "Logs/app.log").exists()


def test_si_la_carpeta_no_es_la_de_la_ultima_vez_se_compara_todo(banco):
    de, pruebas, llevar, _ = banco
    llevar("maestros")
    a = pruebas / "maestros"
    (a / "app.exe").unlink()
    (a / "manifest.json").write_text("de otro lado")
    assert "sin comparar" not in llevar("maestros")
    igual(de, a)
    (a / "app.exe").unlink()
    assert "sin comparar" not in llevar("maestros", BA_LLEVAR_COMPARAR="1")
    igual(de, a)


def test_lo_de_otra_version_con_la_misma_fecha_y_tamano_se_lleva(banco):
    de, pruebas, llevar, _ = banco
    tema = de / "Web/evento/propio/tema.css"
    tema.parent.mkdir(parents=True)
    for n, (texto, entorno) in enumerate([("rojo", {}), ("azul", {}), ("lila", {"BA_LLEVAR_COMPARAR": "1"})]):
        tema.write_text(texto)
        os.utime(tema, (1_700_000_000, 1_700_000_000))
        llevar("maestros", **entorno)
        assert (pruebas / "maestros/Web/evento/propio/tema.css").read_text() == texto, n


def test_una_carpeta_nueva_parte_de_otra_sin_lo_que_no_es_de_ella(banco):
    de, pruebas, llevar, robocopias = banco
    llevar("maestros")
    assert not robocopias.exists()
    (pruebas / "maestros/Config/cuenta.json").write_text("privado")
    (pruebas / "maestros/OurClass.txt").write_text("de la otra")
    (de / "app.exe").write_text("de iglesias")
    (de / "manifest.json").write_text("m-iglesias")
    llevar("iglesias")
    a = pruebas / "iglesias"
    assert robocopias.read_text().split() == [str(pruebas / "maestros")]
    igual(de, a)
    assert not (a / "Config/cuenta.json").exists()
    assert not (a / "OurClass.txt").exists()
    assert (pruebas / "maestros/OurClass.txt").exists()


def test_una_siembra_cortada_se_termina_bien(banco):
    de, pruebas, llevar, _ = banco
    llevar("maestros")
    (pruebas / "maestros/de-la-otra.txt").write_text("x")
    a = pruebas / "iglesias"
    # Se corta después de robocopy: el rsync de verdad falla.
    falla = pruebas.parent / "falla"
    falla.mkdir()
    (falla / "rsync").write_text("#!/bin/sh\nexit 1\n")
    (falla / "rsync").chmod(0o755)
    with pytest.raises(AssertionError):
        llevar("iglesias", PATH=f"{falla}:{pruebas.parent / 'bin'}:{os.environ['PATH']}")
    assert (a / "de-la-otra.txt").exists()
    assert not (a / "manifest.json").exists()
    llevar("iglesias")
    igual(de, a)
    assert not (a / "de-la-otra.txt").exists()


def test_sin_robocopy_se_copia_todo(banco):
    de, pruebas, llevar, _ = banco
    llevar("maestros")
    llevar("iglesias", BA_ROBOCOPY="/no/existe")
    igual(de, pruebas / "iglesias")

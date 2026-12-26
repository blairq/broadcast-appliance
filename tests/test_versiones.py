"""Las versiones especializadas (versiones/) se pueden armar y cada una trae lo que muestra su ventana."""

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

from test_modulos_tabla import CATALOGO, TABLA, _con_dependientes

RAIZ = Path(__file__).resolve().parent.parent
QML = RAIZ / "src/app/qml"
INTERFACES = QML / "interfaces"
sys.path.insert(0, str(RAIZ / "tools"))
import derivados  # noqa: E402

TODAS = sorted(p.parent.name for p in (RAIZ / "versiones").glob("*/version.json"))
DERIVADOS = derivados.derivados()


def _version(nombre):
    return json.loads((RAIZ / "versiones" / nombre / "version.json").read_text(encoding="utf-8"))


def _afuera(v):
    return set().union(*(_con_dependientes(m) for m in v.get("excluir", [])), set())


def _paginas():
    """{id de RielConfig: archivo de la página}"""
    t = (RAIZ / "src/app/ui/RielConfig.cpp").read_text(encoding="utf-8")
    lista = re.search(r"paginas: \[(.*?)\]", (QML / "Marco.qml").read_text(encoding="utf-8"), re.S).group(1)
    nombres = re.findall(r'"([A-Za-z]*)"', lista)
    return {i: f"pages/{nombres[int(n)]}Page.qml" for n, i in re.findall(r'\{(\d+), "([a-z_]+)", "', t)}


def _piezas(interfaz):
    return re.findall(r'que: "([^"]+)"', (INTERFACES / f"{interfaz}.qml").read_text(encoding="utf-8"))


def test_nombre_en_las_propiedades_del_exe(tmp_path):
    """Los .rc salen solo con ASCII afuera de los comentarios: llvm-rc corta con una ñ en UTF-8."""
    for d in ("assets", "cmake", "src", "versiones"):
        (tmp_path / d).symlink_to(RAIZ / d)
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(v VERSION 1.2.3 LANGUAGES NONE)\n"
        f'set(BA_VERSION_ARCHIVO "{RAIZ}/versiones/minima/version.json")\n'
        "include(cmake/BaVersion.cmake)\n"
        'ba_version_rc("${CMAKE_SOURCE_DIR}/src/launcher/BroadcastAppliance.rc" _a)\n'
        'ba_version_rc("${CMAKE_SOURCE_DIR}/src/app/ba-app.rc" _b)\n',
        encoding="utf-8",
    )
    r = subprocess.run(["cmake", "-S", tmp_path, "-B", tmp_path / "b"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    nombre = json.loads((RAIZ / "versiones/minima/version.json").read_text(encoding="utf-8"))["nombre"]
    assert not nombre.isascii()
    for rc in ("BroadcastAppliance.rc", "ba-app.rc"):
        lineas = (tmp_path / "b/generado" / rc).read_text(encoding="utf-8").splitlines()
        codigo = "\n".join(l.split("//")[0] for l in lineas)
        assert codigo.isascii(), rc
        producto = re.search(r'"ProductName",\s*L"([^"]*)"', codigo).group(1)
        assert re.sub(r"\\x([0-9a-fA-F]{4})", lambda m: chr(int(m.group(1), 16)), producto) == nombre
        assert codigo.count("VERSION 1, 2, 3, 0") == 2, rc  # FILEVERSION y PRODUCTVERSION
        assert re.findall(r'"(?:File|Product)Version",\s*"([^"]*)"', codigo) == ["1.2.3.0"] * 2, rc


@pytest.mark.parametrize("nombre", TODAS)
def test_cmake_la_acepta(nombre, tmp_path):
    """BaVersion.cmake valida las claves, la interfaz, las plantillas y los módulos."""
    for d in ("assets", "cmake", "src", "versiones"):
        (tmp_path / d).symlink_to(RAIZ / d)
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(v NONE)\n"
        f'set(BA_VERSION_ARCHIVO "versiones/{nombre}/version.json")\n'
        "include(cmake/BaVersion.cmake)\ninclude(cmake/BaModulos.cmake)\n",
        encoding="utf-8",
    )
    r = subprocess.run(["cmake", "-S", tmp_path, "-B", tmp_path / "b"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr


def test_no_se_pisan_en_la_maquina():
    for clave in ("id", "nombre", "identificador", "paquete"):
        valores = [_version(n)[clave] for n in TODAS]
        assert len(set(valores)) == len(valores), f"«{clave}» repetido: {valores}"


def test_entre_todas_estan_todas_las_plantillas():
    indice = json.loads((RAIZ / "assets/idiomas/es/guias/escenarios/indice.json").read_text(encoding="utf-8"))
    assert {p for v in DERIVADOS.values() for p in v["plantillas"]} == {e["id"] for e in indice}


def test_todas_traen_el_asistente_y_se_elige_con_que_anda():
    assert [i for i, v in DERIVADOS.items() if "asistente" in _afuera(v)] == []
    motores = (RAIZ / "src/app/agent/AgentViewModel.cpp").read_text(encoding="utf-8")
    for v in DERIVADOS.values():
        assert v["asistente"] == "elegir" or f'{{"{v["asistente"]}",\n' in motores, v["id"]
    ofrecidos = re.findall(r'(?:motor: |elegir\()"([a-z-]+)"', (INTERFACES / "ElegirAsistente.qml").read_text(encoding="utf-8"))
    assert {"claude-cuenta", "gemini-cuenta", "opencode-go"} <= set(ofrecidos)
    assert [m for m in ofrecidos if f'{{"{m}",\n' not in motores] == []


@pytest.mark.parametrize("ident", DERIVADOS)
def test_la_ventana_solo_usa_lo_que_la_version_trae(ident):
    v = DERIVADOS[ident]
    assert v["id"] == ident and v["repositorio"] == f"broadcast-appliance/{v['nombre'].lower()}"
    faltan = {f for m in _afuera(v) for f in TABLA[m]["VISTAS"]}
    tarjetas = {t for m, texto in _tarjetas_de_modulo().items() if m in _afuera(v) for t in texto}
    paginas = _paginas()
    piezas = _piezas(v["interfaz"])
    assert piezas
    for q in piezas:
        clase, _, nombre = q.partition(":")
        if q in ("programa", "escenas"):
            continue
        assert clase in ("control", "trabajo", "tarjeta", "pagina"), q
        archivo = {"control": f"controls/{nombre}.qml", "trabajo": f"interfaces/trabajo/{nombre}.qml", "tarjeta": f"cards/{nombre}Content.qml"}.get(clase) or paginas[nombre]
        assert (QML / archivo).is_file(), q
        assert archivo not in faltan, f"{ident} no trae {q}"
        assert nombre.lower() not in tarjetas or clase != "tarjeta", f"{ident} tiene apagada la tarjeta {nombre}"
        assert clase != "trabajo" or not PIEZAS_DE_TRABAJO.get(nombre, {""}) <= _afuera(v), f"{ident} no llena {q}"


# Los módulos que llenan cada pieza de la pantalla de trabajo: hace falta alguno prendido.
PIEZAS_DE_TRABAJO = {
    "Chat": {"youtube", "twitch"},
    "Laminas": {"carruseles"},
    "Preguntas": {"publico"},
    "Quorum": {"asamblea"},
    "Recinto": {"asamblea"},
    "Televisores": {"pantallas_red"},
    "Votacion": {"publico"},
}


@pytest.mark.parametrize("ident", DERIVADOS)
def test_la_pantalla_de_trabajo_usa_piezas_que_andan(ident):
    v = DERIVADOS[ident]
    t = (INTERFACES / f"{v['interfaz']}.qml").read_text(encoding="utf-8")
    t = t[t.index("trabajo: ({") : t.index("    })\n    pasos:")]
    piezas = [p for lista in re.findall(r"(?:izquierda|centro|derecha): \[([^\]]*)\]", t) for p in re.findall(r'"(\w+)"', lista)]
    piezas += re.findall(r'abajo: "(\w+)"', t)
    assert "Programa" in piezas
    for p in set(piezas) - {"Programa", "Recinto"}:
        assert (INTERFACES / "trabajo" / f"{p}.qml").is_file(), p
    assert [p for p in piezas if p in PIEZAS_DE_TRABAJO and PIEZAS_DE_TRABAJO[p] <= _afuera(v)] == []


COLORES = {"fondo", "tinta", "tenue", "principal", "sobrePrincipal", "acento", "sobreAcento", "tarjeta", "linea"}


@pytest.mark.parametrize("ident", DERIVADOS)
def test_el_inicio_trae_su_arte_y_sus_plantillas(ident):
    """El inicio del oficio (Inicio.qml) nombra archivos que están y las plantillas de su version.json."""
    v, carpeta = DERIVADOS[ident], INTERFACES / "inicio"
    t = (INTERFACES / f"{v['interfaz']}.qml").read_text(encoding="utf-8")
    arte = re.search(r'arte: "(\w+)"', t).group(1)
    letra, texto = re.search(r'letra: "([A-Za-z0-9-]+)", texto: "([A-Za-z0-9-]+)"', t).groups()
    assert arte == v["interfaz"]  # así lo busca src/app/CMakeLists.txt
    assert re.findall(r'"([a-z-]+)": \[qsTr', t) == v["plantillas"]
    temas = re.findall(r'\{ id: "(\w+)", nombre: qsTr', t)
    assert len(temas) == len(set(temas)) >= 2
    for claves in re.findall(r"color: \{([^}]*)\}", t):
        assert set(re.findall(r"(\w+):", claves)) == COLORES
    archivos = [f"{arte}/{a}.jpg" for a in (*temas, "carga", "plantilla-blanco", *(f"plantilla-{p}" for p in v["plantillas"]))]
    archivos += [f"{letra}.ttf", f"{texto}-Regular.ttf", f"{texto}-Bold.ttf"]
    assert [a for a in archivos if not (carpeta / a).is_file()] == []


def _tarjetas_de_modulo():
    t = (RAIZ / "src/core/modulos/Modulos.cpp").read_text(encoding="utf-8")
    t = t[t.index("c = {") : t.index("return c;")]
    out = {}
    for m in re.split(r'\n        \{"', t)[1:]:
        listas = [re.findall(r'"([a-z_]+)"', x) for x in re.findall(r'\{((?:"[a-z_]+"(?:,\s*)?)*)\}', m)]
        out[m.split('"')[0]] = listas[2]
    assert set(out) == set(CATALOGO)
    return out


@pytest.mark.parametrize("ident", DERIVADOS)
def test_el_repositorio_se_arma_y_conserva_la_base(ident, tmp_path):
    v, d = DERIVADOS[ident], tmp_path / ident
    derivados.armar(v, d, "v9.9.9", "abc123")
    (d / "sobra.txt").write_text("x", encoding="utf-8")
    derivados.armar(v, d)
    assert not (d / "sobra.txt").exists()
    assert (d / "BASE").read_text(encoding="utf-8") == "v9.9.9\n"
    assert json.loads((d / "version.json").read_text(encoding="utf-8")) == v
    flujo = (d / derivados.WORKFLOW).read_text(encoding="utf-8")
    assert "compilar.yml@abc123" in flujo
    assert (d / "LICENSE").is_file() and not list(d.glob("lectura.*"))
    for archivo in derivados.IDIOMAS.values():
        texto = (d / archivo).read_text(encoding="utf-8")
        assert v["nombre"] in texto and "{{" not in texto
        for ruta in re.findall(r'(?:src=|href=|\]\()"?((?!http|#)[^")\s]+)', texto):
            # Las de docs/art no están en este repositorio: se revisan cuando se hicieron.
            if not ruta.startswith("docs/art/") or (d / "docs/art/icons").is_dir():
                assert (d / ruta).is_file(), f"{archivo}: {ruta}"


@pytest.mark.parametrize("ident", DERIVADOS)
def test_las_imagenes_del_readme_se_conservan(ident, tmp_path):
    """Sin rehacerlas, armar de nuevo no se las lleva."""
    if (derivados.VERSIONES / ident / "docs/art").is_dir():
        pytest.skip("están hechas acá: se copian esas")
    d = tmp_path / ident
    derivados.armar(DERIVADOS[ident], d, "v1")
    (d / "docs/art/en").mkdir(parents=True)
    (d / "docs/art/en/hero.webp").write_bytes(b"x")
    derivados.armar(DERIVADOS[ident], d)
    assert (d / "docs/art/en/hero.webp").read_bytes() == b"x"


@pytest.mark.parametrize("ident", DERIVADOS)
def test_las_dos_lecturas_dicen_lo_mismo(ident):
    """Las fichas del README van en el mismo orden en los dos idiomas, y cada icono está."""
    iconos = [re.findall(r"^- \(([\w-]+)\) \*\*", (derivados.VERSIONES / ident / f"lectura.{i}.md").read_text(encoding="utf-8"), re.M)
              for i in derivados.IDIOMAS]
    assert iconos[0] and iconos[0] == iconos[1]
    assert all((derivados.PLANTILLA / f"iconos/{x}.svg").is_file() for x in iconos[0])


def test_la_portada_enlaza_a_todas(tmp_path):
    derivados.portada(tmp_path)
    for archivo in derivados.IDIOMAS.values():
        texto = (tmp_path / "profile" / archivo).read_text(encoding="utf-8")
        assert "{{" not in texto and all(f"github.com/{v['repositorio']}" in texto for v in DERIVADOS.values())


@pytest.mark.parametrize("ident", DERIVADOS)
def test_el_nombre_sale_de_version_json(ident):
    """Lo propio del README usa las marcas: cambiar el nombre es cambiar version.json y nada más."""
    v = DERIVADOS[ident]
    for idioma in derivados.IDIOMAS:
        assert v["nombre"] not in (derivados.VERSIONES / ident / f"lectura.{idioma}.md").read_text(encoding="utf-8")
        assert "Tiza Nueva" in derivados.readme({**v, "nombre": "Tiza Nueva"}, idioma)


@pytest.mark.parametrize("carpeta", [".github/workflows", "versiones/plantilla/.github/workflows"])
def test_nada_se_compila_ni_se_publica_solo(carpeta):
    """Los flujos se lanzan a mano: ni por horario ni al subir código."""
    for f in (RAIZ / carpeta).glob("*.yml"):
        disparadores = re.search(r"^on:\n((?:[ #].*\n|\n)+)", f.read_text(encoding="utf-8"), re.M).group(1)
        assert set(re.findall(r"^  (\w+):", disparadores, re.M)) <= {"workflow_dispatch", "workflow_call"}, f.name


def test_una_atras_de_otra_en_la_misma_carpeta_no_se_mezclan(tmp_path):
    """git baja juntos los archivos de todas, con la misma fecha, y CMake saltea lo que la tiene igual."""
    (tmp_path / "assets/demo/es").mkdir(parents=True)
    for d in (RAIZ / "assets").iterdir():
        if d.name != "demo":
            (tmp_path / "assets" / d.name).symlink_to(d)
    for d in ("cmake", "src"):
        (tmp_path / d).symlink_to(RAIZ / d)
    comun = tmp_path / "assets/demo/es/Presentación o lanzamiento"
    shutil.copytree(RAIZ / "assets/demo/es" / comun.name, comun)
    una, otra = "gobierno", "conferencias"
    for v in (una, otra):
        shutil.copytree(RAIZ / "versiones" / v, tmp_path / "versiones" / v)
        iconos = tmp_path / "versiones" / v / "iconos"
        iconos.mkdir()
        (iconos / "broadcast-appliance.png").write_text(v)
        ficha = _version(v) | {"iconos": "iconos"}
        (tmp_path / "versiones" / v / "version.json").write_text(json.dumps(ficha), encoding="utf-8")
    for f in [*(tmp_path / "versiones").rglob("*"), *comun.rglob("*")]:
        os.utime(f, (1_700_000_000, 1_700_000_000))
    # Lo que instala el programa de cada versión, tal cual está en src/app.
    app = (RAIZ / "src/app/CMakeLists.txt").read_text(encoding="utf-8")
    bloque = app[app.index("ba_instalar_siempre(ON)"):app.index("ba_instalar_siempre(OFF)")] + "ba_instalar_siempre(OFF)\n"
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(v NONE)\ninclude(cmake/BaVersion.cmake)\n"
        "function(qt_add_resources)\nendfunction()\n" + bloque,
        encoding="utf-8",
    )
    for v in (una, otra):
        for orden in (["-S", tmp_path, "-B", tmp_path / "b", f"-DBA_VERSION_ARCHIVO={tmp_path}/versiones/{v}/version.json"],
                      ["--install", tmp_path / "b", "--prefix", tmp_path / "p", "--component", "bundle"]):
            r = subprocess.run(["cmake", *orden], capture_output=True, text=True)
            assert r.returncode == 0, r.stderr
        for de, a in (("web", "Web/evento/propio"), ("plantillas", "Demos")):
            origen = tmp_path / "versiones" / v / de
            distintos = [str(f.relative_to(origen)) for f in origen.rglob("*") if f.is_file()
                         and (tmp_path / "p" / a / f.relative_to(origen)).read_bytes() != f.read_bytes()]
            assert not distintos, (v, distintos)
        assert (tmp_path / "b/generado/iconos/broadcast-appliance.png").read_text() == v


def test_la_base_no_es_un_derivado_aunque_comparta_la_organizacion():
    for ident in ("completa", "minima"):
        v = json.loads((RAIZ / "versiones" / ident / "version.json").read_text(encoding="utf-8"))
        assert v["repositorio"] == derivados.BASE_REPO
        assert ident not in DERIVADOS

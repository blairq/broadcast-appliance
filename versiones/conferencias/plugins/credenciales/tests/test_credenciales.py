"""Los PDF de verdad: python3 -m pytest versiones/conferencias/plugins/credenciales/tests"""
import re
import sys
import zlib
from pathlib import Path

AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI))
import papeles  # noqa: E402

DATOS = {"titulo": "Certificado", "texto": "asistió a", "textoOrador": "habló en", "evento": "Congreso", "fecha": "14 de mayo", "firma": "Marta Ruiz", "cargo": "Presidenta", "color": "#243170"}


def gente(*nombres):
    return [{"nombre": n, "papel": "publico"} for n in nombres]


def paginas(archivo: Path) -> int:
    return int(re.search(rb"/Type/Pages/Count (\d+)", archivo.read_bytes())[1])


def lo_dibujado(archivo: Path) -> set:
    """Las letras que lleva el PDF, por el mapa que sirve para buscar texto."""
    todo = b"".join(zlib.decompress(m[1]) for m in re.finditer(rb"stream\n(.*?)\nendstream", archivo.read_bytes(), re.S) if m[1][:1] == b"x")
    return {bytes.fromhex(h.decode()).decode("utf-16-be") for h in re.findall(rb"<[0-9a-f]{4}><([0-9a-f]+)>", todo)}


def test_el_indice_del_pdf_apunta_a_cada_objeto(tmp_path):
    papeles.credenciales(tmp_path / "c.pdf", gente("Ana"), "Congreso", {})
    b = (tmp_path / "c.pdf").read_bytes()
    tabla = int(re.search(rb"startxref\n(\d+)", b)[1])
    filas = re.findall(rb"(\d{10}) 00000 n ", b[tabla:])
    assert filas and all(b[int(f):].startswith(b"%d 0 obj" % n) for n, f in enumerate(filas, 1))


def test_ocho_por_hoja(tmp_path):
    for cuantas, hojas in ((1, 1), (8, 1), (9, 2)):
        assert papeles.credenciales(tmp_path / "c.pdf", gente(*[f"P {i}" for i in range(cuantas)]), "Congreso", {}) == hojas
        assert paginas(tmp_path / "c.pdf") == hojas


def test_un_certificado_por_persona_y_uno_con_todos(tmp_path):
    papeles.certificados(tmp_path, gente("Ana Prado", "Ana Prado", "a/b: ¿c?", "Todos"), DATOS, "Todos")
    assert sorted(f.name for f in tmp_path.iterdir()) == ["Ana Prado (2).pdf", "Ana Prado.pdf", "Todos (2).pdf", "Todos.pdf", "a b ¿c.pdf"]
    assert paginas(tmp_path / "Todos.pdf") == 4


def test_los_acentos_y_las_letras_que_faltan(tmp_path):
    assert papeles.se_puede({"nombre": "Łukasz Ñandú Żółć"}) and not papeles.se_puede({"nombre": "王伟"})
    papeles.certificados(tmp_path, gente("Ñandú Łó"), DATOS, "Todos")
    assert set("ÑandúŁó") <= lo_dibujado(tmp_path / "Ñandú Łó.pdf")


def test_un_nombre_largo_se_achica_y_no_se_sale():
    nombre = "María de los Ángeles Fernández Etcheverry de la Fuente y Montenegro"
    r, tam = papeles.entra(nombre, "B", 27, 14, 78, 2)
    assert len(r) <= 2 and all(papeles.letras()["B"].ancho(x, tam) <= 78 for x in r)


def test_el_orden_no_mira_los_acentos():
    assert [p["nombre"] for p in papeles.ordenadas(gente("Zoe", "Álvaro", "ana", " "))] == ["Álvaro", "ana", "Zoe"]

"""Los PDF de verdad: python3 -m pytest versiones/conferencias/plugins/credenciales/tests"""
import importlib.util
import re
import sys
import types
import zlib
from pathlib import Path

import pytest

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
        assert papeles.credenciales(tmp_path / "c.pdf", gente(*[f"P {i}" for i in range(cuantas)]), "Congreso", {}) ["hojas"] == hojas
        assert paginas(tmp_path / "c.pdf") == hojas


def test_un_certificado_por_persona_y_uno_con_todos(tmp_path):
    papeles.certificados(tmp_path, gente("Ana Prado", "Ana Prado", "a/b: ¿c?", "Todos"), DATOS, "Todos")
    assert sorted(f.name for f in tmp_path.iterdir()) == ["Ana Prado (2).pdf", "Ana Prado.pdf", "Todos (2).pdf", "Todos.pdf", "a b ¿c.pdf"]
    assert paginas(tmp_path / "Todos.pdf") == 4


def test_los_acentos_y_las_letras_que_faltan(tmp_path):
    assert papeles.se_puede({"nombre": "Łukasz Ñandú Żółć"}) and not papeles.se_puede({"nombre": "王伟"})
    papeles.certificados(tmp_path, gente("Ñandú Łó"), DATOS, "Todos")
    assert set("ÑandúŁó") <= lo_dibujado(tmp_path / "Ñandú Łó.pdf")


def test_nunca_se_pierde_un_apellido():
    nombre = "María de los Ángeles Fernández Etcheverry de la Fuente y Montenegro"
    for ancho in (78, 74):
        r, tam = papeles.entra(nombre, "B", 27, 14, ancho, 2)
        assert " ".join(r) == nombre and all(papeles.letras()["B"].ancho(x, tam) <= ancho for x in r)
    r, tam = papeles.entra("X" * 200, "B", 27, 14, 78, 2)
    assert r == ["X" * 200] and tam < 14


def test_avisa_a_quien_le_quedo_chico(tmp_path):
    r = papeles.credenciales(tmp_path / "c.pdf", gente("Ana", "X" * 60), "XXIII Congreso Latinoamericano de Movilidad y Transporte Sustentable", {})
    assert r["chicos"] == [1]


def test_los_acentos_sueltos_se_unen(tmp_path):
    personas = papeles.ordenadas(gente("Jose\u0301 Pen\u0303a", "‹Orador 1›"))
    assert [p["nombre"] for p in personas] == ["José Peña"]
    papeles.credenciales(tmp_path / "c.pdf", personas, "Congreso", {})
    assert {"é", "ñ"} <= lo_dibujado(tmp_path / "c.pdf")


def test_las_medidas_y_las_hojas(tmp_path):
    for medida, hoja, entran in (("chica", "a4", 10), ("mediana", "a4", 8), ("grande", "a4", 4), ("mediana", "carta", 8), ("grande", "carta", 2)):
        for cuantas, hojas in ((entran, 1), (entran + 1, 2)):
            assert papeles.credenciales(tmp_path / "c.pdf", gente(*["P"] * cuantas), "Congreso", {}, medida=medida, hoja=hoja)["hojas"] == hojas, (medida, hoja)


def test_se_lee_sobre_un_color_claro():
    assert papeles.tinta_sobre("#ffe066") == papeles.TINTA and papeles.tinta_sobre("#243170") == "#ffffff"


# --- El plugin entero, con un programa de mentira ---------------------------------------------------
@pytest.fixture
def plugin(monkeypatch, tmp_path):
    class Falso:
        dir = tmp_path / "Plugins" / "credenciales"
        respuestas: dict = {}

        def control(self, *a, **k):
            return lambda f: f

        def llamar(self, herramienta, args=None):
            return self.respuestas[herramienta]

        def log(self, *a): ...
        def mostrar(self, *a): ...
        def correr(self): ...
    monkeypatch.setitem(sys.modules, "ba_plugin", types.SimpleNamespace(Plugin=Falso))
    spec = importlib.util.spec_from_file_location("credenciales_plugin", AQUI / "plugin.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    m.plugin.respuestas = {
        "padron_ver": {"gente": [{"id": "1", "nombre": "Ana Prado", "papel": "publico", "canal": "presencial", "estado": "llego"},
                                 {"id": "2", "nombre": "Luis Sosa", "papel": "publico", "canal": "online", "estado": "invitado"},
                                 {"id": "3", "nombre": "王伟", "papel": "publico", "canal": "presencial", "estado": "llego"},
                                 {"id": "4", "nombre": "No Vino", "papel": "publico", "canal": "presencial", "estado": "invitado"}]},
        "oficio": {"vista": {"privado": {"papeles": {"evento": "Congreso Sur", "firma": "Marta Ruiz"},
                                         "charlas": [{"dia": "2027-05-14", "tipo": "charla", "nombres": ["Ana Prado", "Vera Kim"]},
                                                     {"dia": "2027-05-15", "tipo": "pausa", "nombres": []}]}}}}
    return m


def test_lo_que_no_se_pasa_sale_de_la_agenda(plugin, monkeypatch):
    vistos = []
    monkeypatch.setattr(plugin.papeles, "hoja_certificado", lambda pdf, p, d: (vistos.append((p, d)), pdf.pagina()))
    r = plugin.armar("certificados", {"quienes": ["entraron", "distancia", "oradores"], "idioma": "en"}, lambda *a: None)
    assert r["hechos"] == 3 and r["fuera"] == ["3"] and not r["sinLogo"]
    personas = {p["nombre"]: p for p, _ in vistos}
    assert set(personas) == {"Ana Prado", "Luis Sosa", "Vera Kim"} and personas["Ana Prado"]["papel"] == "orador"
    d = vistos[0][1]
    assert (d["evento"], d["firma"], d["fecha"], d["texto"]) == ("Congreso Sur", "Marta Ruiz", "14 May 2027 to 15 May 2027", "attended")


def test_cada_uno_con_los_dias_en_que_vino(plugin, monkeypatch):
    vistos = {}
    monkeypatch.setattr(plugin.papeles, "hoja_certificado", lambda pdf, p, d: (vistos.__setitem__(p["nombre"], p.get("fecha")), pdf.pagina()))
    ana, *_, otro = plugin.plugin.respuestas["padron_ver"]["gente"]
    ana["datos"] = {"entradas": {"2027-05-15": 1, "2027-05-20": 1}}  # el 20 no es del programa
    otro.update(estado="llego", datos={"entradas": {"2027-05-14": 1, "2027-05-15": 1}})
    plugin.armar("certificados", {}, lambda *a: None)
    assert vistos == {"Ana Prado": "15 de mayo de 2027", "No Vino": None}, "quien vino todos los días lleva la del evento"
    assert plugin.con_sus_dias([ana], ["2027-05-14", "2027-05-15", "2027-05-20"], str.upper, "y")[0]["fecha"] == "2027-05-15 y 2027-05-20"


def test_los_logos_de_los_auspiciantes(plugin, tmp_path):
    from PIL import Image
    Image.new("RGB", (40, 20), "red").save(tmp_path / "a.png")
    privado = plugin.plugin.respuestas["oficio"]["vista"]["privado"]
    privado.update(auspiciantes=[{"logo": "a.png"}, {"logo": "se-borro.png"}, {"logo": ""}], pantalla={"carpetaLogos": str(tmp_path)})

    def imagenes(cual):
        carpeta = Path(plugin.armar(cual, {"quienes": ["1"]}, lambda *a: None)["carpeta"])
        return next(f for f in carpeta.glob("*Ana Prado*")).read_bytes().count(b"/DeviceRGB")
    assert imagenes("credenciales") == imagenes("certificados") == 0, "sin elegirlo no van"
    privado["papeles"]["apoyo"] = True
    assert imagenes("credenciales") == imagenes("certificados") == 1


def test_solo_las_que_se_piden_y_nunca_sin_evento(plugin):
    r = plugin.armar("credenciales", {"quienes": ["4"], "logo": "/no/esta.png"}, lambda *a: None)
    assert r["hechas"] == ["4"] and r["sinLogo"] and list(Path(r["carpeta"]).glob("*No Vino*"))
    assert plugin.armar("credenciales", {}, lambda *a: None)["hechos"] == 3
    plugin.plugin.respuestas["oficio"] = {}
    with pytest.raises(plugin.Falta, match="sin_evento"):
        plugin.armar("credenciales", {}, lambda *a: None)


def test_el_orden_no_mira_los_acentos():
    assert [p["nombre"] for p in papeles.ordenadas(gente("Zoe", "Álvaro", "ana", " "))] == ["Álvaro", "ana", "Zoe"]


@pytest.mark.parametrize("hoja", ["a4", "carta"])
def test_con_todo_largo_el_certificado_no_pisa_la_firma(hoja, monkeypatch, tmp_path):
    """Nombre y evento de dos renglones, con el renglón de horas y logos: queda lugar para firmar."""
    monkeypatch.setattr(papeles, "en_fila", lambda *a: None)
    lineas, textos = [], []
    monkeypatch.setattr(papeles.Pdf, "linea", lambda self, x, y, *a: lineas.append(y))
    monkeypatch.setattr(papeles.Pdf, "texto", lambda self, x, y, texto, *a, **k: textos.append((texto, y)))
    alto, ancho = papeles.HOJAS[hoja]
    papeles.hoja_certificado(papeles.Pdf(tmp_path / "x.pdf", ancho, alto, papeles.letras()),
                             {"nombre": "María de los Ángeles Fernández Etcheverry de la Fuente y Montenegro", "papel": "orador"},
                             {**DATOS, "evento": "XXIII Congreso Latinoamericano de Movilidad, Transporte y Ciudades Sostenibles 2027",
                              "fecha": "14 de mayo de 2027 y 16 de mayo de 2027", "detalle": "16 horas, a distancia", "firma": "Marta Ruiz", "apoyo": ["un logo"]})
    detalle = next(y for t, y in textos if t.startswith("16 horas"))
    assert lineas[0] - detalle >= 12

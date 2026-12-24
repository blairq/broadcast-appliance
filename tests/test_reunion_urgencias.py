"""OurMeet (interfaces/Reuniones.qml) con las fuentes que suma el programa de verdad: el botón de urgencia de «Mostrar»
tapa toda pantalla compartida que se vea y devuelve solo lo que tapó él, y elegir otro documento con uno a la vista no
cambia la imagen hasta «Mostrarlo». Abre la ventana con tools/dev/ver-interfaz.py; sin PySide6 se saltea."""
import importlib.util
import json
import re
import subprocess
import sys
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent

# Como quedan las escenas de «Reunión de trabajo híbrida» al abrir el programa: arranque/Invitados.cpp suma, escondidas,
# las pantallas de cada invitado y la del remoto con la palabra, con esos nombres.
ESCENAS = {
    "La mesa": [{"name": "Cámara", "typeId": "ba_gst_fuente"},
                {"name": "Remoto con la palabra 2", "typeId": "ba_gst_fuente", "shown": False},
                {"name": "Remoto con la palabra 2 — contenido", "typeId": "ba_gst_fuente", "shown": False},
                {"name": "Invitado 1 — pantalla", "typeId": "ba_gst_fuente", "shown": False},
                {"name": "Invitado 2 — pantalla", "typeId": "ba_gst_fuente", "shown": False}],
    "El documento": [{"name": "Fondo", "typeId": "color_source_v3"}, {"name": "PDF", "typeId": "ba_pdf"}],
    "Tu pantalla": [{"name": "Fondo", "typeId": "color_source_v3"}, {"name": "Pantalla", "typeId": "screen_capture"},
                    {"name": "Cámara", "typeId": "ba_gst_fuente"}],
    "La pantalla de otro": [{"name": "Remoto con la palabra — contenido", "typeId": "ba_gst_fuente", "shown": False},
                            {"name": "Remoto con la palabra — contenido 2", "typeId": "ba_gst_fuente"}],
}

# Las fuentes de las escenas, como SourcesModel: una escena por vez (`scene`), y deTodas() para recorrerlas.
FUENTES = """
    property QtObject sources: QtObject {
        property string scene: ""
        property var e: (%s)
        signal puesta(string nombre)
        function deTodas() {
            const l = []
            for (const k in e) for (const f of e[k]) l.push({ escena: k, name: f.name, typeId: f.typeId, shown: f.shown !== false, rect: Qt.rect(0, 0, 1, 1) })
            return l
        }
        function setVisible(n, si) {
            const f = (e[scene] || []).find(x => x.name === n)
            if (!f) { studio.anotar("visible:NO ESTA:" + scene + ":" + n); return false }
            f.shown = si; studio.anotar("visible:" + scene + ":" + n + ":" + si); return true
        }
        function remove(n) { return false }
        function ponerEnEscenas(tipo, titulo, ajustes, rect, escenas, cual) { return "" }
    }
"""

BUSCAR = """
    const buscar = (o, que) => { if (que(o)) return o
                                 for (const h of Array.from(o.children || []).concat(Array.from(o.data || []))) { const r = h && h !== o ? buscar(h, que) : null; if (r) return r }
                                 return null }
    const pieza = (nombre) => buscar(contentItem, o => typeof o[nombre] === "function")
    const boton = (n) => buscar(contentItem, o => o.objectName === n)
    const visibles = () => Object.entries(Studio.sources.e).map(([k, l]) => l.filter(f => f.shown !== false).map(f => k + "|" + f.name)).reduce((a, b) => a.concat(b), [])
    const abierto = () => Array.from(data).concat(Array.from(contentItem.data)).some(x => x && x.acceptText !== undefined && x.opened)
"""


def correr(tmp_path, pantalla, codigo, datos):
    if importlib.util.find_spec("PySide6") is None:
        pytest.skip("sin PySide6")
    texto = (RAIZ / "tools/dev/interfaz/Studio.qml").read_text(encoding="utf-8")
    texto = texto.replace("property QtObject escenas: QtObject {", "property QtObject escenas: QtObject {\n        function usar(v, si, que) {}", 1)
    texto = texto.replace("function speakerOnAir(uid, si) {", "function newPin(p) { studio.anotar(\"pin nuevo\") }\n        property var onAir: []\n        function speakerOnAir(uid, si) {", 1)
    fin = texto.rstrip().rfind("}")
    studio = tmp_path / "Studio.qml"
    studio.write_text(texto[:fin] + FUENTES % json.dumps(ESCENAS, ensure_ascii=False) + "}\n", encoding="utf-8")
    (tmp_path / "datos.json").write_text(json.dumps(datos, ensure_ascii=False), encoding="utf-8")
    r = subprocess.run([sys.executable, str(RAIZ / "tools/dev/ver-interfaz.py"), "Reuniones", "--pantalla", pantalla, "--salida", str(tmp_path),
                        "--studio", str(studio), "--datos", str(tmp_path / "datos.json"),
                        "--ejecutar", "(function() {" + BUSCAR + codigo + "})()"],
                       capture_output=True, text=True, encoding="utf-8", timeout=120)
    m = re.search(r"^→ (.*)$", r.stdout, re.M)
    if m is None and ("No module" in r.stderr or "cannot open shared object" in r.stderr):
        pytest.skip(r.stderr[-200:])
    assert m, r.stdout[-1500:] + r.stderr[-1500:]
    return json.loads(m[1])


def test_el_boton_de_urgencia_tapa_lo_que_se_ve(tmp_path):
    r = correr(tmp_path, "4", """
        const t = pieza("esconder")
        const b = boton("tapar:todo")
        const antes = { boton: b.text, visibles: visibles() }
        b.clicked()
        const tapado = { boton: b.text, pregunta: abierto(), visibles: visibles(), escondidas: t.escondidas.length }
        t.esconder(false) // lo que hace «Mostrarla» al aceptar
        return JSON.stringify({ antes: antes, tapado: tapado, despues: { boton: b.text, visibles: visibles() } })""",
               {"currentScene": "Tu pantalla", "escenas.nombres": list(ESCENAS)})
    assert r["antes"]["boton"] == "Tapar toda la pantalla compartida", "con pantallas escondidas del programa, igual se ve una"
    assert r["tapado"]["pregunta"] is False, "lo urgente no pregunta"
    assert "Tu pantalla|Pantalla" not in r["tapado"]["visibles"]
    assert "La pantalla de otro|Remoto con la palabra — contenido 2" not in r["tapado"]["visibles"], "una repetida también es compartida"
    assert r["tapado"]["boton"] == "Volver a mostrarla" and r["tapado"]["escondidas"] == 2
    # Vuelve lo que tapó el botón, y nada de lo que el programa tenía escondido.
    vuelven = set(r["despues"]["visibles"]) - set(r["tapado"]["visibles"])
    assert vuelven == {"Tu pantalla|Pantalla", "La pantalla de otro|Remoto con la palabra — contenido 2"}
    assert not any("Invitado" in v or v.endswith("Remoto con la palabra 2") for v in r["despues"]["visibles"])
    assert r["despues"]["boton"] == "Tapar toda la pantalla compartida"


def test_elegir_otro_documento_no_lo_muestra(tmp_path):
    r = correr(tmp_path, "5", """
        const d = pieza("dejarDeMostrar")
        Studio.hecho = []
        d.elegir("sueldos")
        const elegido = { pedido: Array.from(Studio.hecho), espera: d.enEspera, aLaVista: d.aLaVista }
        boton("documento:mostrar").clicked()
        return JSON.stringify({ elegido: elegido, mostrado: Array.from(Studio.hecho), escena: Studio.currentScene })""",
               {"currentScene": "El documento", "escenas.nombres": list(ESCENAS),
                "pdfEscena.fuentes": [{"nombre": "PDF", "documento": "propuesta", "pagina": 1, "paginas": 4}],
                "pdfEscena.documentos": [{"id": "propuesta", "titulo": "Propuesta", "paginas": 4},
                                         {"id": "sueldos", "titulo": "Sueldos (solo acá)", "paginas": 2}]})
    assert r["elegido"]["aLaVista"] is True
    assert r["elegido"]["pedido"] == [] and r["elegido"]["espera"] == "sueldos", "con uno a la vista, elegir no cambia la imagen"
    assert r["mostrado"] == ["pdf:sueldos:1"] and r["escena"] == "El documento", "cambia recién con «Mostrarlo»"


def test_terminar_no_deja_a_nadie_adentro(tmp_path):
    r = correr(tmp_path, "trabajo", """
        for (const [u, n] of [["a", "Ana"], ["b", "Luis"]]) Studio.conference.inside.append({ uid: u, name: n, hand: false, connected: true, speaker: false, cam: false, mic: false })
        const pregunta = loQueToca().confirmar
        Studio.hecho = []
        terminar()
        return JSON.stringify({ pregunta: pregunta, hecho: Array.from(Studio.hecho) })""",
               {"escenas.nombres": list(ESCENAS), "oficio.vista": {"temas": [{"id": "m1", "titulo": "Presupuesto", "estado": "hecho"}]}})
    assert "Quedan 2 personas a distancia" in r["pregunta"], "la pregunta dice cuántos quedan"
    assert {"sacar:a", "sacar:b"} <= set(r["hecho"]), "al terminar se despide a todos"


def test_la_lista_de_outlook(tmp_path):
    r = correr(tmp_path, "2", """
        return JSON.stringify(pieza("leerLista").leerLista('"Pérez, Ana" <ana@x.com>, Luis <luis@x.com>; "Gómez, Eva" eva@x.com'))""", {})
    assert r == [{"nombre": "Pérez, Ana", "correo": "ana@x.com"}, {"nombre": "Luis", "correo": "luis@x.com"},
                 {"nombre": "Gómez, Eva", "correo": "eva@x.com"}]


def test_cambiar_el_pin_es_a_proposito(tmp_path):
    r = correr(tmp_path, "2", """
        Studio.hecho = []
        boton("invitar:otroPin").clicked()
        const d = Array.from(data).concat(Array.from(contentItem.data)).find(x => x && x.acceptText !== undefined && x.opened)
        return JSON.stringify({ pregunta: d ? d.title + " " + d.text : "", hecho: Array.from(Studio.hecho) })""", {})
    assert "dejan de servir" in r["pregunta"], "avisa que las invitaciones mandadas dejan de servir"
    assert "pin nuevo" not in r["hecho"], "no lo cambia sin aceptar"


def test_dar_la_palabra_no_cambia_la_escena(tmp_path):
    """Tocar una cara o «Dársela» pone a esa persona en «El que habla» (el lugar 1); «Ya habló» la saca y le baja la mano."""
    r = correr(tmp_path, "trabajo", """
        const todos = (o, que, l) => { if (que(o)) l.push(o); for (const h of Array.from(o.children || [])) todos(h, que, l); return l }
        const palabra = () => todos(contentItem, o => o.objectName === "gente:palabra", []).map(b => b.texto)
        const c = Studio.conference
        c.inside.append({ uid: "a", name: "Ana", hand: true, connected: true, speaker: "", cam: true, mic: true })
        c.lugares.append({ nombre: "Luis", pid: "b", info: "", sinRetorno: false, semaforo: "ok" })
        const pide = palabra()
        Studio.hecho = []
        todos(contentItem, o => o.objectName === "gente:cara", []).find(o => o.pid === "b").tocar()
        boton("gente:palabra").tocado()
        const dada = Array.from(Studio.hecho)
        c.onAir = [{ uid: "a", name: "Ana" }]
        const habla = palabra()
        Studio.hecho = []
        boton("gente:palabra").tocado()
        return JSON.stringify({ pide: pide, dada: dada, habla: habla, sacada: Array.from(Studio.hecho), escena: Studio.currentScene })""",
               {"currentScene": "La mesa", "escenas.nombres": list(ESCENAS), "oficio.vista": {"temas": [{"id": "m1", "titulo": "Presupuesto", "estado": "actual"}]}})
    assert r["pide"] == ["Dársela"] and r["dada"] == ["palabra:b:true", "palabra:a:true"]
    assert r["habla"] == ["Ya habló"], "quien habla deja de figurar como que la pide"
    assert r["sacada"] == ["palabra:a:false", "pedir:a:lower-hand"]
    assert r["escena"] == "La mesa"


def test_preparar_la_proxima_cierra_como_terminar(tmp_path):
    """La ventana o el asistente: al subir el número de la reunión se corta todo, como con «Terminar»."""
    r = correr(tmp_path, "6", """
        Studio.conference.inside.append({ uid: "a", name: "Ana", hand: false, connected: true, speaker: false, cam: false, mic: false })
        empezada = true; avisadoGrabar = true
        Studio.hecho = []
        boton("minuta:proxima").clicked()
        const d = Array.from(data).concat(Array.from(contentItem.data)).find(x => x && x.acceptText !== undefined && x.opened)
        const pregunta = d ? d.text : ""
        // Lo que hace el motor con «nueva», venga de donde venga.
        Studio.oficio.vista = { temas: [{ id: "m1", titulo: "Obra", estado: "pendiente" }], privado: { numero: 2 } }
        return JSON.stringify({ pregunta: pregunta, hecho: Array.from(Studio.hecho), empezada: empezada, avisado: avisadoGrabar, boton: loQueToca().texto })""",
               {"escenas.nombres": list(ESCENAS), "evento.guionVm.abierto": "Lunes de operaciones",
                "oficio.vista": {"temas": [{"id": "m1", "titulo": "Presupuesto", "estado": "hecho"}],
                                 "decisiones": [{"id": "d1", "texto": "Se aprueba"}], "privado": {"numero": 1}}})
    assert "1 persona a distancia" in r["pregunta"], "pregunta antes de despedir"
    assert "sacar:a" in r["hecho"] or "despedir:a" in r["hecho"], "no queda nadie a distancia"
    assert r["empezada"] is False and r["avisado"] is False, "la próxima vuelve a avisar antes de grabar"
    assert r["boton"] == "Empezar la reunión"

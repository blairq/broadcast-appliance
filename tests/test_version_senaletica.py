"""Los carteles (versiones/senaletica): las reglas que cada tele cumple sola, y que el teléfono se vea como la ventana.

Las reglas (web/cartelera.js) corren en Node, con horas fijas de Buenos Aires.
"""
import json
import re
import shutil
import subprocess
from pathlib import Path

import pytest

RAIZ = Path(__file__).resolve().parent.parent
VERSION = RAIZ / "versiones" / "senaletica"

PRUEBA = r"""
const C = require(process.argv[2]);
const H = "America/Argentina/Buenos_Aires";
const a = (dia, hora) => Date.parse("2026-12-" + dia + "T" + hora + ":00-03:00");
const va = (h, dia, hora) => C.vigente(h, C.reloj(a(dia, hora), H));
const manana = { dias: [], desde: "08:00", hasta: "12:00" };
const noche = { dias: [5], desde: "20:00", hasta: "02:00" };   // el viernes, hasta la madrugada
const listas = [{ id: "l1", titulo: "Desayuno", horario: manana }, { id: "l2", titulo: "Noche", horario: noche }, { id: "l3", titulo: "Bebidas", horario: null }];
const renglones = (n) => Array.from({ length: n }, (_, i) => ({ nombre: "p" + i }));
const r = {};
r.reloj = C.reloj(a(23, "00:30"), H);
r.manana = [va(manana, 23, "07:59"), va(manana, 23, "08:00"), va(manana, 23, "11:59"), va(manana, 23, "12:00")];
r.noche = [va(noche, 25, "19:59"), va(noche, 25, "20:00"), va(noche, 26, "01:59"), va(noche, 26, "02:00"), va(noche, 24, "21:00")];
r.siempre = va(null, 23, "03:00");
r.proxima = C.proxima(listas, C.reloj(a(23, "13:00"), H));
r.sinProxima = C.proxima([listas[2]], C.reloj(a(23, "13:00"), H));
// Las fechas y los días sin horas (revisión adversarial, punto 12).
const enero = Date.parse("2027-01-10T00:00:00-03:00");
r.proximaVencida = C.proxima([{ horario: manana, hastaMs: a(23, "12:00") }], C.reloj(a(23, "13:00"), H), a(23, "13:00"));
r.proximaTemporada = C.proxima([{ horario: manana, desdeMs: enero }], C.reloj(a(23, "13:00"), H), a(23, "13:00"));
r.proximaSinHoras = C.proxima([{ horario: { dias: [2, 3], desde: "", hasta: "" } }], C.reloj(a(24, "13:00"), H), a(24, "13:00"));
r.ninguna = C.listasDe({ listas }, { listas: [], ninguna: true }).length;
const cafe = { precio: "$ 3.200", precioAntes: "$ 3.500", proximo: { precio: "$ 3.500", desdeMs: a(24, "08:00") } };
r.precio = [C.precio(cafe, a(24, "07:59")), C.precio(cafe, a(24, "08:00"))];
const tarta = { agotado: true, agotadoHastaMs: a(24, "00:00") };
r.agotado = [C.agotado(tarta, a(23, "23:59")), C.agotado(tarta, a(24, "00:00")), C.agotado({ agotado: true }, a(24, "00:00"))];
const datos = { listas, avisos: [{ texto: "hoy", hastaMs: a(24, "00:00") }, { texto: "ya", urgente: true }, { texto: "despues", desdeMs: a(25, "08:00") }, { texto: "" }],
                pantallas: [{ id: "p1", nombre: "Mostrador", muestra: "listas", listas: ["l3", "borrada", "l1"] }] };
r.avisos = [C.avisos(datos, a(23, "10:00")).map((x) => x.texto), C.avisos(datos, a(25, "09:00")).map((x) => x.texto)];
r.pantalla = [C.pantalla(datos, "p1").nombre, C.pantalla(datos, "Mostrador").id, C.pantalla(datos, "").id, C.pantalla(datos, "otra"), C.pantalla({ listas }, "").muestra];
r.fecha = [23, 24, 25].map((d) => C.enFecha({ desdeMs: a(24, "00:00"), hastaMs: a(25, "00:00") }, a(d, "10:00"))).concat(C.enFecha({}, 1));
r.vaElVivo = [C.vaElVivo({ vivoHastaMs: a(23, "20:00") }, a(23, "19:59")), C.vaElVivo({ vivoHastaMs: a(23, "20:00") }, a(23, "20:00")), C.vaElVivo({}, 1)];
r.porHoja = [C.porHoja("grande", false), C.porHoja("mediana", false), C.porHoja("columnas", true), C.porHoja(undefined, false)];
r.deLaPantalla = C.listasDe(datos, datos.pantallas[0]).map((l) => l.id);
r.hojas = C.hojas([{ items: renglones(9) }, { items: [] }, { items: renglones(8) }], 8).map((h) => h.items.length);
r.vivo = ["https://www.youtube.com/watch?v=jfKfPfyJRdk", "https://youtu.be/jfKfPfyJRdk", "https://www.youtube.com/live/jfKfPfyJRdk?si=x", "https://sala.example/video.mp4",
          "https://www.twitch.tv/canal", "javascript:alert(1)", "https://youtube.com.example/watch?v=jfKfPfyJRdk", "https://youtu.be/\"><script>", ""].map(C.vivo);
console.log(JSON.stringify(r));
"""


@pytest.fixture(scope="module")
def reglas(tmp_path_factory):
    node = shutil.which("node")
    if not node:
        pytest.skip("sin Node")
    js = tmp_path_factory.mktemp("carteles") / "prueba.js"
    js.write_text(PRUEBA, encoding="utf-8")
    out = subprocess.run([node, str(js), str(VERSION / "web" / "cartelera.js")], capture_output=True, text=True, encoding="utf-8", check=True)
    return json.loads(out.stdout)


def test_cada_lista_va_a_su_hora(reglas):
    assert reglas["reloj"] == {"dia": 3, "min": 30}
    assert reglas["manana"] == [False, True, True, False]
    assert reglas["siempre"]


def test_un_horario_que_cruza_la_medianoche_es_del_dia_en_que_empieza(reglas):
    assert reglas["noche"] == [False, True, True, False, False]


def test_cerrado_dice_cuando_vuelve(reglas):
    assert reglas["proxima"] == {"enMin": 19 * 60, "desde": "08:00", "dia": 4, "hoy": False, "fecha": 0}
    assert reglas["sinProxima"] is None


def test_fuera_de_hora_no_promete_lo_que_no_va(reglas):
    """Una lista vencida no vuelve; una de temporada dice su fecha; una de días sin horas, el día."""
    assert reglas["proximaVencida"] is None
    t = reglas["proximaTemporada"]
    assert t["desde"] == "08:00" and t["dia"] == 7 and t["fecha"] == 1799550000000 + 8 * 3600000
    assert reglas["proximaSinHoras"]["dia"] == 2 and reglas["proximaSinHoras"]["desde"] == ""
    assert reglas["ninguna"] == 0


def test_el_precio_programado_vale_desde_su_minuto(reglas):
    assert reglas["precio"] == [{"precio": "$ 3.200", "antes": "$ 3.500"}, {"precio": "$ 3.500", "antes": ""}]


def test_lo_agotado_vuelve_solo_al_otro_dia(reglas):
    assert reglas["agotado"] == [True, False, True]


def test_los_avisos_vencen_y_el_urgente_va_primero(reglas):
    assert reglas["avisos"] == [["ya", "hoy"], ["ya", "despues"]]


def test_que_muestra_cada_tele(reglas):
    # Una que se quitó no pasa a mostrar otra cosa; sin ninguna cargada, se ve todo.
    assert reglas["pantalla"] == ["Mostrador", "p1", "p1", None, "listas"]
    assert reglas["deLaPantalla"] == ["l3", "l1"]


def test_la_carta_de_temporada_y_el_partido_tienen_fecha(reglas):
    assert reglas["fecha"] == [False, True, False, True]
    assert reglas["vaElVivo"] == [True, False, True]


def test_cuantos_entran_con_cada_letra(reglas):
    assert reglas["porHoja"] == [7, 10, 18, 7]


def test_lo_que_no_entra_pasa_a_otra_hoja_pareja(reglas):
    assert reglas["hojas"] == [5, 4, 8]


def test_solo_se_muestra_un_vivo_que_se_puede(reglas):
    yt, corto, live, archivo, *no = reglas["vivo"]
    assert yt == corto == live and yt["url"].startswith("https://www.youtube.com/embed/jfKfPfyJRdk?")
    assert archivo == {"tipo": "video", "url": "https://sala.example/video.mp4"}
    assert no == [None] * 5


# --- El teléfono de quien atiende usa los colores de la ventana ---------------------------------

VARIABLES = {"fondo": "fondo", "tinta": "texto", "tenue": "texto-suave", "principal": "principal", "sobrePrincipal": "sobre",
             "acento": "acento", "sobreAcento": "acento-texto", "tarjeta": "superficie", "linea": "borde"}


def test_el_mostrador_tiene_los_temas_de_la_ventana():
    qml = (RAIZ / "src/app/qml/interfaces/Senaletica.qml").read_text(encoding="utf-8")
    css = (VERSION / "control/mostrador/mostrador.css").read_text(encoding="utf-8")
    temas = re.findall(r'id: "(\w+)", nombre: qsTr\([^)]*\),(?: forma: [\d.]+,)?\s*color: \{(.*?)\}', qml, re.S)
    assert len(temas) == 4
    for tema, colores in temas:
        ventana = dict(re.findall(r'(\w+): "(#\w+)"', colores))
        bloque = re.search(r'body\[data-local="%s"\] \{(.*?)\}' % tema, css)
        assert bloque, tema
        telefono = dict(re.findall(r"--([\w-]+): (#\w+)", bloque[1]))
        assert {k: telefono.get(v) for k, v in VARIABLES.items()} == ventana, tema


# --- La tele anda en televisores viejos (revisión adversarial, punto 1) ---------------------------------------------
# La versión mínima es Chromium 63: el navegador de los Samsung de 2019 y los LG de 2020 (los de antes no sirven; lo dicen
# el paso «conectar» del asistente y la ventana «Ponerla»). Se revisa todo lo que carga pantalla.html, también lo común.
CHROMIUM_MINIMO = 63
NUEVO_EN_JS = [
    (r"\?\.(?!\d)", "?.", 80),
    (r"\?\?", "??", 80),
    (r"\breplaceChildren\b", "replaceChildren", 86),
    (r"\.replaceAll\(", "replaceAll", 85),
    (r"\.at\(", "Array.at", 92),
    (r"\bstructuredClone\b", "structuredClone", 98),
    (r"\bObject\.fromEntries\b", "Object.fromEntries", 73),
    (r"\.flatMap\(|\.flat\(", "flat", 69),
    (r"\ballSettled\b", "Promise.allSettled", 76),
    (r"\bqueueMicrotask\b", "queueMicrotask", 71),
    (r"\.matchAll\(", "matchAll", 73),
    (r"\bcatch\s*\{", "catch sin variable", 66),
    (r"(\|\||&&|\?\?)=", "asignación lógica", 85),
    (r"\.trimStart\(|\.trimEnd\(", "trimStart", 66),
    (r"\.findLast(Index)?\(", "findLast", 97),
    (r"\bResizeObserver\b", "ResizeObserver", 64),
    (r"\(\?<[A-Za-z]", "grupos con nombre", 64),
    (r"\bstatic\s+\w+\s*=|\s#[A-Za-z_]\w*\s*[=;(]", "campos de clase", 72),
]
NUEVO_EN_CSS = [
    (r"(?<![\w-])gap\s*:", "gap (en flex, 84)", 84),
    (r"\baspect-ratio\b", "aspect-ratio", 88),
    (r"(?<![\w-])inset\s*:", "inset", 87),
    (r"\b(clamp|min|max)\(", "clamp, min y max", 79),
    (r":(is|where)\(", ":is y :where", 88),
]


def _sin_comentarios(texto, css=False):
    texto = re.sub(r"/\*.*?\*/", "", texto, flags=re.S)
    return texto if css else re.sub(r"(^|\s)//[^\n]*", r"\1", texto)


def _carga_la_tele():
    html = (VERSION / "web" / "pantalla.html").read_text(encoding="utf-8")
    for ref in re.findall(r'(?:src|href)="([^"]+\.(?:js|css))"', html):
        yield (RAIZ / "assets" / "web" / ref.lstrip("/")) if ref.startswith("/") else (VERSION / "web" / ref)


def test_la_tele_anda_en_televisores_viejos():
    archivos = list(_carga_la_tele())
    assert any(f.name == "pantalla.js" for f in archivos) and any(f.name == "canal.js" for f in archivos)
    malos = []
    for f in archivos:
        texto = _sin_comentarios(f.read_text(encoding="utf-8"), css=f.suffix == ".css")
        for patron, que, desde in NUEVO_EN_CSS if f.suffix == ".css" else NUEVO_EN_JS:
            if desde > CHROMIUM_MINIMO and re.search(patron, texto, flags=re.M):
                malos.append(f"{f.relative_to(RAIZ)}: {que} (Chromium {desde})")
        if f.suffix == ".js":
            # AbortController (66) solo después de preguntar si está; hourCycle (73) con hour12 al lado.
            if re.search(r"new AbortController\(\)", texto) and not re.search(r'typeof AbortController === "function"', texto):
                malos.append(f"{f.relative_to(RAIZ)}: AbortController sin preguntar (Chromium 66)")
            for linea in texto.splitlines():
                if "hourCycle" in linea and "hour12" not in linea:
                    malos.append(f"{f.relative_to(RAIZ)}: hourCycle sin hour12 (Chromium 73)")
            # globalThis (71) solo como respaldo fuera del navegador.
            if re.search(r"\bglobalThis\b", texto.replace('typeof window !== "undefined" ? window : globalThis', "")):
                malos.append(f"{f.relative_to(RAIZ)}: globalThis (Chromium 71)")
    assert not malos, "La tele usa cosas que un televisor viejo no tiene:\n" + "\n".join(malos)


def test_al_telefono_le_llega_lo_que_usa():
    """permisos.json → recibe: lo que no se nombra no llega. Cada dato de la vista que lee el mostrador tiene que estar."""
    permisos = json.loads((VERSION / "control/mostrador/permisos.json").read_text(encoding="utf-8"))
    recibe = set(permisos["recibe"]["oficio"])
    js = (VERSION / "control/mostrador/mostrador.js").read_text(encoding="utf-8")
    usa = {"vista.privado." + x for x in re.findall(r"privado\.([a-zA-Z]+)", js)}
    usa |= {"vista." + x for x in re.findall(r"\bdatos\.([a-zA-Z]+)", js) if x != "privado"}
    assert usa and usa <= recibe, sorted(usa - recibe)
    assert "vista.privado.horarios" not in recibe  # lo que no usa no le llega

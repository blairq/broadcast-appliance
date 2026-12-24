"""La tele de OurSigns (pantalla.js) cuando en la misma computadora se abre otro lugar que tiene una tele con el mismo id.

Corre la página de verdad en Node, con un documento, una red y un reloj de mentira.
"""

import json
import shutil
import subprocess

import pytest

from test_versiones import RAIZ

WEB = RAIZ / "versiones/senaletica/web"
PRUEBA = r"""
const fs = require("fs"), vm = require("vm");
const [, , carpeta, guion] = process.argv;
let ahora = Date.UTC(2026, 11, 24, 12), turnos = [], numero = 0;
class Nodo {
  constructor() { this.hijos = []; this.texto = ""; this.hidden = false; this.className = ""; this.dataset = {}; this.style = { setProperty() {} }; this.classList = { add() {}, remove() {}, toggle() {} }; }
  append(...x) { this.hijos.push(...x); } appendChild(x) { this.hijos.push(x); return x; }
  replaceChildren(...x) { this.hijos = x; } setAttribute() {} addEventListener() {} remove() {}
  set textContent(x) { this.texto = String(x); this.hijos = []; }
  get textContent() { return [this.texto, ...this.hijos.map((x) => (typeof x === "string" ? x : x.textContent))].join(" "); }
}
const lugar = (id, nombre, producto) => ({ activo: true, nombre, huso: "UTC", idioma: "es", tema: "cafe", oficio: { tipo: "cartelera", datos: {
  lugar: id, avisos: [], puestos: [], turno: null, listas: [{ id: "a", titulo: "Lista", horario: null, items: [{ id: "i", nombre: producto, detalle: "", precio: "$ 1" }] }],
  pantallas: [{ id: "p1", nombre: "Mostrador", muestra: "listas", listas: [], fotos: [], segundos: 12 }] } } });
const LUGARES = { cafe: lugar("l1", "Café", "Medialuna"), otro: lugar("l2", "Consultorios", "Consulta") };
const guardado = {};
let abierto = "cafe", canal = null, pagina = null;
function abrir(direccion) {
  turnos = [];
  const nodos = {}, documento = { body: new Nodo(), documentElement: new Nodo(), createElement: () => new Nodo(), createDocumentFragment: () => new Nodo(), createTextNode: (x) => String(x), querySelector: () => null, querySelectorAll: () => [],
    addEventListener() {}, getElementById: (id) => nodos[id] || (nodos[id] = new Nodo()) };
  class Reloj extends Date { constructor(...x) { super(...(x.length ? x : [ahora])); } static now() { return ahora; } }
  const luego = (f, ms, cada) => { turnos.push({ n: ++numero, f, ms: ahora + ms, cada }); return numero; };
  const u = new URL("http://local/pantalla.html" + direccion);
  const m = { document: documento, location: { search: u.search, hash: u.hash, href: u.href, origin: u.origin }, navigator: { onLine: true }, innerWidth: 1920, innerHeight: 1080, URL, URLSearchParams, AbortController, Intl, console,
    Date: Reloj, addEventListener() {}, localStorage: { getItem: (k) => guardado[k] || null, setItem: (k, v) => { guardado[k] = v; } },
    setTimeout: (f, ms) => luego(f, ms, 0), setInterval: (f, ms) => luego(f, ms, ms), clearTimeout: (n) => { turnos = turnos.filter((x) => x.n !== n); }, clearInterval() {},
    fetch: async () => ({ ok: true, json: async () => JSON.parse(JSON.stringify(LUGARES[abierto])) }), BACanal: { abrir: (o) => { canal = o; } } };
  m.window = m;
  vm.createContext(m);
  for (const f of ["cartelera.js", "pantalla.js"]) vm.runInContext(fs.readFileSync(carpeta + "/" + f, "utf8"), m, { filename: f });
  pagina = nodos;
}
async function pasa(segundos) {
  const fin = ahora + segundos * 1000;
  for (;;) {
    await new Promise(setImmediate); // lo que contestó la red
    const x = turnos.filter((y) => y.ms <= fin).sort((a, b) => a.ms - b.ms)[0];
    if (!x) break;
    ahora = Math.max(ahora, x.ms);
    if (x.cada) x.ms += x.cada; else turnos = turnos.filter((y) => y !== x);
    x.f();
  }
  ahora = fin;
}
(async () => {
  const salen = [];
  for (const [que, x] of JSON.parse(guion)) {
    if (que === "guardado") guardado["cartelera:p1"] = JSON.stringify({ estado: { nombre: LUGARES[x].nombre, huso: "UTC", idioma: "es", tema: "cafe", datos: { ...LUGARES[x].oficio.datos, lugar: undefined } }, desfase: 0, ultimaVez: ahora - 60000 });
    if (que === "programa") abierto = x;
    if (que === "tele") abrir(x);
    if (que === "pasan") await pasa(x);
    if (que === "ver") salen.push([/Medialuna/.test(pagina.hoja.textContent) ? "cafe" : /Consulta/.test(pagina.hoja.textContent) ? "otro" : "nada", !pagina.corte.hidden, canal.que().split(" · ").pop()]);
  }
  console.log(JSON.stringify(salen));
})();
"""


@pytest.fixture(scope="module")
def tele(tmp_path_factory):
    node = shutil.which("node")
    if not node:
        pytest.skip("sin Node")
    js = tmp_path_factory.mktemp("tele") / "tele.js"
    js.write_text(PRUEBA, encoding="utf-8")

    def corre(*pasos):
        out = subprocess.run([node, str(js), str(WEB), json.dumps(pasos)], capture_output=True, text=True, encoding="utf-8", check=True)
        return json.loads(out.stdout)

    return corre


VER = ("ver", None)


def test_una_tele_de_antes_no_se_queda_con_el_otro_lugar(tele):
    """La que ya estaba colgada: contesta primero el otro lugar y después se abre el café. Nadie la toca."""
    pasos = [("programa", "otro"), ("tele", "?p=p1#k=c0de"), ("pasan", 5), ("programa", "cafe"), ("pasan", 22), VER,
             ("tele", "?p=p1#k=c0de"), ("pasan", 3), VER]
    assert tele(("guardado", "cafe"), *pasos) == [["cafe", False, "ok, suelta"]] * 2
    assert tele(*pasos) == [["cafe", False, "ok, suelta"]] * 2  # tampoco una sin nada guardado


def test_con_la_direccion_nueva_solo_muestra_lo_suyo(tele):
    d = ("tele", "?p=p1&l=l1#k=c0de")
    assert tele(("programa", "cafe"), d, ("pasan", 3), VER, ("programa", "otro"), ("pasan", 25), VER, d, ("pasan", 3), VER,
                ("programa", "cafe"), ("pasan", 3), VER) == [["cafe", False, "ok"], ["cafe", True, "quitada"], ["cafe", True, "quitada"], ["cafe", False, "ok"]]


def test_una_nueva_no_empieza_por_el_otro(tele):
    assert tele(("programa", "otro"), ("tele", "?p=p1&l=l1"), ("pasan", 5), VER, ("programa", "cafe"), ("pasan", 3), VER) == [
        ["nada", False, "quitada"], ["cafe", False, "ok"]]

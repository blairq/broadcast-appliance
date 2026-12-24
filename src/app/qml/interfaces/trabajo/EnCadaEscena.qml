// Pone una misma fuente en varias escenas (los subtítulos, el tablero, un tapado) y dice qué hay en cada una.
// La lista de fuentes es la de una escena por vez y la comparten todas las piezas: se recorre de a una pieza
// (turnoDeFuentes, en la ventana), y al final vuelve a la escena que estaba.
import QtQuick
import QtQuick.Controls
import BA

Item {
    id: raiz
    visible: false
    /// El tipo de la fuente; con `prefijos`, solo las que se llaman así.
    property string tipo: ""
    property var prefijos: []
    /// Las de la escena que se mira: [nombre].
    property var puestas: []
    readonly property bool ocupado: porPoner.length > 0
    signal listo()

    property var porPoner: []
    property string volverA: ""
    property string nombre: ""
    property string base: ""
    property var ajustes: ({})
    property rect donde
    property bool nueva: false
    property bool pedido: false

    readonly property var ventana: ApplicationWindow.window
    readonly property bool turnoDeOtra: !!ventana && !!ventana.turnoDeFuentes && ventana.turnoDeFuentes !== raiz
    function soltarTurno() { if (ventana && ventana.turnoDeFuentes === raiz) ventana.turnoDeFuentes = null }
    Component.onDestruction: soltarTurno()

    function esMia(f) { return f.typeId === tipo && (prefijos.length === 0 || prefijos.some(p => f.name.startsWith(p))) }
    /// La pantalla de alguien: la de esta computadora o la que comparte uno de los que están lejos.
    function esCompartida(f) { return /(screen|window|monitor|display)_capture/.test(f.typeId) || /— (contenido|pantalla|content|screen)$/.test(f.name) }
    function deLaEscena() {
        const l = []
        for (let i = 0; i < capas.count; ++i) { const o = capas.objectAt(i); if (o) l.push({ name: o.name, typeId: o.typeId, shown: o.shown, rect: Qt.rect(o.rx, o.ry, o.rw, o.rh) }) }
        return l
    }
    function mirar() { puestas = deLaEscena().filter(esMia).map(f => f.name) }
    /// Todas las fuentes de todas las escenas: [{escena, name, typeId, shown, rect}]. null si otra pieza está recorriendo.
    function recorrer() {
        if (ocupado || turnoDeOtra) return null
        const antes = Studio.sources.scene, l = []
        for (const e of Array.from(Studio.escenas.nombres)) {
            Studio.sources.scene = e
            for (const f of deLaEscena()) l.push(Object.assign({ escena: e }, f))
        }
        Studio.sources.scene = antes || Studio.currentScene
        return l
    }
    /// Hace algo en una escena, y vuelve a la que se miraba. false si otra pieza está recorriendo.
    function en(escena, que) {
        if (ocupado || turnoDeOtra) return false
        const antes = Studio.sources.scene
        Studio.sources.scene = escena
        que()
        Studio.sources.scene = antes || Studio.currentScene
        return true
    }

    Instantiator {
        id: capas
        model: Studio.sources
        delegate: QtObject {
            required property string name; required property string typeId; required property bool shown
            required property real rx; required property real ry; required property real rw; required property real rh
        }
        onObjectAdded: (i, o) => {
            // Una fuente nace abajo a la derecha: apenas aparece va a su lugar, sin esperar la vuelta.
            if (raiz.pedido && o.name === raiz.nombre) Qt.callLater(raiz.ubicar)
            mirando.restart(); if (raiz.ocupado) espera.restart()
        }
        onObjectRemoved: mirando.restart()
    }
    Timer { id: mirando; interval: 0; onTriggered: raiz.mirar() }
    Timer { id: espera; interval: 250; onTriggered: raiz.seguir(false) }
    Timer { id: tope; interval: 4000; onTriggered: raiz.seguir(true) }
    Timer { id: cola; interval: 200; onTriggered: raiz.empezar() }

    function ubicar() { if (pedido && nombre !== "") Studio.sources.setRect(nombre, donde.x, donde.y, donde.width, donde.height) }
    /// `escenas`: en cuáles (todas si no va). `otraMas`: una fuente nueva aunque ya haya una de ese tipo.
    /// `cual`: la que ya existe en otra escena, para sumar esa misma.
    function poner(titulo, conAjustes, rect, escenas, otraMas, cual) {
        if (ocupado) return
        base = titulo; ajustes = conAjustes; donde = rect; nueva = otraMas === true; nombre = cual || ""
        // La que se ve, primero: es la que se comprueba.
        porPoner = escenas || [Studio.currentScene].concat(Array.from(Studio.escenas.nombres).filter(n => n !== Studio.currentScene))
        empezar()
    }
    function empezar() {
        if (!ocupado) return
        if (turnoDeOtra) { cola.restart(); return } // otra pieza está recorriendo: cada una a su turno
        if (ventana && ventana.turnoDeFuentes !== undefined) ventana.turnoDeFuentes = raiz
        volverA = Studio.sources.scene
        entrar()
    }
    function entrar() {
        pedido = false
        if (porPoner.length === 0) { tope.stop(); Studio.sources.scene = volverA || Studio.currentScene; soltarTurno(); listo(); return }
        Studio.sources.scene = porPoner[0]
        tope.restart(); espera.restart()
    }
    function seguir(vencido) {
        if (!ocupado || cola.running) return
        mirar()
        const c = nombre !== "" ? (puestas.includes(nombre) ? nombre : "") : nueva ? "" : puestas[0] || ""
        if (c === "" && !pedido && !vencido) {
            pedido = true
            if (nombre === "") nombre = Studio.sources.addConAjustes(tipo, base, ajustes)
            else Studio.sources.addExisting(nombre)
            return
        }
        if (c === "" && !vencido) return
        if (c !== "") { nombre = c; ubicar() }
        porPoner = porPoner.slice(1)
        entrar()
    }
}

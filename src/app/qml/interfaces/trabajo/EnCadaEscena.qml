// Pone una misma fuente en varias escenas (los subtítulos, el tablero, un tapado). La lista de fuentes es la de
// una escena por vez: se recorre una, se espera a que aparezca la fuente, se la ubica y se pasa a la que sigue.
// Al final vuelve a la que estaba.
import QtQuick
import BA

Item {
    id: raiz
    visible: false
    /// El tipo de la fuente; con `prefijo`, solo las que se llaman así.
    property string tipo: ""
    property string prefijo: ""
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

    function mirar() {
        const l = []
        for (let i = 0; i < capas.count; ++i) { const o = capas.objectAt(i); if (o && o.typeId === tipo && (prefijo === "" || o.name.startsWith(prefijo))) l.push(o.name) }
        puestas = l
    }
    Instantiator {
        id: capas
        model: Studio.sources
        delegate: QtObject { required property string name; required property string typeId }
        onObjectAdded: { mirando.restart(); if (raiz.ocupado) espera.restart() }
        onObjectRemoved: mirando.restart()
    }
    Timer { id: mirando; interval: 0; onTriggered: raiz.mirar() }
    Timer { id: espera; interval: 250; onTriggered: raiz.seguir(false) }
    Timer { id: tope; interval: 4000; onTriggered: raiz.seguir(true) }

    /// `escenas`: en cuáles (todas si no va). `otraMas`: una fuente nueva aunque ya haya una de ese tipo.
    function poner(titulo, conAjustes, rect, escenas, otraMas) {
        if (ocupado) return
        base = titulo; ajustes = conAjustes; donde = rect; nueva = otraMas === true; nombre = ""
        volverA = Studio.sources.scene
        // La que se ve, primero: es la que se comprueba.
        porPoner = escenas || [Studio.currentScene].concat(Array.from(Studio.escenas.nombres).filter(n => n !== Studio.currentScene))
        entrar()
    }
    function entrar() {
        if (porPoner.length === 0) { tope.stop(); if (volverA !== "") Studio.sources.scene = volverA; listo(); return }
        pedido = false
        Studio.sources.scene = porPoner[0]
        tope.restart(); espera.restart()
    }
    function seguir(vencido) {
        if (!ocupado) return
        mirar()
        const c = nombre !== "" ? (puestas.includes(nombre) ? nombre : "") : nueva ? "" : puestas[0] || ""
        if (c === "" && !pedido && !vencido) {
            pedido = true
            if (nombre === "") nombre = Studio.sources.addConAjustes(tipo, base, ajustes)
            else Studio.sources.addExisting(nombre)
            return
        }
        if (c === "" && !vencido) return
        if (c !== "") { nombre = c; if (pedido) Studio.sources.setRect(c, donde.x, donde.y, donde.width, donde.height) }
        porPoner = porPoner.slice(1)
        entrar()
    }
}

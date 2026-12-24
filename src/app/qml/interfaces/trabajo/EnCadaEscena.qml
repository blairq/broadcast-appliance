// Pone una misma fuente en varias escenas (los subtítulos, el tablero, un tapado) y dice qué hay en cada una,
// sin cambiar la escena que se mira. Lo hace la base (SourcesModel::ponerEnEscenas) en un solo pedido.
import QtQuick
import BA

Item {
    id: raiz
    visible: false
    /// El tipo de la fuente; con `prefijos`, solo las que se llaman así.
    property string tipo: ""
    property var prefijos: []
    /// La que se está poniendo, o "".
    property string poniendo: ""
    readonly property bool ocupado: poniendo !== ""
    readonly property bool turnoDeOtra: false // cada pedido es uno solo: no hay turnos
    signal listo()

    function esMia(f) { return f.typeId === tipo && (prefijos.length === 0 || prefijos.some(p => f.name.startsWith(p))) }
    /// La pantalla de alguien: la de esta computadora o la que comparte uno de los que están lejos.
    function esCompartida(f) { return /(screen|window|monitor|display)_capture/.test(f.typeId) || /— (contenido|pantalla|content|screen)( \d+)?$/.test(f.name) }
    /// Todas las fuentes de todas las escenas: [{escena, name, typeId, shown, rect}].
    function recorrer() { return Studio.sources ? Array.from(Studio.sources.deTodas()) : [] }
    /// Hace algo en una escena, y vuelve a la que se miraba.
    function en(escena, que) {
        const antes = Studio.sources.scene
        Studio.sources.scene = escena
        que()
        Studio.sources.scene = antes || Studio.currentScene
        return true
    }
    /// `escenas`: en cuáles (todas si no va). `otraMas`: una fuente nueva aunque ya haya una así.
    /// `cual`: la que ya existe, para sumar esa misma.
    function poner(titulo, ajustes, rect, escenas, otraMas, cual) {
        if (ocupado) return
        const ya = cual || otraMas ? null : recorrer().find(esMia)
        poniendo = Studio.sources.ponerEnEscenas(tipo, titulo, ajustes, rect, escenas || Array.from(Studio.escenas.nombres), cual || (ya ? ya.name : ""))
    }
    Connections {
        target: Studio.sources || null
        ignoreUnknownSignals: true
        function onPuesta(nombre) { if (nombre === raiz.poniendo) { raiz.poniendo = ""; raiz.listo() } }
    }
}

// Los subtítulos de la sala, para quien necesita leer lo que se dice. Un botón: el micrófono elegido pasa a
// texto en esta computadora y el cuadro «Subtítulos» queda abajo, en todas las escenas.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var voz: Studio.voz
    readonly property var motores: voz ? voz.reconocedores.motores || [] : []
    readonly property bool bajado: motores.some(m => m.instalado)
    readonly property var fuentes: Studio.audio ? Array.from(Studio.audio.sources).map(f => f.nombre) : []
    property string elegida: ""
    readonly property string fuente: elegida !== "" ? elegida : prendida ? prendida.fuente
                                     : voz && fuentes.includes(voz.microfono) ? voz.microfono : fuentes[0] || ""
    /// La que ya pasa a texto sin parar: {fuente, modo, flujo}.
    readonly property var prendida: voz ? Array.from(voz.fuentesTexto).find(f => f.modo === "continuo") || null : null
    readonly property var ultima: voz && prendida ? Array.from(voz.transcripcion).filter(t => t.fuente === prendida.flujo || t.fuente === prendida.fuente).pop() || null : null

    // --- Lo que hay que bajar una sola vez --------------------------------------------------------
    readonly property var faltan: Studio.modelos && Studio.modelos.catalogo
                                  ? Array.from(Studio.modelos.catalogo).filter(m => (m.tipo === "voz" || m.tipo === "vad") && !m.instalado) : []
    readonly property bool bajando: faltan.some(m => Array.from(Studio.modelos.enCola).indexOf(m.repo) >= 0)
    function bajar() { for (const m of faltan) Studio.modelos.descargar(m.repo) } // cómo va, en la cola de descargas

    // --- El cuadro, en cada escena ------------------------------------------------------------------
    // La lista de fuentes es la de una escena por vez: se recorre una, se espera a que aparezca el
    // cuadro, se lo pone abajo y se pasa a la que sigue. Al final vuelve a la que estaba.
    property var porPoner: []
    property string volverA: ""
    property string cuadro: ""
    property string flujo: ""
    function filaDelCuadro() { for (let i = 0; i < capas.count; ++i) { const o = capas.objectAt(i); if (o && o.typeId === "ba_subtitulos") return o } return null }
    Instantiator {
        id: capas
        model: Studio.sources
        delegate: QtObject { required property string name; required property string typeId }
        onObjectAdded: if (raiz.porPoner.length > 0) espera.restart()
    }
    Timer { id: espera; interval: 250; onTriggered: raiz.seguir(false) }
    Timer { id: tope; interval: 4000; onTriggered: raiz.seguir(true) }
    function ponerCuadros() {
        volverA = Studio.sources.scene
        // La que se ve, primero: es la que se comprueba.
        porPoner = [Studio.currentScene].concat(Array.from(Studio.escenas.nombres).filter(n => n !== Studio.currentScene))
        entrar()
    }
    function entrar() {
        if (porPoner.length === 0) { tope.stop(); if (volverA !== "") Studio.sources.scene = volverA; return }
        Studio.sources.scene = porPoner[0]
        tope.restart(); espera.restart()
        pedido = false
    }
    property bool pedido: false
    function seguir(vencido) {
        if (porPoner.length === 0) return
        const c = filaDelCuadro()
        if (!c && !pedido && !vencido) {
            pedido = true
            if (cuadro === "") cuadro = Studio.sources.addConAjustes("ba_subtitulos", qsTr("Subtítulos"), { flujo: flujo, caracteres: 42, lineas: 2 })
            else Studio.sources.addExisting(cuadro)
            return
        }
        if (!c && !vencido) return
        if (c) { cuadro = c.name; if (pedido) Studio.sources.setRect(c.name, 0.1, 0.8, 0.8, 0.16) }
        porPoner = porPoner.slice(1)
        entrar()
    }

    function prender() {
        const error = voz.setTexto(fuente, "continuo")
        if (error) { Studio.notify(error, "error"); return }
        const f = Array.from(voz.fuentesTexto).find(x => x.fuente === fuente && x.modo === "continuo")
        flujo = f ? f.flujo : fuente
        ponerCuadros()
    }
    function apagar() { if (prendida) voz.setTexto(prendida.fuente, "") }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: !raiz.voz || !raiz.voz.disponible ? qsTr("Este programa no trae el reconocimiento de voz.")
              : !raiz.bajado ? raiz.bajando ? qsTr("Bajando el reconocimiento de voz. Podés seguir con lo demás.")
                                            : qsTr("Para quien necesita leer lo que se dice. La primera vez se baja el reconocimiento de voz, y después anda sin internet.")
              : raiz.prendida ? qsTr("Lo que se dice en la sala sale escrito abajo, para todos. Puede errar nombres y números.")
                              : qsTr("Para quien necesita leer lo que se dice en la sala. El sonido no sale de esta computadora.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    // Qué micrófono, solo si hay para elegir.
    Flow {
        visible: raiz.bajado && !raiz.prendida && raiz.fuentes.length > 1
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.fuentes.slice(0, 6)
            delegate: GlassButton { required property string modelData; compact: true; text: modelData; active: raiz.fuente === modelData; onClicked: raiz.elegida = modelData }
        }
    }
    Text {
        visible: !!raiz.prendida
        Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
        text: raiz.ultima ? qsTr("Lo último: «%1»").arg(raiz.ultima.texto) : qsTr("Decí una frase para probar.")
        textFormat: Text.PlainText
        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
    }
    GlassButton {
        visible: !!raiz.voz && raiz.voz.disponible
        active: !raiz.prendida
        enabled: raiz.prendida ? true : raiz.bajado ? raiz.fuente !== "" : !raiz.bajando
        text: raiz.prendida ? qsTr("Sacar los subtítulos") : raiz.bajado ? qsTr("Poner subtítulos") : raiz.bajando ? qsTr("Bajando…") : qsTr("Bajar")
        onClicked: raiz.prendida ? raiz.apagar() : raiz.bajado ? raiz.prender() : raiz.bajar()
    }
    Item { Layout.fillHeight: true }
}

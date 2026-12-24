// Tapar una parte de lo que se ve: el correo que avisa, un número que no tiene que salir. Se elige la escena, se
// mira sin mostrársela a nadie y se marca arriba de la imagen; queda un rectángulo liso, para los de afuera y para
// la grabación. Es liso y no borroso a propósito: de un borroso a veces se puede leer lo que había. Para lo
// urgente, un botón esconde la pantalla compartida en todas las escenas.
// El programa suma, escondidas, las pantallas de los invitados que todavía no compartieron nada (arranque/Invitados.cpp):
// que haya alguna escondida no quiere decir que esté todo tapado. El botón mira las que se ven, y al volver a
// mostrar devuelve solo las que escondió él.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    /// Con qué nombres nacen en cada idioma: los hechos con el programa en otro idioma también son tapados.
    readonly property var nombres: [qsTr("Tapado"), "Tapado", "Covered"]
    /// Todas las fuentes de todas las escenas (EnCadaEscena.recorrer).
    property var todo: []
    readonly property var tapados: todo.filter(f => capas.esMia(f))
    readonly property var compartidas: todo.filter(f => capas.esCompartida(f))
    /// Las que se ven en alguna escena ahora: lo que el botón de urgencia tiene que tapar.
    readonly property var visibles: compartidas.filter(f => f.shown)
    /// Las que escondió el botón («escena|nombre»), para devolver esas y no las que el programa tenía escondidas.
    property var porElBoton: []
    function clave(f) { return f.escena + "|" + f.name }
    readonly property var escondidas: compartidas.filter(f => !f.shown && porElBoton.includes(clave(f)))
    /// La que se está tapando. De entrada, la de la pantalla compartida: es donde aparece lo que no se esperaba.
    property string escena: ""
    readonly property var conf: Studio.conference
    /// Alguien lo está viendo o queda guardado: destapar se pregunta.
    readonly property bool hayTestigos: Studio.aire.recording || Studio.aire.transmitiendo || conf.maxGuests - conf.slotsFree > 0
    readonly property var colores: [["gris", qsTr("Gris"), 0xFF2A2A2A], ["negro", qsTr("Negro"), 0xFF000000], ["blanco", qsTr("Blanco"), 0xFFFFFFFF]]
    property string color: "gris"

    EnCadaEscena { id: capas; tipo: "color_source_v3"; prefijos: raiz.nombres; onListo: raiz.releer() }
    Suscripcion { objetivo: Studio.escenas; que: raiz.escena; activa: raiz.visible && raiz.escena !== "" }
    Timer { id: releyendo; interval: 300; onTriggered: raiz.releer() }
    function releer() {
        const l = capas.recorrer()
        if (l === null) { releyendo.restart(); return } // otra pieza está recorriendo
        todo = l
        const hay = Array.from(Studio.escenas.nombres)
        if (!hay.includes(escena)) { const c = compartidas.find(f => f.shown) || compartidas[0]; escena = c ? c.escena : Studio.currentScene || hay[0] || "" }
        mirar()
    }
    function mirar() { if (visible && !capas.ocupado && !capas.turnoDeOtra && escena !== "") Studio.sources.scene = escena }
    function elegir(e) { escena = e; mirar() }
    onVisibleChanged: if (visible) releer(); else if (!capas.ocupado && !capas.turnoDeOtra) Studio.sources.scene = Studio.currentScene
    Component.onCompleted: {
        color = String(Studio.uiValor("ourmeet.tapado", "gris"))
        try { porElBoton = JSON.parse(String(Studio.uiValor("ourmeet.escondidas", "[]"))) } catch (e) { porElBoton = [] }
        releer()
    }
    function recordar(l) { porElBoton = l; Studio.uiGuardar("ourmeet.escondidas", JSON.stringify(l)) }
    Connections { target: Studio.escenas; ignoreUnknownSignals: true; function onListaCambio() { releyendo.restart() } }

    function tapar(x, y, ancho, alto) {
        const c = colores.find(k => k[0] === color) || colores[0]
        capas.poner(qsTr("Tapado"), { color: c[2], width: 640, height: 360 }, Qt.rect(x, y, ancho, alto), [escena], true)
    }
    function destapar(cuales) {
        preguntar(cuales.length === 1 ? qsTr("¿Destapar esa parte de «%1»?").arg(cuales[0].escena) : qsTr("¿Destapar todo?"), qsTr("Destapar"), () => {
            for (const f of cuales) capas.en(f.escena, () => Studio.sources.remove(f.name))
            releyendo.restart()
        })
    }
    /// Lo urgente: toda pantalla compartida que se vea sale de la imagen, en todas las escenas, sin elegir nada ni
    /// cambiar lo que se está mostrando. `si` false: vuelven solo las que escondió este botón.
    function esconder(si) {
        const l = si ? visibles : escondidas
        for (const f of l) capas.en(f.escena, () => Studio.sources.setVisible(f.name, !si))
        const claves = l.map(clave)
        recordar(si ? porElBoton.concat(claves.filter(k => !porElBoton.includes(k))) : porElBoton.filter(k => !claves.includes(k)))
        todo = todo.map(f => l.includes(f) ? Object.assign({}, f, { shown: !si }) : f)
        releyendo.restart()
    }
    function preguntar(titulo, boton, hace) {
        if (!hayTestigos) { hace(); return }
        ventana.confirm({ title: titulo, text: Studio.aire.recording ? qsTr("Se está grabando: lo que se destape queda en la grabación.") : qsTr("Los que están adentro lo van a ver enseguida."),
                          accept: boton, reject: qsTr("Cancelar"), action: hace })
    }

    // --- Lo urgente ---------------------------------------------------------------------------
    RowLayout {
        visible: raiz.compartidas.length > 0
        Layout.fillWidth: true
        spacing: 10
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.visibles.length === 0 ? qsTr("La pantalla compartida no se ve en ninguna escena.") : qsTr("¿Se está viendo algo que no tenía que verse?")
            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
        }
        // Mientras se vea alguna, el botón tapa, de un toque y sin preguntar: es lo urgente.
        GlassButton {
            objectName: "tapar:todo"
            visible: raiz.visibles.length > 0 || raiz.escondidas.length > 0
            active: raiz.visibles.length > 0; activeColor: Theme.live
            enabled: !capas.ocupado
            text: raiz.visibles.length > 0 ? qsTr("Tapar toda la pantalla compartida") : qsTr("Volver a mostrarla")
            onClicked: raiz.visibles.length > 0 ? raiz.esconder(true) : raiz.preguntar(qsTr("¿Volver a mostrar la pantalla compartida?"), qsTr("Mostrarla"), () => raiz.esconder(false))
        }
    }

    // --- Una parte ------------------------------------------------------------------------------
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.escena === Studio.currentScene ? qsTr("Arrastrá sobre la imagen para tapar una parte. Esta escena se está viendo ahora.")
                                                  : qsTr("Arrastrá sobre la imagen para tapar una parte. Esta escena la ves solo vos: nadie más la está mirando.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: Array.from(Studio.escenas.nombres)
            delegate: GlassButton {
                required property string modelData
                readonly property int cuantos: raiz.tapados.filter(f => f.escena === modelData).length
                compact: true; enabled: !capas.ocupado
                active: raiz.escena === modelData
                text: cuantos > 0 ? modelData + " (" + cuantos + ")" : modelData
                Accessible.name: cuantos > 0 ? qsTr("%1, con partes tapadas").arg(modelData) : modelData
                onClicked: raiz.elegir(modelData)
            }
        }
    }
    Item {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 180
        Rectangle {
            id: cuadro
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height * 16 / 9); height: width * 9 / 16
            color: Theme.cajaDeVideo
            clip: true
            VideoItem { anchors.fill: parent; source: "scene" } // la elegida, aunque no se esté mostrando
            Rectangle {
                id: marca
                visible: dedo.pressed
                x: Math.min(dedo.x0, dedo.x1); y: Math.min(dedo.y0, dedo.y1)
                width: Math.abs(dedo.x1 - dedo.x0); height: Math.abs(dedo.y1 - dedo.y0)
                color: Theme.sobreVideo(0.35); border { width: 2; color: Theme.textoEnVideo }
            }
            MouseArea {
                id: dedo
                objectName: "tapar:imagen"
                anchors.fill: parent
                enabled: !capas.ocupado
                cursorShape: Qt.CrossCursor
                preventStealing: true
                property real x0; property real y0; property real x1; property real y1
                onPressed: (m) => { x0 = x1 = m.x; y0 = y1 = m.y }
                onPositionChanged: (m) => { x1 = Math.max(0, Math.min(width, m.x)); y1 = Math.max(0, Math.min(height, m.y)) }
                onReleased: {
                    if (Math.abs(x1 - x0) < 12 || Math.abs(y1 - y0) < 12) return // un toque sin querer
                    raiz.tapar(Math.min(x0, x1) / width, Math.min(y0, y1) / height, Math.abs(x1 - x0) / width, Math.abs(y1 - y0) / height)
                }
            }
        }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        // Donde aparecen los avisos de la computadora, si se comparte la pantalla entera.
        GlassButton { compact: true; enabled: !capas.ocupado; text: qsTr("Avisos de Mac (arriba a la derecha)"); onClicked: raiz.tapar(0.78, 0, 0.22, 0.2) }
        GlassButton { compact: true; enabled: !capas.ocupado; text: qsTr("Avisos de Windows (abajo a la derecha)"); onClicked: raiz.tapar(0.78, 0.72, 0.22, 0.28) }
        Repeater {
            model: raiz.colores
            delegate: GlassButton {
                required property var modelData
                compact: true; text: modelData[1]; active: raiz.color === modelData[0]
                Accessible.name: qsTr("Tapar con %1").arg(modelData[1])
                onClicked: { raiz.color = modelData[0]; Studio.uiGuardar("ourmeet.tapado", modelData[0]) }
            }
        }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Tapa siempre el mismo lugar: si movés la ventana o bajás por la planilla, no la sigue.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }

    // --- Lo que está tapado, en todas ---------------------------------------------------------------
    Repeater {
        model: Array.from(new Set(raiz.tapados.map(f => f.escena)))
        delegate: RowLayout {
            id: de
            required property string modelData
            readonly property var suyos: raiz.tapados.filter(f => f.escena === modelData)
            Layout.fillWidth: true
            spacing: 6
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                text: de.suyos.length === 1 ? qsTr("«%1» tiene una parte tapada").arg(de.modelData) : qsTr("«%1» tiene %2 partes tapadas").arg(de.modelData).arg(de.suyos.length)
                color: Theme.text; font { family: Theme.font; pixelSize: 14 }
            }
            GlassButton { compact: true; visible: de.suyos.length > 1; enabled: !capas.ocupado; text: qsTr("Sacar la última"); onClicked: raiz.destapar([de.suyos[de.suyos.length - 1]]) }
            GlassButton { compact: true; enabled: !capas.ocupado; text: de.suyos.length > 1 ? qsTr("Sacar todas") : qsTr("Sacar"); Accessible.name: qsTr("Destapar «%1»").arg(de.modelData); onClicked: raiz.destapar(de.suyos) }
        }
    }
}

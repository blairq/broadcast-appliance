// Lo que conduce quien está solo frente a la cámara: las escenas y, abajo de ellas, cuatro botones
// grandes. Taparse, cerrar el micrófono, hacer una pausa y repetir lo que acaba de pasar.
//
// La pausa y la repetición las lleva la ventana (Creadores.qml): acá solo se piden.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool tira: true
    readonly property var ventana: ApplicationWindow.window
    readonly property var micros: Array.from(Studio.inputs.audioInputs).map(e => e.name)
    /// Cada micrófono, con su mudo de ahora: el mudo también se cambia desde el mezclador.
    readonly property bool callado: {
        let hay = false
        for (let i = 0; i < tiras.count; ++i) {
            const t = tiras.objectAt(i)
            if (!t || !raiz.micros.includes(t.name)) continue
            if (!t.muted) return false
            hay = true
        }
        return hay
    }

    /// La placa tapa la imagen y no el sonido: con el micrófono abierto se oye todo.
    readonly property bool seEscapa: Studio.salidas.placa.placa === true && Studio.aire.transmitiendo && micros.length > 0 && !callado && !ventana.tapado

    Instantiator {
        id: tiras
        model: Studio.mixer
        delegate: QtObject { required property string name; required property bool muted }
    }

    component Mandado: Rectangle {
        id: m
        property string texto: ""
        property string detalle: ""
        property string icono: ""
        property bool prendido: false
        property color encendido: Theme.live
        readonly property color letra: prendido ? Theme.sobre(encendido) : Theme.text
        signal tocado()
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 62; radius: Theme.redondeo(14)
        color: prendido ? encendido : raton.containsMouse ? Theme.velo(0.14) : Theme.panel
        border { width: activeFocus ? 2 : 1; color: activeFocus ? Theme.text : prendido ? encendido : Theme.glassBorder }
        opacity: enabled ? 1 : 0.45
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: detalle !== "" ? texto + ". " + detalle : texto
        Accessible.onPressAction: if (enabled) tocado()
        Keys.onReturnPressed: tocado()
        Keys.onSpacePressed: tocado()
        RowLayout {
            anchors { fill: parent; leftMargin: m.width < 140 ? 10 : 14; rightMargin: 8 }
            spacing: 10
            // Con la ventana chica se va el dibujo, no la palabra.
            Text { visible: m.width >= 140; text: m.icono; color: m.letra; font.pixelSize: 20 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: m.texto; color: m.letra
                       font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""; text: m.detalle; color: m.letra; opacity: 0.8
                       font { family: Theme.font; pixelSize: 12 } }
            }
        }
        MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: m.tocado() }
    }

    Escenas { tira: true; titulo: "" }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Mandado {
            icono: "◼"
            texto: raiz.ventana.tapado ? qsTr("Mostrar") : qsTr("Privacidad")
            detalle: raiz.ventana.tapado ? qsTr("Nadie ve ni oye") : raiz.ventana.retardo > 0 ? qsTr("Tapa y borra") : qsTr("Tapa todo")
            prendido: raiz.ventana.tapado
            onTocado: raiz.ventana.taparse()
        }
        Mandado {
            icono: "●"
            enabled: raiz.micros.length > 0
            texto: qsTr("Micrófono")
            detalle: raiz.micros.length === 0 ? qsTr("No hay ninguno") : raiz.callado ? qsTr("Cerrado") : raiz.seEscapa ? qsTr("Se oye con la placa") : qsTr("Abierto")
            prendido: raiz.callado || raiz.seEscapa
            encendido: raiz.callado ? Theme.live : Theme.warn
            onTocado: { const si = !raiz.callado; for (const n of raiz.micros) Studio.mixer.setMuted(n, si) }
        }
        Mandado {
            icono: "❚❚"
            texto: raiz.ventana.enPausa ? qsTr("Volver") : qsTr("Pausa")
            detalle: raiz.ventana.enPausa ? qsTr("A «%1»").arg(raiz.ventana.dePausa) : qsTr("Sin micrófono")
            prendido: raiz.ventana.enPausa
            encendido: Theme.accent
            onTocado: raiz.ventana.pausar(raiz.micros, raiz.callado)
        }
        Mandado {
            icono: "↺"
            texto: raiz.ventana.repitiendo ? qsTr("Cortarla") : qsTr("Repetir")
            detalle: raiz.ventana.repitiendo ? qsTr("Vuelve sola")
                : raiz.ventana.repeticion.activa === true ? qsTr("Últimos %1 s").arg(raiz.ventana.segundosRepeticion) : qsTr("Tocá para prenderla")
            prendido: raiz.ventana.repitiendo
            encendido: Theme.accent
            onTocado: raiz.ventana.repetir()
        }
    }
}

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
    /// La placa y las escenas de espera, pausa y cierre no tapan el sonido: con el micrófono abierto se oye todo.
    readonly property bool seEscapa: ventana.abiertos.length > 0 && !ventana.tapado
                                     && ((Studio.salidas.placa.placa === true && Studio.aire.transmitiendo) || (ventana.escenaCallada && (Studio.aire.transmitiendo || Studio.aire.recording)))

    component Mandado: Rectangle {
        id: m
        property string texto: ""
        property string detalle: ""
        property string icono: ""
        property string tecla: "" ///< la que lo hace con el juego adelante
        property bool prendido: false
        property color encendido: Theme.live
        readonly property color letra: prendido ? Theme.sobre(encendido) : Theme.text
        signal tocado()
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 66; radius: Theme.redondeo(14)
        color: prendido ? encendido : raton.containsMouse ? Theme.velo(0.14) : Theme.panel
        border { width: activeFocus ? 2 : 1; color: activeFocus ? Theme.text : prendido ? encendido : Theme.glassBorder }
        opacity: enabled ? 1 : 0.45
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: [texto, detalle, tecla].filter(x => x !== "").join(". ")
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
                       font { family: Theme.font; pixelSize: m.width < 120 ? 13 : 15; weight: Font.Bold } }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""; text: m.detalle; color: m.letra; opacity: 0.8
                       font { family: Theme.font; pixelSize: 12 } }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""; text: m.tecla; color: m.letra; opacity: 0.8
                       font { family: Theme.font; pixelSize: 11 } }
            }
        }
        MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: m.tocado() }
    }

    Escenas { tira: true; titulo: "" }
    // --- La cuenta regresiva, mientras se ve la escena de espera --------------------------------------
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.ventana.esperando
        spacing: 6
        Text {
            Layout.fillWidth: true; Layout.preferredWidth: 10
            elide: Text.ElideRight
            text: raiz.ventana.cuenta > 0 ? qsTr("Empieza en %1").arg(Theme.mmss(raiz.ventana.cuenta))
                : raiz.ventana.cuenta === 0 ? qsTr("Ya es la hora") : qsTr("Cuenta regresiva")
            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
        }
        Repeater {
            model: [3, 5, 10, 15]
            delegate: GlassButton {
                required property int modelData
                text: qsTr("%1 min").arg(modelData)
                active: raiz.ventana.cuenta < 0 && raiz.ventana.minutosDeCuenta === modelData
                Accessible.name: qsTr("Empezar en %1 minutos").arg(modelData)
                onClicked: raiz.ventana.contar(modelData)
            }
        }
        TextField {
            id: hora
            implicitWidth: 92; implicitHeight: 38
            horizontalAlignment: Text.AlignHCenter
            placeholderText: "21:30"
            maximumLength: 5
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: hora.activeFocus ? Theme.text : Theme.glassBorder }
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 14 }
            Accessible.name: qsTr("A qué hora empieza")
            ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
            onAccepted: if (raiz.ventana.anotar("cuenta", { hora: text, sinDeshacer: true })) { clear(); focus = false }
        }
        GlassButton {
            visible: raiz.ventana.cuenta >= 0
            text: "✕"; Accessible.name: qsTr("Sacar la cuenta regresiva")
            onClicked: raiz.ventana.anotar("cuenta", { sinDeshacer: true })
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Mandado {
            icono: "◼"
            tecla: raiz.ventana.teclas[raiz.ventana.tapado ? "destapar" : "tapar"] || ""
            texto: raiz.ventana.tapado ? qsTr("Mostrar") : qsTr("Privacidad")
            detalle: raiz.ventana.tapado ? qsTr("Nadie ve ni oye") : raiz.ventana.retardo > 0 ? qsTr("Tapa y borra") : qsTr("Tapa todo")
            prendido: raiz.ventana.tapado
            onTocado: raiz.ventana.taparse()
        }
        Mandado {
            icono: "●"
            enabled: raiz.ventana.micros.length > 0
            tecla: raiz.ventana.teclas["oficio_microfono"] || ""
            texto: qsTr("Micrófono")
            detalle: raiz.ventana.micros.length === 0 ? qsTr("Falta conectarlo") : raiz.ventana.callado ? qsTr("Cerrado") : raiz.seEscapa ? qsTr("Abierto: te oyen") : qsTr("Abierto")
            prendido: raiz.ventana.callado || raiz.seEscapa
            encendido: raiz.ventana.callado ? Theme.live : Theme.warn
            onTocado: raiz.ventana.callar()
        }
        Mandado {
            icono: "❚❚"
            tecla: raiz.ventana.teclas["oficio_pausa"] || ""
            texto: raiz.ventana.enPausa ? qsTr("Volver") : qsTr("Pausa")
            detalle: raiz.ventana.enPausa ? qsTr("A «%1»").arg(raiz.ventana.dePausa) : qsTr("Te calla y tapa")
            prendido: raiz.ventana.enPausa
            encendido: Theme.accent
            onTocado: raiz.ventana.pausar()
        }
        Mandado {
            icono: "↺"
            tecla: raiz.ventana.teclas["oficio_repetir"] || ""
            texto: raiz.ventana.repitiendo ? qsTr("Cortarla") : qsTr("Repetir")
            detalle: raiz.ventana.repitiendo ? qsTr("Vuelve sola")
                : raiz.ventana.repeticion.activa === true ? qsTr("Últimos %1 s").arg(raiz.ventana.segundosRepeticion) : qsTr("Tocá para prenderla")
            prendido: raiz.ventana.repitiendo
            encendido: Theme.accent
            onTocado: raiz.ventana.repetir()
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.ventana.faltanTeclas
        spacing: 8
        Text {
            Layout.fillWidth: true; Layout.preferredWidth: 10
            wrapMode: Text.WordWrap
            text: qsTr("A este programa le faltan teclas para manejarlo con el juego adelante.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        }
        GlassButton { compact: true; text: qsTr("Ponerlas"); onClicked: raiz.ventana.ponerTeclas() }
    }
}

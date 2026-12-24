// Lo que escriben los que están lejos: es lo primero que usa quien no puede hablar («no los escucho»). Se lee
// entero, se contesta a todos o a uno y se puede pegar un enlace.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var conf: Studio.conference
    readonly property var sala: ApplicationWindow.window ? ApplicationWindow.window.laSala : null
    /// A quién se contesta: "" es a todos.
    property string para: ""
    property string paraNombre: ""
    function leido() { if (visible && sala) sala.sinLeer = 0 }
    onVisibleChanged: leido()
    Component.onCompleted: leido()
    /// Contestarle al último que escribió: en privado si escribió en privado.
    function contestar() {
        const u = sala ? sala.ultimo : null
        para = u && u.privado ? u.uid : ""; paraNombre = u && u.privado ? u.nombre : ""
        texto.forceActiveFocus()
    }
    function mandar() {
        if (texto.text.trim() === "") return
        conf.sendChat(para === "" ? "all" : para, texto.text.trim())
        texto.clear()
    }

    Vacio { visible: hilo.count === 0; texto: qsTr("Acá aparece lo que escriben los que están lejos. También les podés mandar un enlace.") }
    ListView {
        id: hilo
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 80
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.conf.chat
        onCountChanged: { Qt.callLater(positionViewAtEnd); raiz.leido() }
        delegate: Rectangle {
            id: globo
            required property var fromName
            required property var fromId
            required property var to
            required property var toName
            required property var text
            required property var mine
            readonly property bool mio: mine === true || fromId === "host"
            readonly property bool privado: to !== "all"
            width: ListView.view.width
            height: letras.implicitHeight + 14
            radius: Theme.redondeo(10)
            color: mio ? Theme.velo(0.09) : Theme.panel
            border { width: 1; color: Theme.glassBorder }
            Accessible.role: Accessible.StaticText
            Accessible.name: quien.text + ": " + text
            ColumnLayout {
                id: letras
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                spacing: 1
                Text {
                    id: quien
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: globo.mio ? (globo.privado ? qsTr("Vos, solo a %1").arg(globo.toName || globo.to) : qsTr("Vos, a todos"))
                                    : globo.privado ? qsTr("%1, solo a vos").arg(globo.fromName) : globo.fromName
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold }
                }
                Text { Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: globo.text; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            }
            MouseArea { anchors.fill: parent; enabled: !globo.mio; cursorShape: Qt.PointingHandCursor
                        onClicked: { raiz.para = globo.fromId; raiz.paraNombre = globo.fromName; texto.forceActiveFocus() } }
        }
    }
    RowLayout {
        visible: raiz.para !== ""
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("Solo a %1").arg(raiz.paraNombre); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        GlassButton { compact: true; text: qsTr("A todos"); onClicked: { raiz.para = ""; raiz.paraNombre = "" } }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        TextField {
            id: texto
            objectName: "chat:texto"
            Layout.fillWidth: true
            placeholderText: raiz.para === "" ? qsTr("Escribiles a todos") : qsTr("Contestale a %1").arg(raiz.paraNombre)
            Accessible.name: placeholderText
            color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: texto.activeFocus ? 2 : 0; color: Theme.text } }
            onAccepted: raiz.mandar()
        }
        GlassButton { visible: texto.text.trim() !== ""; compact: true; active: true; text: qsTr("Mandar"); onClicked: raiz.mandar() }
    }
}

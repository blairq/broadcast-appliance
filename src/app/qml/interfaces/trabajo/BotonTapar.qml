// «Tapar la clase»: negro y sin sonido, ya. Se distingue de los demás botones aunque no esté puesto, porque
// se busca con apuro. Ctrl+T y F9 solo tapan (Maestros.qml). Tocarlo de nuevo destapa, pero no en el segundo
// y medio siguiente: dos toques apurados o Enter sostenido no destapan lo que se quiso tapar.
import QtQuick
import BA

Rectangle {
    id: raiz
    readonly property var ventana: Window.window
    readonly property bool puesta: !!ventana && ventana.tapada === true
    objectName: "clase:tapar"
    implicitHeight: 58
    radius: Theme.redondeo(14)
    color: puesta ? Theme.live : raton.containsMouse ? Qt.alpha(Theme.live, 0.24) : Qt.alpha(Theme.live, 0.12)
    border { width: 2; color: Theme.live }
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: texto.text
    Accessible.onPressAction: ventana.tocarTapar()
    Keys.onReturnPressed: (e) => { if (!e.isAutoRepeat) ventana.tocarTapar() }
    Column {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 10 }
        spacing: 1
        Text {
            id: texto
            width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
            text: raiz.puesta ? qsTr("Volver a mostrar") : qsTr("Tapar la clase")
            color: raiz.puesta ? Theme.sobre(Theme.live) : Theme.text
            font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
        }
        Text {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
            text: raiz.puesta ? qsTr("En negro y sin sonido") : Qt.platform.os === "osx" ? qsTr("o ⌘T") : qsTr("o Ctrl+T")
            color: raiz.puesta ? Theme.sobre(Theme.live) : Theme.textDim
            font { family: Theme.font; pixelSize: 12 }
        }
    }
    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.ventana.tocarTapar() }
}

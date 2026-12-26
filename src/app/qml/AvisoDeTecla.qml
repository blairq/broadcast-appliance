// Lo que contesta una tecla apretada con el programa atrás (el juego a pantalla completa, la presentación, un
// pedal): qué se hizo o por qué no, unos segundos arriba a la derecha. No toma el foco ni los clics, y no sale en
// lo que se captura de la pantalla donde el sistema lo permite (Acciones::fueraDeLaCaptura).
import QtQuick
import QtQuick.Window
import BA

Window {
    id: aviso
    property string texto: ""
    property bool mal: false
    flags: Qt.ToolTip | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
    color: "transparent" // color fijo: la ventana no tiene fondo, lo pone la tarjeta
    width: Math.min(420, letras.implicitWidth + 44)
    height: letras.implicitHeight + 26
    x: Screen.virtualX + Screen.width - width - 28
    y: Screen.virtualY + 48
    visible: false
    onVisibleChanged: if (visible) Studio.acciones.fueraDeLaCaptura(aviso)

    Rectangle {
        anchors.fill: parent
        radius: Theme.redondeo(14)
        color: Theme.panel
        border { width: 2; color: aviso.mal ? Theme.live : Theme.ok }
        Text {
            id: letras
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 20 }
            wrapMode: Text.WordWrap; textFormat: Text.PlainText; maximumLineCount: 3; elide: Text.ElideRight
            text: aviso.texto
            color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
        }
    }
    Timer { id: tope; interval: aviso.mal ? 5000 : 2200; onTriggered: aviso.visible = false }
    Connections {
        target: Studio.acciones || null
        ignoreUnknownSignals: true
        function onRespondio(nombre, error) {
            if (Qt.application.state === Qt.ApplicationActive) return // se ve en la ventana
            aviso.mal = error !== ""
            aviso.texto = error === "" ? qsTr("Hecho: %1").arg(nombre) : qsTr("No se pudo: %1. %2").arg(nombre).arg(error)
            aviso.visible = true
            tope.restart()
        }
    }
}

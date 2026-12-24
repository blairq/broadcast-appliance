// Al terminar, en dos renglones: si algo sigue saliendo y dónde quedó la grabación. El detalle técnico de
// cada salida está en «Avanzado».
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var aire: Studio.aire
    component Renglon: RowLayout {
        id: r
        property string dice: ""
        property color punto: Theme.ok
        property string accion: ""
        signal pedido()
        Layout.fillWidth: true
        spacing: 10
        Rectangle { width: 12; height: 12; radius: 6; color: r.punto }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: r.dice; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        GlassButton { visible: r.accion !== ""; text: r.accion; onClicked: r.pedido() }
    }
    Renglon {
        dice: raiz.aire.transmitiendo ? qsTr("La transmisión sigue: todavía los están viendo.") : qsTr("No se está transmitiendo.")
        punto: raiz.aire.transmitiendo ? Theme.live : Theme.ok
        accion: raiz.aire.transmitiendo ? qsTr("Cortar…") : ""
        onPedido: ApplicationWindow.window.confirmStopStream()
    }
    Renglon {
        dice: raiz.aire.recording ? qsTr("Se sigue grabando.") : qsTr("No se está grabando. Lo grabado está en la carpeta de la sesión.")
        punto: raiz.aire.recording ? Theme.live : Theme.ok
        accion: raiz.aire.recording || !Studio.historico || !Studio.historico.enCurso ? "" : qsTr("Abrir la carpeta")
        onPedido: Studio.historico.abrirCarpeta(Studio.historico.enCurso, "Grabaciones")
    }
    Item { Layout.fillHeight: true }
}

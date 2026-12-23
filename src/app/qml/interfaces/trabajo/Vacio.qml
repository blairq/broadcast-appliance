// Lo que se lee donde todavía no hay nada, y el botón que lo resuelve (si lo hay).
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: vacio
    property string texto: ""
    property string accion: ""
    signal pedido()
    Layout.fillWidth: true
    spacing: 10
    Text {
        Layout.fillWidth: true
        text: vacio.texto
        wrapMode: Text.WordWrap
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton { visible: vacio.accion !== ""; text: vacio.accion; onClicked: vacio.pedido() }
}

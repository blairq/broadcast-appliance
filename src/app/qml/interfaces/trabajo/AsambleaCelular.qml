// El teléfono de quien recibe en la puerta: se suma con un QR y se aprueba acá. Abre
// control/puerta (versiones/asambleas/control/puerta/), con el permiso del oficio y ninguno más.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    /// El botón para sumar uno; sin él, solo quien está esperando que lo aprueben.
    property bool conBoton: true
    readonly property var pedidos: Studio.controlWeb ? Array.from(Studio.controlWeb.solicitudes || []) : []
    visible: conBoton || pedidos.length > 0
    Layout.fillWidth: true
    spacing: 8

    Connections {
        target: raiz.conBoton ? Studio.control : null
        function onPaginaEmparejada(r) {
            if (r.pagina !== "puerta") return
            if (r.error) Studio.notify(r.error, "error")
            else Studio.mostrarQr(r.url, qsTr("La puerta"), qsTr("Escanealo con el teléfono de quien recibe y aprobalo acá."), "verde")
        }
    }
    GlassButton { visible: raiz.conBoton; implicitHeight: 42; text: qsTr("Sumar un teléfono en la puerta"); onClicked: Studio.control.emparejarPaginaUi("puerta", qsTr("La puerta"), false) }
    Repeater {
        model: raiz.conBoton ? [] : raiz.pedidos // en «Miembros» están las dos piezas: que no salga dos veces
        delegate: Rectangle {
            id: pide
            required property var modelData
            readonly property color letra: Theme.sobre(Theme.destacado)
            Layout.fillWidth: true
            implicitHeight: dice.implicitHeight + 24
            radius: Theme.redondeo(14)
            color: Theme.destacado
            ColumnLayout {
                id: dice
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                spacing: 8
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                       text: qsTr("«%1» quiere marcar en la puerta. Va a ver la lista, y va a poder marcar quién llegó, quién se fue, los poderes y quién debe. El código para votar lo ve solo de quien está recibiendo.").arg(pide.modelData.nombre || "?")
                       color: pide.letra; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                RowLayout {
                    spacing: 8
                    GlassButton { implicitHeight: 42; active: true; activeColor: Theme.bg; text: qsTr("Aprobar"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, true, "oficio") }
                    GlassButton { implicitHeight: 42; active: true; activeColor: Theme.bg; text: qsTr("No lo conozco"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, false, "") }
                }
            }
        }
    }
}

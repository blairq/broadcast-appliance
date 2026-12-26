// Un celular leyó el código y quiere llevar el marcador: se acepta o no, acá mismo.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var pedidos: Studio.controlWeb ? Array.from(Studio.controlWeb.solicitudes || []).filter(s => s.perfil === "oficio") : []
    visible: pedidos.length > 0
    spacing: 8
    Repeater {
        model: raiz.pedidos
        delegate: Rectangle {
            id: uno
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: dentro.implicitHeight + 24
            radius: Theme.redondeo(14)
            color: Theme.panel
            border { width: 2; color: Theme.destacado }
            ColumnLayout {
                id: dentro
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                spacing: 10
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTr("«%1» quiere llevar el marcador").arg(uno.modelData.nombre || qsTr("Un celular"))
                    color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                }
                Text {
                    // Qué va a poder hacer: lo dice la propia planilla (permisos.json).
                    visible: text !== ""
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: uno.modelData.dice || ""
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    GlassButton { Layout.fillWidth: true; implicitHeight: 40; text: qsTr("No"); onClicked: Studio.controlWeb.aprobarUi(uno.modelData.id, false, "") }
                    GlassButton { Layout.fillWidth: true; implicitHeight: 40; active: true; activeColor: Theme.destacado; text: qsTr("Aceptar"); onClicked: Studio.controlWeb.aprobarUi(uno.modelData.id, true, "oficio") }
                }
            }
        }
    }
}

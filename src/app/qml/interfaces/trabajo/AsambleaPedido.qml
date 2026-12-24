// Lo que pidió el asistente o un teléfono de la puerta y decide una persona: se hace con «Hacelo».
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: raiz
    readonly property var pedido: ((Studio.oficio.vista || {}).privado || {}).pedido || null
    visible: !!pedido
    Layout.fillWidth: true
    implicitHeight: pide.implicitHeight + 24; radius: Theme.redondeo(14); color: Theme.destacado
    function responder(si) { const e = Studio.oficio.hacer("pedido", { si: si }); if (e !== "") Studio.notify(e, "error") }
    ColumnLayout {
        id: pide
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
        spacing: 8
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: raiz.pedido ? raiz.pedido.texto : ""; color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
        RowLayout {
            spacing: 8
            GlassButton { implicitHeight: 42; active: true; activeColor: Theme.bg; text: qsTr("Hacelo"); onClicked: raiz.responder(true) }
            GlassButton { implicitHeight: 42; active: true; activeColor: Theme.bg; text: qsTr("No"); onClicked: raiz.responder(false) }
        }
    }
}

// El orden del día: qué se trató, qué se trata ahora y qué falta.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var o: Studio.ordenDelDia
    dato: o.puntos.length > 0 ? qsTr("%1 de %2").arg(o.puntos.filter(p => p.estado !== "pendiente").length).arg(o.puntos.length) : ""

    Vacio { visible: raiz.o.puntos.length === 0; texto: qsTr("Todavía no hay temas. Pegalos en «Preparar» o pedíselos al asistente.") }
    // Sin temas la lista no está: esto ocupa su lugar y el título queda arriba.
    Item { visible: raiz.o.puntos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: count > 0
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.o.puntos
        readonly property int actual: raiz.o.puntos.findIndex(p => p.estado === "en_tratamiento")
        onActualChanged: if (actual >= 0) positionViewAtIndex(actual, ListView.Contain)
        delegate: Rectangle {
            id: punto
            required property var modelData
            readonly property bool ahora: modelData.estado === "en_tratamiento"
            readonly property bool pendiente: modelData.estado === "pendiente"
            readonly property color letra: ahora ? Theme.sobre(Theme.destacado) : Theme.text
            width: ListView.view.width
            height: Math.max(52, textos.implicitHeight + 18)
            radius: Theme.redondeo(12)
            color: ahora ? Theme.destacado : Theme.panel
            border { width: ahora ? 0 : 1; color: Theme.glassBorder }
            RowLayout {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
                spacing: 10
                Text { text: punto.modelData.n; color: punto.letra; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
                ColumnLayout {
                    id: textos
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                        text: punto.modelData.titulo; textFormat: Text.PlainText
                        color: punto.letra; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                    }
                    Text { visible: !punto.pendiente; text: punto.ahora ? qsTr("Ahora") : qsTr("Tratado")
                           color: punto.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 13 } }
                }
            }
        }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.o.puntos.some(p => p.estado === "pendiente")
        text: raiz.o.puntos.some(p => p.estado === "en_tratamiento") ? qsTr("Pasar al siguiente") : qsTr("Empezar con el primero")
        onClicked: raiz.o.siguienteUi()
    }
}

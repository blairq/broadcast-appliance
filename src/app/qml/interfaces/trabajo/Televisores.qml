// Las pantallas del lugar: qué muestra cada una, mandarle una escena y apagarla.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var p: Studio.pantallas
    dato: p.pantallas.length > 0 ? qsTr("%1 de %2 mostrando").arg(p.mostrando).arg(p.pantallas.length) : ""

    Vacio {
        visible: raiz.p.pantallas.length === 0
        texto: raiz.p.buscando ? qsTr("Buscando los televisores de la red…")
                               : qsTr("Todavía no hay televisores. Prendelos en la misma red que esta computadora y buscalos.")
        accion: raiz.p.buscando ? "" : qsTr("Buscar televisores")
        onPedido: raiz.p.buscar()
    }
    GridView {
        id: grilla
        readonly property int columnas: Math.max(1, Math.floor(width / 230))
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / columnas); cellHeight: Math.round(cellWidth * 0.56) + 96
        model: raiz.p.pantallas
        delegate: Item {
            id: tele
            required property var modelData
            readonly property bool prendida: modelData.estado === "mostrando"
            width: GridView.view.cellWidth; height: GridView.view.cellHeight
            ColumnLayout {
                anchors { fill: parent; rightMargin: 14; bottomMargin: 14 }
                spacing: 8
                Rectangle { // el televisor
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: Theme.redondeo(10)
                    color: Theme.cajaDeVideo
                    border { width: tele.prendida ? 3 : 0; color: Theme.destacado }
                    Text {
                        anchors { fill: parent; margins: 14 }
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                        text: tele.prendida ? tele.modelData.que : tele.modelData.error || qsTr("Sin nada")
                        color: Qt.alpha(Theme.textoEnVideo, tele.prendida ? 1 : 0.6)
                        font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold }
                    }
                }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: tele.modelData.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                RowLayout {
                    Layout.fillWidth: true
                    GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("Cambiar"); onClicked: menu.popup() }
                    GlassButton { visible: tele.prendida; compact: true; text: qsTr("Apagar"); onClicked: raiz.p.parar(tele.modelData.id) }
                }
                Menu {
                    id: menu
                    ItemsDeMenu {
                        menu: menu
                        model: Studio.escenas.nombres
                        delegate: MenuItem {
                            required property string modelData
                            text: modelData
                            onTriggered: raiz.p.mostrar(tele.modelData.id, "escena", { escena: modelData })
                        }
                    }
                }
            }
        }
    }
}

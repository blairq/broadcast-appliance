// La votación en grande: la pregunta y una barra por opción. Se abre en «Preparar» (o con el
// asistente) y se cierra desde el botón principal.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: raiz
    readonly property var v: Studio.publico.votacion || ({})
    /// Una secreta abierta no trae cuentas: se muestran las opciones sin números.
    readonly property bool sinCuentas: (v.resultado || []).length === 0
    readonly property var opciones: sinCuentas ? Array.from(v.opciones || []).map(o => ({ opcion: o, votos: 0 })) : v.resultado
    readonly property int total: Math.max(1, opciones.reduce((n, o) => n + o.votos, 0))
    readonly property var colores: [Theme.destacado, Theme.accent, Theme.textDim, Theme.ok, Theme.amber]
    radius: Theme.redondeo(18)
    color: Theme.panel
    border.color: Theme.glassBorder
    Suscripcion { objetivo: Studio.publico; activa: raiz.visible }
    ColumnLayout {
        anchors { fill: parent; margins: 26 }
        spacing: 14
        Text {
            Layout.fillWidth: true
            text: (raiz.v.modo === "formal" ? qsTr("Votación") : qsTr("Encuesta")) + ", " + (raiz.v.abierta ? qsTr("abierta") : qsTr("cerrada"))
            color: Theme.textDim; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
        }
        Text {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
            text: raiz.v.pregunta || ""
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 28; weight: Font.Bold }
        }
        Item { Layout.fillHeight: true }
        Repeater {
            model: raiz.opciones
            delegate: ColumnLayout {
                id: opcion
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: opcion.modelData.opcion; textFormat: Text.PlainText
                           color: Theme.text; font { family: Theme.font; pixelSize: 19; weight: Font.DemiBold } }
                    Text { visible: !raiz.sinCuentas; text: opcion.modelData.votos; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 28; weight: Font.Bold } }
                }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 24; radius: Theme.redondeo(8)
                    color: Theme.velo(0.08)
                    Rectangle {
                        width: parent.width * opcion.modelData.votos / raiz.total; height: parent.height; radius: Theme.redondeo(8)
                        color: raiz.colores[opcion.index % raiz.colores.length]
                        Behavior on width { NumberAnimation { duration: 250 } }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
        Text {
            Layout.fillWidth: true
            text: raiz.v.podian > 0 ? qsTr("Votaron %1 de %2, faltan %3").arg(raiz.v.votaron).arg(raiz.v.podian).arg(raiz.v.podian - raiz.v.votaron)
                                    : qsTr("Votaron %1").arg(raiz.v.votaron || 0)
            color: Theme.text; font { family: Theme.font; pixelSize: 16 }
        }
    }
}

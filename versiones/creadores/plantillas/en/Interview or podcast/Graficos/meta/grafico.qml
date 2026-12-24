// La meta de la noche: cuánto van y a cuánto hay que llegar.
// Los valores los pone el programa solo cuando se cambia la meta en la pauta.
import QtQuick

Item {
    id: raiz
    width: 518
    height: 100

    property string titulo: "Goal of the night"
    property string van: "0"
    property string objetivo: "100"
    property color acento: "#ff4d8d"
    property color fondo: "#101218"
    property color tinta: "#ffffff"
    property real redondeo: 14

    readonly property real parte: Math.max(0, Math.min(1, (parseFloat(van) || 0) / Math.max(1, parseFloat(objetivo) || 1)))

    Rectangle {
        anchors.fill: parent
        radius: raiz.redondeo
        color: raiz.fondo
        opacity: 0.9
    }
    Text {
        x: 20
        y: 12
        width: raiz.width - cuenta.implicitWidth - 56
        text: raiz.titulo
        color: raiz.tinta
        elide: Text.ElideRight
        font { family: "Rubik"; pixelSize: 28; weight: Font.DemiBold }
        renderType: Text.QtRendering
    }
    Text {
        id: cuenta
        anchors { right: parent.right; rightMargin: 20 }
        y: 12
        text: raiz.van + " / " + raiz.objetivo
        color: raiz.tinta
        font { family: "Rubik"; pixelSize: 28; weight: Font.Bold }
        renderType: Text.QtRendering
    }
    Rectangle {
        id: riel
        x: 20
        y: 62
        width: raiz.width - 40
        height: 18
        radius: Math.min(9, raiz.redondeo)
        color: Qt.rgba(raiz.tinta.r, raiz.tinta.g, raiz.tinta.b, 0.18)
        Rectangle {
            width: raiz.parte > 0 ? Math.max(height, riel.width * raiz.parte) : 0
            height: riel.height
            radius: riel.radius
            color: raiz.acento
        }
    }
}

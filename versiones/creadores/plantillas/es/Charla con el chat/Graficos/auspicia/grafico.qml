// La marca que auspicia, mientras se habla de ella. El nombre es el del tema.
import QtQuick

Item {
    id: raiz
    width: 480
    height: 110

    property string marca: "La marca"
    property color acento: "#ff4d8d"
    property color fondo: "#101218"
    property color tinta: "#ffffff"
    property real redondeo: 14

    Rectangle {
        anchors.fill: parent
        radius: raiz.redondeo
        color: raiz.fondo
        opacity: 0.92
    }
    Rectangle {
        x: 18
        y: 20
        width: 8
        height: raiz.height - 40
        radius: Math.min(4, raiz.redondeo)
        color: raiz.acento
    }
    Text {
        x: 44
        y: 14
        text: "Auspicia"
        color: raiz.tinta
        opacity: 0.85
        font { family: "Rubik"; pixelSize: 24; weight: Font.DemiBold }
        renderType: Text.QtRendering
    }
    Text {
        x: 44
        y: 46
        width: raiz.width - 64
        height: 50
        verticalAlignment: Text.AlignVCenter
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 22
        elide: Text.ElideRight
        text: raiz.marca
        color: raiz.tinta
        font { family: "Rubik"; pixelSize: 38; weight: Font.Bold }
        renderType: Text.QtRendering
    }
}

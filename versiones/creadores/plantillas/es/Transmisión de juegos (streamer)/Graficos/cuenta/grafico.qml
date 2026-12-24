// Lo que falta para empezar. El programa cambia el valor cada segundo.
import QtQuick

Item {
    id: raiz
    width: 576
    height: 216

    property string falta: "5:00"
    property color acento: "#ff4d8d"
    property color fondo: "#101218"
    property color tinta: "#ffffff"
    property real redondeo: 14

    Rectangle {
        anchors.fill: parent
        radius: raiz.redondeo * 2
        color: raiz.fondo
        opacity: 0.9
    }
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 40; rightMargin: 40; bottomMargin: 22 }
        height: 10
        radius: Math.min(5, raiz.redondeo)
        color: raiz.acento
    }
    Text {
        anchors { fill: parent; leftMargin: 30; rightMargin: 30; bottomMargin: 26 }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        fontSizeMode: Text.Fit
        text: raiz.falta !== "" ? raiz.falta : "¡Ahora!"
        color: raiz.tinta
        font { family: "Rubik"; pixelSize: 136; weight: Font.Bold; features: { "tnum": 1 } }
        renderType: Text.QtRendering
    }
}

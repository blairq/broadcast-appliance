// La letra para quien canta: lo de ahora arriba y lo que viene entero abajo, con la hora. Va en un monitor
// que mira el coro o la banda, nunca en la sala ni en la transmisión. Lo llena el cancionero.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string texto: "Lo que se canta ahora"
    property string sigue: "Lo que viene"
    property string titulo: ""
    property string hora: ""
    property color fondo: "#000000"
    property color letra: "#ffffff"
    property color acento: "#d9ad4f"
    property int tamano: 84
    property string tipografia: "sans"

    property var anteriores: null
    property bool sinEntrada: false

    readonly property string familia: tipografia === "serif" ? "Linux Libertine G" : "Rubik"

    // Sin fundidos: quien canta necesita la letra en el momento.
    Rectangle { anchors.fill: parent; color: raiz.fondo }
    Text {
        x: 80; y: 50
        width: parent.width - 160 - reloj.width - 40
        elide: Text.ElideRight
        text: raiz.titulo
        color: raiz.acento
        font { family: "Rubik"; pixelSize: 48; weight: Font.Medium }
        renderType: Text.QtRendering
    }
    Text {
        id: reloj
        anchors { right: parent.right; rightMargin: 80 }
        y: 50
        text: raiz.hora
        color: raiz.letra
        font { family: "Rubik"; pixelSize: 48; weight: Font.Medium; features: { "tnum": 1 } }
        renderType: Text.QtRendering
    }
    Text {
        x: 80; y: 150
        width: parent.width - 160; height: 500
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
        fontSizeMode: Text.Fit; minimumPixelSize: 40
        text: raiz.texto
        color: raiz.letra
        font { family: raiz.familia; pixelSize: Math.max(60, raiz.tamano * 1.15); weight: Font.Medium }
        renderType: Text.QtRendering
    }
    Rectangle { x: 80; y: 680; width: parent.width - 160; height: 3; color: raiz.acento; visible: raiz.sigue !== "" }
    Text {
        x: 80; y: 710
        width: parent.width - 160; height: 320
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
        fontSizeMode: Text.Fit; minimumPixelSize: 34
        text: raiz.sigue
        color: raiz.letra
        opacity: 0.75
        font { family: raiz.familia; pixelSize: Math.max(48, raiz.tamano * 0.8) }
        renderType: Text.QtRendering
    }
}

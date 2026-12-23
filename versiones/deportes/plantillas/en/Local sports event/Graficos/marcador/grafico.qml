// El marcador de OurMatch, arriba a la izquierda: los dos equipos con su color, los tantos y el tiempo con su
// reloj. Cambia sin volver a entrar: un gol no tapa el juego.
import QtQuick

Item {
    id: raiz
    width: 820
    height: 120

    // --- Parámetros -----------------------------------------------------------
    property string local: "‹HOM›"
    property string visitante: "‹AWY›"
    property color colorLocal: "#2563eb"
    property color colorVisitante: "#e8eef4"
    property int golesLocal: 0
    property int golesVisitante: 0
    property string tiempo: "1T"
    property color acento: "#2563eb"
    property int salidaEn: 0

    readonly property color panel: "#0a1a3a"
    readonly property color acento2: "#facc15"
    readonly property string familiaTitulo: "Rubik"

    component Equipo: Rectangle {
        id: eq
        property string nombre
        property color tono
        property bool derecha: false
        width: 260; height: 78; color: raiz.panel
        Rectangle { x: eq.derecha ? parent.width - 14 : 0; width: 14; height: parent.height; color: eq.tono; border { width: 1; color: "#66ffffff" } }
        Text { anchors { fill: parent; leftMargin: 22; rightMargin: 22 } horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
               text: eq.nombre; color: "#ffffff"; fontSizeMode: Text.Fit; minimumPixelSize: 18
               font { family: raiz.familiaTitulo; pixelSize: 42; weight: Font.Black; capitalization: Font.AllUppercase } renderType: Text.QtRendering }
    }
    Item {
        id: contenido
        width: raiz.width; height: raiz.height
        Row {
            y: 4
            Equipo { nombre: raiz.local; tono: raiz.colorLocal }
            Rectangle { width: 180; height: 78; color: raiz.acento2
                        Text { anchors.centerIn: parent; text: raiz.golesLocal + " - " + raiz.golesVisitante; color: "#111111"; font { family: raiz.familiaTitulo; pixelSize: 50; weight: Font.Black } renderType: Text.QtRendering } }
            Equipo { nombre: raiz.visitante; tono: raiz.colorVisitante; derecha: true }
        }
        Rectangle { visible: raiz.tiempo !== ""; x: 260; y: 82; width: 180; height: 32; color: raiz.panel
                    Text { anchors.centerIn: parent; text: raiz.tiempo; color: "#ffffff"; font { family: raiz.familiaTitulo; pixelSize: 21; weight: Font.Bold } renderType: Text.QtRendering } }
    }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}

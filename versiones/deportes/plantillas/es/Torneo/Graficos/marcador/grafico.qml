// El marcador de OurMatch, arriba a la izquierda: los dos equipos con su color, los tantos y el tiempo con su
// reloj. Cambia sin volver a entrar: un gol no tapa el juego.
import QtQuick

Item {
    id: raiz
    width: 820
    height: 120

    // --- Parámetros -----------------------------------------------------------
    property string local: "‹LOC›"
    property string visitante: "‹VIS›"
    property color colorLocal: "#2563eb"
    property color colorVisitante: "#e8eef4"
    property int golesLocal: 0
    property int golesVisitante: 0
    property string tiempo: "1T"
    property color acento: "#2563eb"
    property color panel: "#0a1a3a"
    property color texto: "#ffffff"
    property color acento2: "#facc15"
    property color sobreAcento2: "#111111"
    property int salidaEn: 0

    readonly property string familiaTitulo: "Rubik"

    component Equipo: Rectangle {
        id: eq
        property string nombre
        property color tono
        property bool derecha: false
        width: 260; height: 78; color: raiz.panel
        Rectangle { x: eq.derecha ? parent.width - 14 : 0; width: 14; height: parent.height; color: eq.tono; border { width: 1; color: "#66ffffff" } }
        Text { anchors { fill: parent; leftMargin: 22; rightMargin: 22 } horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
               text: eq.nombre; color: raiz.texto; fontSizeMode: Text.Fit; minimumPixelSize: 18
               font { family: raiz.familiaTitulo; pixelSize: 42; weight: Font.Black; capitalization: Font.AllUppercase } renderType: Text.QtRendering }
    }
    Item {
        id: contenido
        width: raiz.width; height: raiz.height
        Row {
            y: 4
            Equipo { nombre: raiz.local; tono: raiz.colorLocal }
            Rectangle { width: 180; height: 78; color: raiz.acento2
                        Text { anchors.centerIn: parent; text: raiz.golesLocal + " - " + raiz.golesVisitante; color: raiz.sobreAcento2; font { family: raiz.familiaTitulo; pixelSize: 50; weight: Font.Black } renderType: Text.QtRendering } }
            Equipo { nombre: raiz.visitante; tono: raiz.colorVisitante; derecha: true }
        }
        Rectangle { visible: raiz.tiempo !== ""; x: 350 - width / 2; y: 82; width: Math.max(180, reloj.implicitWidth + 28); height: 32; color: raiz.panel
                    Text { id: reloj; anchors.centerIn: parent; text: raiz.tiempo; color: raiz.texto; font { family: raiz.familiaTitulo; pixelSize: 21; weight: Font.Bold } renderType: Text.QtRendering } }
    }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}

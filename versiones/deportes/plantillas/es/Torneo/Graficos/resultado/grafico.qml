// El resultado en grande, para el entretiempo y el final: qué momento es, los dos equipos, los tantos, los
// penales si los hubo y quién hizo cada gol.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string titulo: "Final del partido"
    property string local: "‹Local›"
    property string visitante: "‹Visitante›"
    property color colorLocal: "#2563eb"
    property color colorVisitante: "#e8eef4"
    property int golesLocal: 0
    property int golesVisitante: 0
    property string penales: ""
    property string autoresLocal: ""
    property string autoresVisitante: ""
    property string bajada: ""
    property color acento: "#2563eb"
    property color panel: "#0a1a3a"
    property color texto: "#ffffff"
    property color texto2: "#dbeafe"
    property color acento2: "#facc15"
    property int salidaEn: 0

    readonly property string familia: "Liberation Sans Narrow"
    readonly property string familiaTitulo: "Rubik"

    component Letra: Text { color: raiz.texto; horizontalAlignment: Text.AlignHCenter; renderType: Text.QtRendering }
    component Lado: Item {
        id: l
        property string nombre
        property color tono
        property string autores
        width: 620; height: 620
        Rectangle { width: parent.width; height: 24; color: l.tono; border { width: 1; color: "#66ffffff" } }
        Letra { y: 60; width: parent.width; height: 190; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; fontSizeMode: Text.Fit; minimumPixelSize: 34; text: l.nombre; font { family: raiz.familiaTitulo; pixelSize: 80; weight: Font.Black } }
        Letra { y: 280; width: parent.width; wrapMode: Text.WordWrap; maximumLineCount: 5; elide: Text.ElideRight; text: l.autores; color: raiz.texto2; font { family: raiz.familia; pixelSize: 40 } }
    }
    Item {
        id: contenido
        width: raiz.width; height: raiz.height
        opacity: 0
        Rectangle { anchors.fill: parent; color: raiz.panel; opacity: 0.96 }
        Letra { y: 90; width: parent.width; text: raiz.titulo; color: raiz.acento2; font { family: raiz.familiaTitulo; pixelSize: 60; weight: Font.Black } }
        Lado { x: 80; y: 260; nombre: raiz.local; tono: raiz.colorLocal; autores: raiz.autoresLocal }
        Lado { x: 1220; y: 260; nombre: raiz.visitante; tono: raiz.colorVisitante; autores: raiz.autoresVisitante }
        Letra { x: 700; y: 300; width: 520; text: raiz.golesLocal + " - " + raiz.golesVisitante; font { family: raiz.familiaTitulo; pixelSize: 190; weight: Font.Black } }
        Letra { x: 700; y: 540; width: 520; text: raiz.penales; color: raiz.acento2; font { family: raiz.familia; pixelSize: 46; weight: Font.Bold } }
        Letra { y: 940; width: parent.width; text: raiz.bajada; color: raiz.texto2; font { family: raiz.familia; pixelSize: 42 } }
    }
    NumberAnimation { target: contenido; property: "opacity"; running: true; from: 0; to: 1; duration: 350 }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}

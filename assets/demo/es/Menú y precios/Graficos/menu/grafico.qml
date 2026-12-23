// «Menú» (Pizarra de café): un título y renglones de dos columnas (un menú con sus precios,
// una tabla de posiciones). Generado por tools/generar/plantillas.py para «Menú y precios» (molde:
// tools/generar/graficos-plantilla/lista.qml). Cada renglón va en una línea: «texto | valor».
import QtQuick

Item {
    id: raiz
    width: 1600
    height: 900

    // --- Parámetros -----------------------------------------------------------
    property string titulo: "Menú"
    property string renglones: "‹Producto 1› | $ ‹precio›\n‹Producto 2› | $ ‹precio›\n‹Producto 3› | $ ‹precio›\n‹Producto 4› | $ ‹precio›\n‹Producto 5› | $ ‹precio›\n‹Producto 6› | $ ‹precio›"
    property string bajada: "‹Horario›"
    property color acento: "#e09a45"
    property int salidaEn: 0

    // --- Estilo de la plantilla -------------------------------------------------
    readonly property string forma: "barra"
    readonly property color panel: "#2d1b11"
    readonly property color acento2: "#ffd9a0"
    readonly property color texto: "#ffffff"
    readonly property color texto2: "#f6ecdf"
    readonly property string familia: "Rubik"
    readonly property string familiaTitulo: "Rubik"
    readonly property var filas: renglones.split("\n").filter(f => f.trim() !== "").slice(0, 8)

    Item {
        id: contenido
        width: raiz.width
        height: raiz.height
        opacity: 0
        Rectangle {
            anchors.fill: parent
            radius: raiz.forma === "pildora" ? 40 : 12
            color: raiz.panel
            opacity: 0.95
        }
        Rectangle { x: 80; y: 160; width: 160; height: 8; color: raiz.acento }
        Text {
            x: 80; y: 48
            width: parent.width - 160
            text: raiz.titulo
            color: raiz.texto
            elide: Text.ElideRight
            font { family: raiz.familiaTitulo; pixelSize: 76; weight: Font.Bold }
            renderType: Text.QtRendering
        }
        Column {
            x: 80; y: 200
            width: parent.width - 160
            Repeater {
                model: raiz.filas
                delegate: Item {
                    id: fila
                    required property string modelData
                    required property int index
                    readonly property var partes: modelData.split("|")
                    width: parent.width
                    height: 600 / Math.max(5, raiz.filas.length)
                    Rectangle { visible: fila.index > 0; width: parent.width; height: 1; color: raiz.texto2; opacity: 0.3 }
                    Text {
                        anchors { left: parent.left; right: valor.left; rightMargin: 30; verticalCenter: parent.verticalCenter }
                        text: fila.partes[0].trim()
                        color: raiz.texto
                        elide: Text.ElideRight
                        font { family: raiz.familia; pixelSize: 46 }
                        renderType: Text.QtRendering
                    }
                    Text {
                        id: valor
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        text: (fila.partes[1] || "").trim()
                        color: raiz.acento2
                        font { family: raiz.familia; pixelSize: 46; weight: Font.Bold }
                        renderType: Text.QtRendering
                    }
                }
            }
        }
        Text {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 80; rightMargin: 80; bottomMargin: 26 }
            text: raiz.bajada
            color: raiz.texto2
            elide: Text.ElideRight
            font { family: raiz.familia; pixelSize: 32 }
            renderType: Text.QtRendering
        }
    }

    ParallelAnimation {
        running: true
        NumberAnimation { target: contenido; property: "opacity"; from: 0; to: 1; duration: 600 }
        NumberAnimation { target: contenido; property: "y"; from: 40; to: 0; duration: 600; easing.type: Easing.OutCubic }
    }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}

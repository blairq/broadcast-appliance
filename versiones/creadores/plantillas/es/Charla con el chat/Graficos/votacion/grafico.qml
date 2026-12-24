// La votación o el sorteo del chat, tal como va: la pregunta, cuánto lleva cada opción y quién ganó.
// Todo lo pone el programa solo en cada cambio; sin nada abierto no se ve.
import QtQuick

Item {
    id: raiz
    width: 518
    height: 320

    /// Lo que se muestra, en JSON (oficio/ProgramaChat.hpp, `vista`). Vacío no se ve nada: un ejemplo podría salir al aire.
    property string datos: ""
    property color acento: "#ff4d8d"
    property color fondo: "#101218"
    property color tinta: "#ffffff"
    property real redondeo: 14

    readonly property var v: {
        try { return JSON.parse(datos) } catch (e) { return {} }
    }
    readonly property bool hay: !!v.tipo
    readonly property bool sorteo: v.tipo === "sorteo"
    readonly property bool abierto: v.estado === "abierto"
    readonly property var opciones: v.opciones || []
    readonly property var plataformas: ({ youtube: "YouTube", twitch: "Twitch", facebook: "Facebook" })
    /// Cuánto falta para que cierre, "" si no tiene hora. Lo manda el programa de a cinco segundos.
    readonly property string falta: abierto && v.faltan >= 0 ? Math.floor(v.faltan / 60) + ":" + String(v.faltan % 60).padStart(2, "0") : ""
    /// Entran siempre todas, aunque sean seis y la pregunta lleve dos renglones.
    readonly property real alto: Math.min(42, (height - 32 - pregunta.height - pie.height - cuerpo.spacing * (opciones.length + 1)) / Math.max(1, opciones.length))

    visible: hay

    Rectangle {
        width: parent.width
        height: Math.min(raiz.height, cuerpo.implicitHeight + 32)
        radius: raiz.redondeo
        color: raiz.fondo
        opacity: 0.92
    }
    Column {
        id: cuerpo
        x: 20; y: 16
        width: raiz.width - 40
        spacing: 6
        Text {
            id: pregunta
            width: parent.width
            text: raiz.v.titulo || ""
            textFormat: Text.PlainText
            color: raiz.tinta
            wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            lineHeight: 0.95
            font { family: "Rubik"; pixelSize: 26; weight: Font.Bold }
            renderType: Text.QtRendering
        }
        Repeater {
            model: raiz.opciones
            delegate: Item {
                id: opcion
                required property var modelData
                required property int index
                readonly property bool fuerte: modelData.gana && !raiz.abierto
                width: cuerpo.width
                height: raiz.alto
                Rectangle { anchors.fill: parent; radius: raiz.redondeo * 0.6; color: raiz.tinta; opacity: 0.12 }
                Rectangle {
                    width: Math.max(opcion.modelData.parte > 0 ? 8 : 0, parent.width * opcion.modelData.parte / 100)
                    height: parent.height
                    radius: Math.min(width / 2, raiz.redondeo * 0.6)
                    color: raiz.acento
                    opacity: raiz.abierto || opcion.modelData.gana ? 0.55 : 0.22
                }
                Rectangle {
                    anchors.fill: parent
                    visible: opcion.fuerte
                    radius: raiz.redondeo * 0.6
                    color: "transparent"
                    border { width: 3; color: raiz.acento }
                }
                Text {
                    id: numero
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: opcion.index + 1
                    color: raiz.tinta
                    font { family: "Rubik"; pixelSize: 22; weight: Font.Bold }
                    renderType: Text.QtRendering
                }
                Text {
                    x: 40
                    width: parent.width - x - parte.implicitWidth - 24
                    anchors.verticalCenter: parent.verticalCenter
                    text: opcion.modelData.titulo
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: raiz.tinta
                    font { family: "Rubik"; pixelSize: 22; weight: opcion.fuerte ? Font.Bold : Font.Medium }
                    renderType: Text.QtRendering
                }
                Text {
                    id: parte
                    anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                    text: opcion.modelData.parte + "%"
                    color: raiz.tinta
                    font { family: "Rubik"; pixelSize: 22; weight: Font.Bold }
                    renderType: Text.QtRendering
                }
            }
        }
        Text {
            width: parent.width
            visible: raiz.sorteo
            text: raiz.v.ganador ? raiz.v.ganador : raiz.v.palabra || ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            // Un apodo largo se achica antes de cortarse.
            height: 56
            verticalAlignment: Text.AlignVCenter
            fontSizeMode: Text.Fit; minimumPixelSize: 22
            color: raiz.tinta
            font { family: "Rubik"; pixelSize: 46; weight: Font.Bold }
            renderType: Text.QtRendering
        }
        Rectangle { visible: raiz.sorteo; width: parent.width; height: 6; radius: 3; color: raiz.acento }
        Text {
            id: pie
            width: parent.width - queda.width - 10
            text: raiz.sorteo ? (raiz.v.ganador ? "¡Ganaste en %1! Escribí en el chat".arg(raiz.plataformas[raiz.v.fuente] || raiz.v.fuente || "") : raiz.abierto ? "Escribilo en el chat para participar" : "Ya no se puede anotar nadie")
                              : raiz.abierto ? "Votá escribiendo el número en el chat" : (raiz.v.empate ? "Empate · " : "") + "Votos: %1".arg(raiz.v.total)
            elide: Text.ElideRight
            color: raiz.tinta
            opacity: 0.85
            font { family: "Rubik"; pixelSize: 19 }
            renderType: Text.QtRendering
            Text {
                id: queda
                x: cuerpo.width - width
                anchors.baseline: parent.baseline
                text: raiz.falta
                color: raiz.tinta
                font { family: "Rubik"; pixelSize: 22; weight: Font.Bold }
                renderType: Text.QtRendering
            }
        }
    }
}

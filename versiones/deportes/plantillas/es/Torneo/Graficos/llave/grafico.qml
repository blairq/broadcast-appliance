// La llave del torneo, a pantalla completa: una columna por ronda y el campeón al final. Los datos son los
// del torneo del programa, en un texto JSON: {titulo, rondas: [{nombre, partidos: [{local, visitante,
// colorLocal, colorVisitante, tantosLocal, tantosVisitante, penales, ganador, hora, estado, id, sigue}]}], campeon}.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string titulo: "‹Torneo›"
    property string datos: ""
    property color acento: "#2563eb"
    property int salidaEn: 0

    readonly property color panel: "#0a1a3a"
    readonly property color acento2: "#facc15"
    readonly property color texto: "#ffffff"
    readonly property color texto2: "#dbeafe"
    readonly property string familia: "Liberation Sans Narrow"
    readonly property string familiaTitulo: "Rubik"
    readonly property var d: { try { return JSON.parse(datos) } catch (e) { return ({ rondas: [], campeon: "" }) } }
    readonly property var rondas: d.rondas || []
    readonly property int columnas: Math.max(2, rondas.length + 1)
    readonly property int filas: rondas.length > 0 ? Math.max(1, rondas[0].partidos.length) : 1

    Item {
        id: contenido
        width: raiz.width; height: raiz.height
        opacity: 0
        Rectangle { anchors.fill: parent; color: raiz.panel; opacity: 0.96 }
        Rectangle { x: 90; y: 150; width: 160; height: 8; color: raiz.acento }
        Text { x: 90; y: 44; width: 1740; elide: Text.ElideRight; text: raiz.titulo; color: raiz.texto; font { family: raiz.familiaTitulo; pixelSize: 72; weight: Font.Black } renderType: Text.QtRendering }
        Item {
            id: arbol
            x: 90; y: 190; width: 1740; height: 830
            readonly property real paso: width / raiz.columnas
            readonly property real caja: paso - 56
            readonly property real cabeza: 56
            readonly property real fila: (height - cabeza) / raiz.filas
            readonly property real alto: Math.min(128, fila - 14)
            readonly property int letra: Math.max(17, Math.min(34, alto * 0.27))
            function centro(r, i) { return cabeza + (height - cabeza) * (i + 0.5) / raiz.rondas[r].partidos.length }
            Repeater {
                model: raiz.rondas.length
                delegate: Item {
                    id: col
                    required property int index
                    readonly property var ronda: raiz.rondas[index]
                    Text { x: arbol.paso * col.index; width: arbol.caja; elide: Text.ElideRight; text: col.ronda.nombre; color: raiz.acento2; font { family: raiz.familia; pixelSize: 34; weight: Font.Bold } renderType: Text.QtRendering }
                    Repeater {
                        model: col.ronda.partidos.length
                        delegate: Item {
                            id: cruce
                            required property int index
                            readonly property var p: col.ronda.partidos[index]
                            readonly property real yo: arbol.centro(col.index, index)
                            readonly property bool jugado: p.estado === "final"
                            /// A dónde llega la línea: el lado que le toca en el partido que sigue, o el campeón.
                            readonly property real llega: {
                                if (col.index === raiz.rondas.length - 1) return yo
                                const sig = raiz.rondas[col.index + 1].partidos, j = p.sigue ? sig.findIndex(x => x.id === p.sigue.partido) : -1
                                return j < 0 ? yo : arbol.centro(col.index + 1, j) + (p.sigue.lado === "local" ? -1 : 1) * arbol.alto * 0.22
                            }
                            readonly property color linea: jugado ? raiz.acento2 : raiz.texto2
                            readonly property real x1: arbol.paso * col.index + arbol.caja
                            opacity: 0
                            NumberAnimation on opacity { from: 0; to: 1; duration: 350; easing.type: Easing.OutCubic }
                            Rectangle { x: cruce.x1; y: cruce.yo - 2; width: 28; height: 4; color: cruce.linea; opacity: cruce.jugado ? 1 : 0.35 }
                            Rectangle { x: cruce.x1 + 26; y: Math.min(cruce.yo, cruce.llega) - 2; width: 4; height: Math.abs(cruce.llega - cruce.yo) + 4; color: cruce.linea; opacity: cruce.jugado ? 1 : 0.35 }
                            Rectangle { x: cruce.x1 + 28; y: cruce.llega - 2; width: 28; height: 4; color: cruce.linea; opacity: cruce.jugado ? 1 : 0.35 }
                            Rectangle {
                                x: arbol.paso * col.index; y: cruce.yo - arbol.alto / 2; width: arbol.caja; height: arbol.alto
                                color: Qt.lighter(raiz.panel, 1.7)
                                border { width: cruce.p.estado === "en_juego" ? 4 : 0; color: "#ff4d4d" }
                                component Lado: Item {
                                    id: l
                                    property string quien
                                    property color tono
                                    property var goles
                                    property bool gana
                                    property var pen
                                    width: parent.width; height: arbol.alto / 2
                                    Rectangle { width: 12; height: parent.height; color: l.tono }
                                    Text { x: 26; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 120; elide: Text.ElideRight; text: l.quien
                                           color: raiz.texto; opacity: cruce.jugado && !l.gana ? 0.6 : 1; font { family: raiz.familia; pixelSize: arbol.letra; weight: l.gana ? Font.Bold : Font.Normal } renderType: Text.QtRendering }
                                    Text { anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                                           text: cruce.p.estado === "pendiente" ? "" : l.goles + (l.pen === undefined || l.pen === null ? "" : " (" + l.pen + ")")
                                           color: l.gana || !cruce.jugado ? raiz.acento2 : raiz.texto2; font { family: raiz.familiaTitulo; pixelSize: arbol.letra * 1.1; weight: Font.Black } renderType: Text.QtRendering }
                                }
                                Lado { quien: cruce.p.local || ""; tono: cruce.p.colorLocal || raiz.acento; goles: cruce.p.tantosLocal; gana: cruce.p.ganador === "local"; pen: cruce.p.penales ? cruce.p.penales.local : null }
                                Lado { y: arbol.alto / 2; quien: cruce.p.visitante || ""; tono: cruce.p.colorVisitante || raiz.acento; goles: cruce.p.tantosVisitante; gana: cruce.p.ganador === "visitante"; pen: cruce.p.penales ? cruce.p.penales.visitante : null }
                                Text { visible: cruce.p.estado === "pendiente" && !!cruce.p.hora; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                                       text: cruce.p.hora || ""; color: raiz.texto2; font { family: raiz.familia; pixelSize: arbol.letra } renderType: Text.QtRendering }
                            }
                        }
                    }
                }
            }
            Rectangle {
                visible: raiz.rondas.length > 0
                x: arbol.paso * raiz.rondas.length; y: arbol.cabeza + (arbol.height - arbol.cabeza) / 2 - 90
                width: arbol.width - x; height: 180
                color: raiz.d.campeon ? raiz.acento2 : "transparent"
                border { width: raiz.d.campeon ? 0 : 3; color: raiz.texto2 }
                Text { y: 22; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: raiz.d.rotuloCampeon || "Campeón"; color: raiz.d.campeon ? "#111111" : raiz.texto2; font { family: raiz.familia; pixelSize: 32 } renderType: Text.QtRendering }
                Text { y: 66; width: parent.width - 24; x: 12; height: 100; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; fontSizeMode: Text.Fit; minimumPixelSize: 20
                       text: raiz.d.campeon || "?"; color: raiz.d.campeon ? "#111111" : raiz.texto2; font { family: raiz.familiaTitulo; pixelSize: 46; weight: Font.Black } renderType: Text.QtRendering }
            }
        }
    }
    NumberAnimation { target: contenido; property: "opacity"; running: true; from: 0; to: 1; duration: 450 }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}

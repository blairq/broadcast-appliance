// El programa del día, a pantalla entera: lo que está pasando arriba y lo que sigue abajo.
import QtQuick

Rectangle {
    id: raiz
    readonly property var d: ({}) /*DATOS*/
    readonly property var c: d.colores
    /// La llena el programa al cambiar los datos con el gráfico puesto: no vuelve a entrar.
    property bool sinEntrada: false
    readonly property real alto: Math.min(132, 780 / Math.max(1, d.renglones.length))
    width: 1920; height: 1080
    color: c.fondo

    Text {
        x: 110; y: 84; width: 1700; elide: Text.ElideRight
        text: raiz.d.titulo; textFormat: Text.PlainText; color: raiz.c.tinta; renderType: Text.QtRendering
        font { family: "Noto Sans"; pixelSize: 68; weight: Font.Bold }
    }
    Column {
        x: 110; y: 214; spacing: 0
        Repeater {
            model: raiz.d.renglones
            delegate: Item {
                id: uno
                required property var modelData
                required property int index
                readonly property bool ahora: modelData.estado === "ahora"
                readonly property bool cancelada: modelData.estado === "cancelada"
                readonly property color tinta: ahora ? raiz.c.sobreAcento : cancelada || modelData.estado === "pausa" ? raiz.c.tenue : raiz.c.tinta
                width: 1700; height: raiz.alto
                opacity: raiz.sinEntrada ? 1 : 0
                SequentialAnimation {
                    running: !raiz.sinEntrada
                    PauseAnimation { duration: 80 + 60 * uno.index }
                    NumberAnimation { target: uno; property: "opacity"; to: 1; duration: 260; easing.type: Easing.OutQuad }
                }
                Rectangle { anchors { fill: parent; topMargin: 5; bottomMargin: 5 } radius: 18; visible: uno.ahora; color: raiz.c.acento }
                Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 2; color: raiz.c.linea
                            visible: !uno.ahora && uno.index < raiz.d.renglones.length - 1 && raiz.d.renglones[uno.index + 1].estado !== "ahora" }
                Text {
                    x: 30; width: 190; anchors.verticalCenter: parent.verticalCenter
                    text: uno.modelData.hora; color: uno.tinta; renderType: Text.QtRendering
                    font { family: "Noto Sans"; pixelSize: Math.min(44, raiz.alto * 0.42); weight: Font.DemiBold; strikeout: uno.cancelada }
                }
                Column {
                    x: 230; width: 1430; anchors.verticalCenter: parent.verticalCenter
                    Text {
                        width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: uno.modelData.titulo; color: uno.tinta; renderType: Text.QtRendering
                        font { family: "Noto Sans"; pixelSize: Math.min(44, raiz.alto * 0.4); weight: Font.DemiBold; strikeout: uno.cancelada }
                    }
                    Text {
                        visible: text !== ""; width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: uno.modelData.quien; color: uno.ahora ? raiz.c.sobreAcento : raiz.c.tenue; renderType: Text.QtRendering
                        font { family: "Noto Sans"; pixelSize: Math.min(31, raiz.alto * 0.29) }
                    }
                }
            }
        }
    }
    Text {
        x: 110; y: 1010; visible: raiz.d.faltan > 0; text: "+" + raiz.d.faltan; color: raiz.c.tenue; renderType: Text.QtRendering
        font { family: "Noto Sans"; pixelSize: 30; weight: Font.DemiBold }
    }
}

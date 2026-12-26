// El programa del día, a pantalla entera: lo que está pasando arriba y lo que sigue abajo.
import QtQuick

Rectangle {
    id: raiz
    readonly property var d: ({}) /*DATOS*/
    readonly property var c: d.colores
    /// La llena el programa al cambiar los datos con el gráfico puesto: no vuelve a entrar.
    property bool sinEntrada: false
    readonly property bool conLogos: (d.logos || []).length > 0
    readonly property real alto: Math.min(132, (conLogos ? 640 : 780) / Math.max(1, d.renglones.length))
    // La letra de la ventana, si esta computadora la tiene.
    readonly property string letra: Qt.fontFamilies().includes("Sora") ? "Sora" : "Noto Sans"
    width: 1920; height: 1080
    color: c.fondo

    Text {
        x: 110; y: raiz.d.evento ? 100 : 84; width: 1700; elide: Text.ElideRight
        text: raiz.d.titulo; textFormat: Text.PlainText; color: raiz.c.tinta; renderType: Text.QtRendering
        font { family: raiz.letra; pixelSize: 68; weight: Font.Bold }
    }
    Text {
        x: 110; y: 58; width: 1700; elide: Text.ElideRight; visible: text !== ""
        text: raiz.d.evento || ""; textFormat: Text.PlainText; color: raiz.c.tenue; renderType: Text.QtRendering
        font { family: "Noto Sans"; pixelSize: 32; weight: Font.DemiBold }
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
                        font { family: raiz.letra; pixelSize: Math.min(44, raiz.alto * 0.4); weight: Font.DemiBold; strikeout: uno.cancelada }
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
        x: 110; y: raiz.conLogos ? 868 : 1010; visible: raiz.d.faltan > 0; color: raiz.c.tenue; renderType: Text.QtRendering
        text: (raiz.d.mas || "+%1").replace("%1", raiz.d.faltan); textFormat: Text.PlainText
        font { family: "Noto Sans"; pixelSize: 30; weight: Font.DemiBold }
    }
    // Quiénes apoyan, sobre blanco: hay logos hechos para fondo claro y no se sabe cuáles.
    Row {
        x: 110; y: 926; spacing: 18; visible: raiz.conLogos
        Text {
            width: Math.min(implicitWidth, 300); height: 104; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; rightPadding: 14
            text: raiz.d.apoyo || ""; textFormat: Text.PlainText; color: raiz.c.tenue; renderType: Text.QtRendering
            font { family: "Noto Sans"; pixelSize: 28; weight: Font.DemiBold }
        }
        Repeater {
            model: raiz.d.logos || []
            delegate: Rectangle {
                id: logo
                required property string modelData
                width: Math.min(220, (1700 - 318) / raiz.d.logos.length - 18); height: 104; radius: 16; color: "#ffffff"
                Image { anchors { fill: parent; margins: 14 } source: logo.modelData; fillMode: Image.PreserveAspectFit; sourceSize { width: 400; height: 160 } }
            }
        }
    }
}

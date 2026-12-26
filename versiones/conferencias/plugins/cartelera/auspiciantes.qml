// Los auspiciantes a pantalla entera: cada logo sobre blanco y, el que no lo tiene, con su nombre.
import QtQuick

Rectangle {
    id: raiz
    readonly property var d: ({}) /*DATOS*/
    readonly property var c: d.colores
    property bool sinEntrada: false
    readonly property var todos: (d.logos || []).map(l => ({ logo: l, nombre: "" })).concat((d.nombres || []).map(n => ({ logo: "", nombre: n })))
    readonly property int columnas: todos.length <= 3 ? Math.max(1, todos.length) : todos.length === 4 ? 2 : todos.length <= 9 ? 3 : 4
    readonly property int filas: Math.max(1, Math.ceil(todos.length / columnas))
    readonly property real alto: Math.min(300, (740 - (filas - 1) * 30) / filas)
    readonly property real ancho: Math.min(560, (1700 - (columnas - 1) * 30) / columnas)
    readonly property string letra: Qt.fontFamilies().includes("Sora") ? "Sora" : "Noto Sans"
    width: 1920; height: 1080
    color: c.fondo

    Text {
        y: 84; width: 1920; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
        text: raiz.d.titulo; textFormat: Text.PlainText; color: raiz.c.tinta; renderType: Text.QtRendering
        font { family: raiz.letra; pixelSize: 60; weight: Font.Bold }
    }
    Column {
        x: (1920 - width) / 2; y: 220 + (760 - height) / 2
        spacing: 30
        opacity: raiz.sinEntrada ? 1 : 0
        NumberAnimation on opacity { running: !raiz.sinEntrada; from: 0; to: 1; duration: 420; easing.type: Easing.OutQuad }
        Repeater {
            model: raiz.filas
            delegate: Row {
                id: fila
                required property int index
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 30
                Repeater {
                    model: raiz.todos.slice(fila.index * raiz.columnas, (fila.index + 1) * raiz.columnas)
                    delegate: Rectangle {
                        id: uno
                        required property var modelData
                        width: raiz.ancho; height: raiz.alto; radius: 26
                        color: modelData.logo ? "#ffffff" : raiz.c.tarjeta
                        Image { anchors { fill: parent; margins: 34 } visible: !!uno.modelData.logo; source: uno.modelData.logo; fillMode: Image.PreserveAspectFit; sourceSize { width: 1000; height: 500 } }
                        Text {
                            anchors { fill: parent; margins: 24 }
                            text: uno.modelData.nombre; textFormat: Text.PlainText; color: raiz.c.tinta; renderType: Text.QtRendering
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                            font { family: raiz.letra; pixelSize: Math.min(52, raiz.alto * 0.24); weight: Font.DemiBold }
                        }
                    }
                }
            }
        }
    }
}

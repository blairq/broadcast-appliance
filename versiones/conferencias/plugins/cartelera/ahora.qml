// «Ahora y después»: una franja para sumar abajo de una escena que ya existe.
import QtQuick

Item {
    id: raiz
    readonly property var d: ({}) /*DATOS*/
    readonly property var c: d.colores
    property bool sinEntrada: false
    readonly property string letra: Qt.fontFamilies().includes("Sora") ? "Sora" : "Noto Sans"
    width: 1700; height: 190

    Rectangle {
        id: caja
        width: parent.width; height: parent.height; radius: 26; color: raiz.c.fondo; border { width: 2; color: raiz.c.linea }
        y: raiz.sinEntrada ? 0 : raiz.height
        NumberAnimation on y { running: !raiz.sinEntrada; from: raiz.height; to: 0; duration: 420; easing.type: Easing.OutCubic }
        Repeater {
            model: raiz.d.partes
            delegate: Item {
                id: parte
                required property var modelData
                required property int index
                x: 40 + index * 840; width: raiz.d.partes.length === 1 ? 1620 : 780; height: 190
                Rectangle { x: -30; y: 34; width: 2; height: 122; color: raiz.c.linea; visible: parte.index > 0 }
                Rectangle {
                    y: 24; width: rotulo.implicitWidth + 32; height: 42; radius: 21; color: parte.index === 0 ? raiz.c.acento : raiz.c.tarjeta
                    Text { id: rotulo; anchors.centerIn: parent; text: parte.modelData.rotulo; textFormat: Text.PlainText; renderType: Text.QtRendering
                           color: parte.index === 0 ? raiz.c.sobreAcento : raiz.c.tinta; font { family: "Noto Sans"; pixelSize: 24; weight: Font.DemiBold } }
                }
                Text { y: 72; width: parent.width; elide: Text.ElideRight; text: parte.modelData.titulo; textFormat: Text.PlainText; renderType: Text.QtRendering
                       color: raiz.c.tinta; font { family: raiz.letra; pixelSize: 38; weight: Font.DemiBold } }
                Text { y: 126; width: parent.width; elide: Text.ElideRight; text: parte.modelData.quien; textFormat: Text.PlainText; renderType: Text.QtRendering
                       color: raiz.c.tenue; font { family: "Noto Sans"; pixelSize: 27 } }
            }
        }
    }
}

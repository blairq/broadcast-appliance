// Lo que hay que mirar antes de seguir (coeficientes que faltan, quórum perdido…), o el error de recién.
import QtQuick
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    property var avisos: []
    property string error: ""
    Layout.fillWidth: true
    visible: avisos.length > 0 || error !== ""
    spacing: 6
    component Renglon: Rectangle {
        property string texto: ""
        property color tono: Theme.amber
        Layout.fillWidth: true
        implicitHeight: t.implicitHeight + 18; radius: Theme.redondeo(10)
        color: Qt.alpha(tono, 0.12); border.color: Qt.alpha(tono, 0.6)
        Text { id: t; anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
               wrapMode: Text.WordWrap; text: parent.texto; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
        Accessible.role: Accessible.AlertMessage; Accessible.name: texto
    }
    Renglon { visible: raiz.error !== ""; texto: raiz.error; tono: Theme.live }
    Repeater { model: raiz.avisos; delegate: Renglon { required property var modelData; texto: modelData.texto; tono: modelData.que === "sin_quorum" ? Theme.live : Theme.amber } }
}

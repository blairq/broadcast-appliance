// Los temas del oficio, un círculo de color cada uno: se elige tocando y se ve al instante.
import QtQuick
import QtQuick.Controls
import BA

Row {
    id: fila
    property var temas: []
    property string actual: ""
    property real lado: 34
    signal elegido(string id)
    spacing: 10
    Repeater {
        model: fila.temas
        delegate: Rectangle {
            id: muestra
            required property var modelData
            readonly property bool puesto: modelData.id === fila.actual
            width: fila.lado; height: width; radius: width / 2
            color: modelData.color.principal
            border { width: puesto || activeFocus ? 3 : 1.5; color: puesto || activeFocus ? Theme.textoEnVideo : Qt.alpha(Theme.textoEnVideo, 0.55) }
            activeFocusOnTab: true
            Accessible.role: Accessible.RadioButton
            Accessible.name: qsTr("Tema %1").arg(modelData.nombre)
            Accessible.checked: puesto
            Accessible.onPressAction: fila.elegido(modelData.id)
            Accessible.onToggleAction: fila.elegido(modelData.id)
            Keys.onReturnPressed: fila.elegido(modelData.id)
            Keys.onSpacePressed: fila.elegido(modelData.id)
            // El borde blanco no se ve sobre un fondo claro: por fuera, un aro oscuro.
            Rectangle {
                anchors { fill: parent; margins: -1.5 }
                radius: width / 2; color: "transparent"
                border { width: 1.5; color: Theme.sobreVideo(muestra.puesto ? 0.6 : 0.25) }
            }
            Rectangle {
                anchors.centerIn: parent
                width: Math.round(parent.width * 0.42); height: width; radius: width / 2
                color: muestra.modelData.color.acento
            }
            ToolTip.visible: raton.containsMouse; ToolTip.delay: 300
            ToolTip.text: modelData.nombre
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: fila.elegido(muestra.modelData.id) }
        }
    }
}

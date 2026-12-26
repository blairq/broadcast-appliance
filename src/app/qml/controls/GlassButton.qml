// Boton translucido (solo presentacion).
import QtQuick
import BA

Rectangle {
    id: btn
    property string text: ""
    property string icon: ""
    property bool active: false
    property color activeColor: Theme.accent
    property bool compact: false
    property int letra: compact ? 12 : 13
    property int aire: compact ? 20 : 28 ///< a los costados del texto
    /// El mouse esta encima (para ToolTip.visible, como en los controles de Qt).
    readonly property bool hovered: ma.containsMouse
    /// Apretado ahora (para «mantener para hablar»).
    readonly property bool pressed: ma.pressed
    signal clicked()
    /// Apretar / soltar / cancelado (el mouse salió o se perdió el foco): para los
    /// botones de «mantener».
    signal pressed2()
    signal released2()
    signal canceled2()

    Accessible.role: Accessible.Button
    Accessible.name: text || icon
    Accessible.onPressAction: if (enabled) clicked()

    implicitHeight: compact ? 30 : 38
    implicitWidth: row.implicitWidth + aire
    radius: Theme.redondeo(height / 2)
    color: !enabled ? Theme.velo(0.05) : active ? activeColor : Theme.velo(0.07)
    border.color: !enabled ? Theme.velo(0.1) : active ? Qt.lighter(activeColor, 1.3) : Theme.velo(0.14)
    // Solo el mouse encima cambia de a poco: al elegirlo, fondo y letra cambian juntos, o por un instante es
    // letra negra sobre negro.
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: Theme.velo(0.07)
        opacity: btn.enabled && !btn.active && ma.containsMouse ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    // Deshabilitado tiene que VERSE: si no, «Siguiente ▶» naranja sin nadie en la lista parece que anda y no hace
    // nada. Y se tiene que LEER: pierde el color y la letra queda tenue, sin transparentar todo.
    readonly property color letraColor: !enabled ? Theme.textDim : active ? Theme.sobre(activeColor) : Theme.text
    scale: ma.pressed ? 0.96 : 1.0
    Behavior on scale { NumberAnimation { duration: 90 } }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 7
        Text {
            visible: btn.icon !== ""
            text: btn.icon
            color: btn.letraColor
            font { family: Theme.font; pixelSize: btn.compact ? 12 : btn.letra + 1 }
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            visible: btn.text !== ""
            text: btn.text
            color: btn.letraColor
            font { family: Theme.font; pixelSize: btn.letra; weight: btn.letra > 14 ? Font.Bold : Font.Medium }
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    MouseArea {
        id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
        onPressed: btn.pressed2()
        onReleased: btn.released2()
        onCanceled: btn.canceled2()
    }
}

import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.CheckBox {
    id: control
    indicator: Rectangle {
        implicitWidth: 24; implicitHeight: 24
        x: control.text ? (control.mirrored ? control.width - width - control.rightPadding : control.leftPadding)
                        : control.leftPadding + (control.availableWidth - width) / 2
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: Theme.redondeo(7)
        readonly property bool puesto: control.checkState !== Qt.Unchecked
        color: puesto ? control.palette.highlight : control.down ? control.palette.light : control.palette.base
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? control.palette.text : puesto ? control.palette.highlight : control.palette.placeholderText
        Text {
            anchors.centerIn: parent
            visible: parent.puesto
            text: control.checkState === Qt.PartiallyChecked ? "–" : "✓"
            color: control.palette.highlightedText
            font { pixelSize: 15; weight: Font.Bold }
        }
    }
}

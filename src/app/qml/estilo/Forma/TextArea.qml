import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.TextArea {
    id: control
    background: Rectangle {
        implicitWidth: 200; implicitHeight: 38
        radius: Theme.redondeo(10)
        color: control.palette.base
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.palette.highlight : control.palette.mid
    }
}

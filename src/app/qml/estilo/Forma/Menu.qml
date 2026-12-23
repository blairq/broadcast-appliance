import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.Menu {
    id: control
    padding: 5
    delegate: MenuItem {}
    background: Rectangle {
        implicitWidth: 210; implicitHeight: 38
        radius: Theme.redondeo(12)
        color: control.palette.window
        border.color: control.palette.mid
    }
}

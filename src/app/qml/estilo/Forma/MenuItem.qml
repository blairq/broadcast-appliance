import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.MenuItem {
    id: control
    background: Rectangle {
        implicitWidth: 200; implicitHeight: 36
        radius: Theme.redondeo(8)
        color: control.down || control.highlighted ? control.palette.midlight : "transparent"
    }
}

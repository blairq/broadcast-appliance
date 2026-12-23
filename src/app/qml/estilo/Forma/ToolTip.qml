import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.ToolTip {
    id: control
    padding: 8
    background: Rectangle { radius: Theme.redondeo(8); color: control.palette.toolTipBase; border.color: control.palette.mid }
}

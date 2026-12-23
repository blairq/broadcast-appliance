import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.ComboBox {
    id: control
    palette.dark: palette.buttonText // las flechitas
    background: Rectangle {
        implicitWidth: 140; implicitHeight: 38
        radius: Theme.redondeo(10)
        visible: !control.flat || control.down
        color: control.down ? control.palette.mid : control.palette.button
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? control.palette.highlight : control.palette.mid
    }
    popup.background: Rectangle { color: control.palette.window; radius: Theme.redondeo(10); border.color: control.palette.mid }
}

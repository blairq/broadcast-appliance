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
    indicator: Text {
        x: control.mirrored ? 10 : control.width - width - 10
        y: (control.height - height) / 2
        text: "▾"; color: control.palette.buttonText; font.pixelSize: 14
        opacity: control.enabled ? 0.8 : 0.4
    }
    popup.background: Rectangle { color: control.palette.window; radius: Theme.redondeo(10); border.color: control.palette.mid }
}

import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.SpinBox {
    id: control
    background: Rectangle {
        implicitWidth: 140; implicitHeight: 38
        radius: Theme.redondeo(10)
        color: control.enabled ? control.palette.base : control.palette.button
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.palette.highlight : control.palette.mid
    }
    up.indicator: Rectangle {
        x: control.mirrored ? 2 : control.width - width - 2
        y: 2
        height: control.height - 4; implicitWidth: 34; implicitHeight: 34
        radius: Theme.redondeo(8)
        color: control.up.pressed ? control.palette.mid : control.palette.button
        Text { anchors.centerIn: parent; text: "+"; color: control.palette.buttonText; opacity: control.up.indicator.enabled ? 1 : 0.35; font.pixelSize: 17 }
    }
    down.indicator: Rectangle {
        x: control.mirrored ? parent.width - width - 2 : 2
        y: 2
        height: control.height - 4; implicitWidth: 34; implicitHeight: 34
        radius: Theme.redondeo(8)
        color: control.down.pressed ? control.palette.mid : control.palette.button
        Text { anchors.centerIn: parent; text: "−"; color: control.palette.buttonText; opacity: control.down.indicator.enabled ? 1 : 0.35; font.pixelSize: 17 }
    }
}

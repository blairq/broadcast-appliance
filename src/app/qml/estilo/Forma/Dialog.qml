import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.Dialog {
    id: control
    background: Rectangle { radius: Theme.redondeo(18); color: control.palette.window; border.color: control.palette.mid }
    header: Text {
        visible: control.title !== ""
        text: control.title
        elide: Text.ElideRight
        padding: 16; bottomPadding: 4
        color: control.palette.windowText
        font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold }
    }
}

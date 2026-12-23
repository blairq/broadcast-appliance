// Los controles de Qt con la forma del tema (Theme.redondeo): el estilo «Forma», que pone
// arranque/GuiMode. Cada uno es el de Basic con otro fondo; el que no está acá es el de Basic.
// Los colores salen de la paleta de la ventana (Marco.qml, VentanaSuelta.qml).
import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.TextField {
    id: control
    background: Rectangle {
        implicitWidth: 200; implicitHeight: 38
        radius: Theme.redondeo(10)
        color: control.palette.base
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.palette.highlight : control.palette.mid
    }
}

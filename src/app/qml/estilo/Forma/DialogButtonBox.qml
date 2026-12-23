import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

// Los botones de un diálogo: a la derecha, con la forma de los demás; el que acepta, con el color del tema.
Basico.DialogButtonBox {
    id: control
    alignment: Qt.AlignRight
    spacing: 8
    padding: 16; topPadding: 8
    background: null
    /// Qt los escribe en inglés si no trae su propio idioma.
    readonly property var nombres: ({ OK: qsTr("Aceptar"), Cancel: qsTr("Cancelar"), Yes: qsTr("Sí"), No: qsTr("No"), Close: qsTr("Cerrar"), Save: qsTr("Guardar") })
    delegate: Basico.Button {
        id: boton
        readonly property bool acepta: Basico.DialogButtonBox.buttonRole === Basico.DialogButtonBox.AcceptRole
                                       || Basico.DialogButtonBox.buttonRole === Basico.DialogButtonBox.YesRole
        implicitHeight: 38
        implicitWidth: Math.max(88, letra.implicitWidth + 28)
        Accessible.name: letra.text
        opacity: enabled ? 1 : 0.45
        background: Rectangle {
            radius: Theme.redondeo(height / 2)
            color: boton.acepta ? Theme.accent : boton.hovered || boton.down ? Theme.velo(0.14) : Theme.velo(0.07)
            border { width: boton.visualFocus ? 2 : 1; color: boton.visualFocus ? Theme.text : boton.acepta ? Theme.accent : Theme.glassBorder }
        }
        contentItem: Text {
            id: letra
            text: control.nombres[boton.text.replace("&", "")] || boton.text.replace("&", "")
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            color: boton.acepta ? Theme.sobre(Theme.accent) : Theme.text
            font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
        }
    }
}

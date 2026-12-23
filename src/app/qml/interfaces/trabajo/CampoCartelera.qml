// Un campo de texto con su nombre arriba, en la letra y los colores del tema.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: campo
    property string nombre: ""
    property string ayuda: ""
    property alias text: entrada.text
    property alias placeholderText: entrada.placeholderText
    signal aceptado()
    function enfocar() { entrada.forceActiveFocus(); entrada.selectAll() }
    Layout.fillWidth: true
    spacing: 5
    Text { text: campo.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    TextField {
        id: entrada
        Layout.fillWidth: true
        implicitHeight: 42
        leftPadding: 12; rightPadding: 12
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 15 }
        Accessible.name: campo.nombre
        background: Rectangle { radius: Theme.redondeo(10); color: Theme.panel; border { width: entrada.activeFocus ? 2 : 1; color: entrada.activeFocus ? Theme.text : Theme.glassBorder } }
        onAccepted: campo.aceptado()
    }
    Text { Layout.fillWidth: true; visible: campo.ayuda !== ""; text: campo.ayuda; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
}

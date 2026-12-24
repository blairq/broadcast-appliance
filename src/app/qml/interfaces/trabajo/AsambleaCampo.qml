// Un renglón para escribir en las piezas de la asamblea: grande, con su nombre arriba. Guarda al salir.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    property string nombre: ""
    property string valor: ""
    property string ejemplo: ""
    property int inputMethodHints: Qt.ImhNone
    /// Lo que está escrito ahora mismo, aunque no se haya salido del renglón.
    readonly property alias texto: campo.text
    signal guardado(string texto)
    signal escribiendo(string texto)
    spacing: 4
    Layout.fillWidth: true
    Text {
        Layout.fillWidth: true
        visible: raiz.nombre !== ""; wrapMode: Text.WordWrap
        text: raiz.nombre; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    TextField {
        id: campo
        Layout.fillWidth: true
        implicitHeight: 42; leftPadding: 12; rightPadding: 12
        color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: raiz.ejemplo
        font { family: Theme.font; pixelSize: 15 }
        inputMethodHints: raiz.inputMethodHints
        Accessible.name: raiz.nombre || raiz.ejemplo
        background: Rectangle { radius: Theme.redondeo(10); color: Theme.field; border { width: campo.activeFocus ? 2 : 1; color: campo.activeFocus ? Theme.text : Theme.glassBorder } }
        onTextEdited: raiz.escribiendo(text)
        onEditingFinished: if (text !== raiz.valor) raiz.guardado(text)
        // Lo de afuera entra solo si no se está escribiendo.
        Binding on text { value: raiz.valor; when: !campo.activeFocus; restoreMode: Binding.RestoreNone }
    }
}

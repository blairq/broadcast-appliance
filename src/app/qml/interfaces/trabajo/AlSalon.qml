// Una escena en la pantalla del salón, con un toque: un botón por cada monitor que no es donde se trabaja (taparlo
// dejaría a la persona sin los botones). Al sacarla, ese monitor vuelve a lo que mostraba.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    property string escena
    /// En la entrega no hay lugar para explicar: sin otro monitor, no se ve nada.
    property bool corto: false
    readonly property var pantallas: Studio.pantallasConectadas
    /// {monitor: lo que mostraba antes}
    property var antes: ({})
    function poner(monitor) {
        const habia = pantallas.monitor(monitor).cosas || []
        if (pantallas.asignar(monitor, ["escena:" + escena], true)) antes = Object.assign({}, antes, { [monitor]: Array.from(habia) })
    }
    function sacar(monitor) {
        const habia = antes[monitor] || []
        if (!habia.length || !pantallas.asignar(monitor, habia, true)) pantallas.quitar(monitor)
        antes = Object.assign({}, antes, { [monitor]: [] })
    }
    visible: escena !== "" && (!corto || monitores.count > 1)
    spacing: 8
    Repeater {
        id: monitores
        model: raiz.pantallas.presentes
        delegate: RowLayout {
            id: uno
            required property string monitorId
            required property string nombre
            required property string titulo
            required property bool principal
            readonly property bool puesta: titulo === raiz.escena
            readonly property bool solo: monitores.count === 2
            visible: !principal
            Layout.fillWidth: !raiz.corto
            spacing: 10
            GlassButton {
                active: !uno.puesta && !raiz.corto
                // En la entrega el botón está suelto, entre otros: dice de qué habla.
                text: raiz.corto && uno.solo ? (uno.puesta ? qsTr("Sacar el mural del salón") : qsTr("El mural, al salón"))
                    : raiz.corto ? (uno.puesta ? qsTr("Sacar el mural de «%1»") : qsTr("El mural, a «%1»")).arg(uno.nombre)
                    : uno.puesta ? (uno.solo ? qsTr("Sacar del salón") : qsTr("Sacar de «%1»").arg(uno.nombre))
                                 : (uno.solo ? qsTr("Mostrar en el salón") : qsTr("Mostrar en «%1»").arg(uno.nombre))
                onClicked: uno.puesta ? raiz.sacar(uno.monitorId) : raiz.poner(uno.monitorId)
            }
            Text {
                visible: !raiz.corto
                Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                text: (uno.solo ? uno.nombre + ": " : "") + (uno.titulo !== "" ? qsTr("ahora muestra «%1»").arg(uno.titulo) : qsTr("ahora no muestra nada"))
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
        }
    }
    Text {
        visible: !raiz.corto && monitores.count < 2
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Para verlo en el salón, conectá el proyector o la tele con su cable y poné la computadora en «Extender», no en «Duplicar». El botón aparece acá solo.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
}

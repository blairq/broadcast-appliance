// Los días de la semana, para tocar. Ninguno elegido = todos.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: dias
    /// 1 = lunes … 7 = domingo.
    property var elegidos: []
    spacing: 6
    Text { text: dias.elegidos.length === 0 ? qsTr("Todos los días") : qsTr("Solo estos días"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    Row {
        spacing: 6
        Repeater {
            model: [qsTr("Lu"), qsTr("Ma"), qsTr("Mi"), qsTr("Ju"), qsTr("Vi"), qsTr("Sá"), qsTr("Do")]
            delegate: GlassButton {
                required property string modelData
                required property int index
                width: 48; height: 40; letra: 14
                text: modelData
                active: dias.elegidos.includes(index + 1)
                onClicked: dias.elegidos = active ? dias.elegidos.filter(d => d !== index + 1) : dias.elegidos.concat([index + 1]).sort()
            }
        }
    }
}

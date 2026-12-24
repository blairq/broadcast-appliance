// Una pregunta del estatuto con sus respuestas a la vista: un botón por cada una.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    property string pregunta: ""
    property string nota: ""
    property var opciones: [] ///< [{t, v}]
    property var valor
    signal elegido(var v)
    spacing: 6
    Layout.fillWidth: true
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""
        text: raiz.pregunta; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.opciones
            delegate: GlassButton {
                required property var modelData
                implicitHeight: 40; radius: Theme.redondeo(12); letra: 14
                text: modelData.t; active: raiz.valor === modelData.v
                onClicked: raiz.elegido(modelData.v)
            }
        }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""
        text: raiz.nota; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
}

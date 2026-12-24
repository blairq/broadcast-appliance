// Los colores de lo que se ve en la escena (las placas, la meta, la votación, la cuenta, «Auspicia» y el sorteo):
// los de la ventana, o los de otro tema.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    Text {
        Layout.fillWidth: true; Layout.preferredWidth: 10
        wrapMode: Text.WordWrap
        text: qsTr("La espera, la cuenta regresiva, la pausa, el cierre, los títulos, la meta, la votación y «Auspicia» salen con estos colores.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: [{ id: "", nombre: qsTr("Los de la ventana") }].concat(raiz.ventana.temas)
            delegate: GlassButton {
                required property var modelData
                text: modelData.nombre
                active: raiz.ventana.temaEnPantalla === modelData.id
                onClicked: raiz.ventana.pintarGraficos(modelData.id)
            }
        }
    }
}

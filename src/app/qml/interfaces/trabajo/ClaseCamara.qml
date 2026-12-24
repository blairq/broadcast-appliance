// La cámara del aula y el proyector: qué cámara se usa y qué ve la pared. Con la notebook en «Duplicar» el
// curso vería esta ventana, con la lista y los nombres: por eso se manda solo «Lo que se ve».
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: Window.window
    /// La cámara que usan las escenas de la clase (una sola fuente, compartida).
    readonly property string fuente: { const c = Array.from(Studio.inputs.videoInputs || []).find(x => x.kind === "hardware"); return c ? c.name : "" }

    component Rotulo: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }

    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        contentHeight: todo.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: todo
            width: parent.width
            spacing: 8
            Rotulo { visible: raiz.fuente === ""; text: qsTr("No hay ninguna cámara en esta clase. Enchufala y volvé a abrir la clase.") }
            Loader {
                active: raiz.fuente !== "" && !!Studio.properties && raiz.visible
                visible: active
                Layout.fillWidth: true
                sourceComponent: ColumnLayout {
                    spacing: 6
                    Component.onCompleted: Studio.properties.sourceName = raiz.fuente
                    Repeater {
                        model: Studio.properties
                        delegate: ComboBox {
                            id: cual
                            required property var campo
                            readonly property var opciones: Array.from(campo.options || [])
                            visible: campo.name === "camara"
                            Layout.fillWidth: true
                            Layout.preferredHeight: visible ? 38 : 0
                            model: opciones.map(o => o.label)
                            currentIndex: opciones.findIndex(o => o.value === cual.campo.value)
                            displayText: currentIndex >= 0 ? currentText : qsTr("Elegí la cámara")
                            Accessible.name: qsTr("La cámara del aula")
                            onActivated: (i) => Studio.properties.setValue("camara", opciones[i].value)
                        }
                    }
                }
            }
            Rotulo {
                visible: otras.count < 2
                text: qsTr("El proyector: enchufalo y poné la computadora en «Extender», no en «Duplicar». Así el curso ve la clase y no esta ventana, con la lista y los nombres.")
            }
            Repeater {
                id: otras
                model: Studio.pantallasConectadas ? Studio.pantallasConectadas.presentes : null
                delegate: RowLayout {
                    id: monitor
                    required property string monitorId
                    required property string nombre
                    required property string titulo
                    required property bool principal
                    visible: !principal // en la principal se trabaja
                    Layout.fillWidth: true
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: monitor.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                        Rotulo { text: monitor.titulo !== "" ? qsTr("Muestra: %1").arg(monitor.titulo) : qsTr("No muestra nada de la clase") }
                    }
                    GlassButton { active: monitor.titulo === ""; text: monitor.titulo === "" ? qsTr("Mandarle lo que se ve") : qsTr("Sacarla")
                                  onClicked: monitor.titulo === "" ? raiz.ventana.alProyector(monitor.monitorId) : Studio.pantallasConectadas.quitar(monitor.monitorId) }
                }
            }
        }
    }
}

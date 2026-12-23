// Cada orador antes de salir: si llegaron sus láminas y cómo salió la prueba. Lo que falta, arriba.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var todos: ((Studio.oficio.vista.privado || {}).charlas || []).filter(c => c.quien !== "" && c.estado === "pendiente")
    function listo(c) { return c.prueba === "ok" && (c.laminas === "probada" || c.laminas === "sin") }
    readonly property var orden: todos.filter(c => !listo(c)).concat(todos.filter(listo))
    readonly property int faltan: todos.filter(c => !listo(c)).length
    readonly property var laminas: [ { v: "falta", t: qsTr("Faltan") }, { v: "recibida", t: qsTr("Llegaron") }, { v: "probada", t: qsTr("Probadas") }, { v: "sin", t: qsTr("No usa") } ]
    dato: todos.length === 0 ? "" : faltan > 0 ? qsTr("Falta revisar a %n", "", faltan) : qsTr("Todos listos")

    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
    }

    Vacio { visible: raiz.todos.length === 0; texto: qsTr("Los oradores salen del programa: cargalo en «Preparar».") }
    Repeater {
        model: raiz.orden
        delegate: Rectangle {
            id: uno
            required property var modelData
            readonly property bool listo: raiz.listo(modelData)
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24
            radius: 14
            color: Theme.velo(0.04)
            border.color: modelData.prueba === "problema" ? Theme.warn : Theme.glassBorder
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: uno.modelData.quien; textFormat: Text.PlainText
                               color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                               text: uno.modelData.hora + "  " + uno.modelData.titulo + (uno.modelData.distancia ? "  (" + qsTr("a distancia") + ")" : "")
                               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""; text: uno.modelData.contacto; textFormat: Text.PlainText
                               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    }
                    Text { visible: uno.listo; text: qsTr("Listo ✓"); color: Theme.ok; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { height: 30; verticalAlignment: Text.AlignVCenter; text: qsTr("Láminas"); color: Theme.text; font { family: Theme.font; pixelSize: 13 } }
                    Repeater {
                        model: raiz.laminas
                        delegate: GlassButton {
                            required property var modelData
                            compact: true
                            text: modelData.t
                            active: uno.modelData.laminas === modelData.v
                            activeColor: modelData.v === "falta" ? Theme.warn : Theme.destacado
                            onClicked: raiz.hacer("cambiar", { id: uno.modelData.id, laminas: modelData.v })
                        }
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { height: 30; verticalAlignment: Text.AlignVCenter; text: qsTr("Cámara y sonido"); color: Theme.text; font { family: Theme.font; pixelSize: 13 } }
                    GlassButton { compact: true; text: qsTr("Anda bien"); active: uno.modelData.prueba === "ok"; activeColor: Theme.destacado
                                  onClicked: raiz.hacer("prueba", { id: uno.modelData.id, prueba: active ? "pendiente" : "ok" }) }
                    GlassButton { compact: true; text: qsTr("Tiene un problema"); active: uno.modelData.prueba === "problema"; activeColor: Theme.warn
                                  onClicked: raiz.hacer("prueba", { id: uno.modelData.id, prueba: active ? "pendiente" : "problema" }) }
                }
            }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

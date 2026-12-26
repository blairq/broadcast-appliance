// Cada orador antes de salir: si llegó, si están sus láminas y cómo salió la prueba. Por día, y en cada
// día primero lo que falta.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var todos: ((Studio.oficio.vista.privado || {}).charlas || []).filter(c => c.quien !== "" && c.estado === "pendiente" && !pasados.includes(c.dia))
    function listo(c) { return c.prueba === "ok" && (c.laminas === "probada" || c.laminas === "sin") }
    /// Los de hoy en adelante; un día que ya pasó no se prueba más.
    readonly property var pasados: ((Studio.oficio.vista.privado || {}).filas || []).filter(f => f.paso).map(f => f.dia)
    readonly property var orden: todos.slice().sort((a, b) => a.dia.localeCompare(b.dia) || listo(a) - listo(b) || a.hora.localeCompare(b.hora))
    readonly property string hoy: Qt.formatDate(new Date(Reloj.ahora), "yyyy-MM-dd")
    function diaLargo(dia) {
        const d = dia === hoy ? qsTr("Hoy") : new Date(dia + "T12:00:00").toLocaleDateString(Qt.locale(), qsTr("dddd d 'de' MMMM"))
        return d.charAt(0).toUpperCase() + d.slice(1)
    }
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
        delegate: ColumnLayout {
          id: fila
          required property var modelData
          required property int index
          readonly property bool abreDia: index === 0 || raiz.orden[index - 1].dia !== modelData.dia
          Layout.fillWidth: true
          Layout.fillHeight: false
          spacing: 8
          Text {
              visible: fila.abreDia
              text: raiz.diaLargo(fila.modelData.dia)
              color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold }
          }
          Rectangle {
            id: uno
            readonly property var modelData: fila.modelData
            readonly property bool listo: raiz.listo(modelData)
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24
            radius: Theme.redondeo(14)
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
                    GlassButton { compact: true; text: uno.modelData.llego ? qsTr("Llegó ✓") : qsTr("Llegó"); active: uno.modelData.llego === true; activeColor: Theme.destacado
                                  onClicked: raiz.hacer("cambiar", { id: uno.modelData.id, llego: !uno.modelData.llego }) }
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
                TextField {
                    visible: uno.modelData.prueba === "problema"
                    Layout.fillWidth: true
                    maximumLength: 160
                    text: uno.modelData.pruebaNota || ""
                    placeholderText: qsTr("Qué falló, para el que lo resuelve")
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 14 }
                    Accessible.name: placeholderText
                    Component.onCompleted: cursorPosition = 0 // que se lea desde el principio
                    onEditingFinished: if (visible && text.trim() !== (uno.modelData.pruebaNota || "")) raiz.hacer("prueba", { id: uno.modelData.id, prueba: "problema", nota: text.trim() })
                }
            }
          }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

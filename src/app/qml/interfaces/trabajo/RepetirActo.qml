// Repetir el acto que está abierto, para otro día o para otro curso: quedan el guion, la música, las escenas, el mural y la
// lámina. Sin la lista, no viene nadie del acto anterior, ni su video, ni su carpeta, ni lo que se publicó; con la lista,
// la misma gente sin marcas de quién pasó. «Duplicar», en «Tus actos», en cambio copia todo, también las grabaciones.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cf: Studio.configuraciones
    readonly property bool saleAlgo: Studio.aire.transmitiendo || Studio.aire.recording || Studio.aire.reconnecting
    readonly property bool copiando: !!(cf && cf.copia && cf.copia.nombre)
    property bool conLista: false
    property string error: ""
    function repetir() {
        error = ""
        if (!cf.repetirUi(nombre.text.trim(), "actual", conLista, true)) error = qsTr("No se pudo repetir. Probá con otro nombre.")
    }
    component Dicho: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 10
        Dicho { text: qsTr("Un acto nuevo con el mismo guion, la música y las escenas de este. Lo de este acto queda guardado como está.") }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Con otra gente"); active: !raiz.conLista; onClicked: raiz.conLista = false }
            GlassButton { text: qsTr("Con la misma lista"); active: raiz.conLista; onClicked: raiz.conLista = true }
        }
        Dicho { text: raiz.conLista ? qsTr("Vienen los mismos nombres, con su permiso de imagen y cómo se dice cada uno, sin marcar a nadie como nombrado. Sin el video ni la carpeta de este acto.")
                                    : qsTr("Sin ningún nombre, ni sus permisos, ni el video, la carpeta de videos o la página de este acto. La página vuelve a no mostrar nombres.") }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: nombre
                Layout.fillWidth: true
                implicitHeight: 42; leftPadding: 12
                color: Theme.text; placeholderText: qsTr("Nombre del acto nuevo"); placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 15 }
                background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: nombre.activeFocus ? 2 : 1; color: nombre.activeFocus ? Theme.text : Theme.glassBorder } }
                Accessible.name: placeholderText
            }
            GlassButton {
                active: true
                text: raiz.copiando ? qsTr("Copiando…") : qsTr("Repetir y abrir")
                enabled: nombre.text.trim() !== "" && !raiz.saleAlgo && !raiz.copiando
                onClicked: raiz.repetir()
            }
        }
        Dicho { visible: raiz.saleAlgo; color: Theme.live; text: qsTr("Está saliendo o se está grabando: terminá eso primero, porque el programa se vuelve a abrir.") }
        Dicho { visible: raiz.error !== ""; color: Theme.live; text: raiz.error }
    }
}

// Una orden que lleva un motivo (va al acta): sin escribirlo no se puede seguir.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Popup {
    id: pop
    property string titulo: ""
    property string explica: ""
    property string aceptar: ""
    property var hace: null
    property string despues: ""
    /// `alAceptar(motivo)` devuelve true si se hizo: si no, queda abierto con lo escrito.
    function pedir(t, e, a, alAceptar, dejarlo) {
        titulo = t; explica = e; aceptar = a; hace = alAceptar; despues = dejarlo || ""
        campo.clear()
        open()
        campo.forceActiveFocus()
    }
    function seguir() { if (campo.text.trim() !== "" && hace(campo.text.trim())) close() }
    modal: true
    padding: 20
    width: 440
    anchors.centerIn: Overlay.overlay
    background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
    contentItem: ColumnLayout {
        spacing: 14
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: pop.titulo; color: Theme.text
               font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: pop.explica; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        TextField {
            id: campo
            Layout.fillWidth: true
            placeholderText: qsTr("Motivo")
            placeholderTextColor: Theme.textDim
            color: Theme.text
            font { family: Theme.font; pixelSize: 16 }
            Accessible.name: qsTr("Motivo")
            onAccepted: pop.seguir()
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            GlassButton { text: pop.despues || qsTr("Cancelar"); onClicked: pop.close() }
            GlassButton { text: pop.aceptar; active: true; activeColor: Theme.destacado; enabled: campo.text.trim() !== ""; onClicked: pop.seguir() }
        }
    }
}

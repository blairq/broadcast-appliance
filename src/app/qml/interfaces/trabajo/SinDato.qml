// Hay gente de la que nadie dijo si se la puede mostrar, y nadie eligió cómo contarla: hasta entonces sale de cerca, como
// quien autorizó. Casi siempre son menores, así que se dice con palabras y se elige acá mismo (ListaNombres, LlamarNombres).
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: raiz
    property string error: ""
    readonly property var v: Studio.oficio.vista.privado || ({})
    function elegir(como) { error = Studio.oficio.hacer("opciones", { sinDato: como }) }
    visible: v.sinDatoPorElegir === true
    Layout.fillWidth: true
    implicitHeight: dentro.implicitHeight + 20; radius: Theme.redondeo(12)
    color: "transparent"; border { width: 2; color: Theme.live }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: dicho.text
    ColumnLayout {
        id: dentro
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
        spacing: 8
        Text { id: dicho; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
               text: qsTr("De %n persona no hay dato del permiso de imagen. Si no elegís, se la muestra como si hubiera autorizado: de cerca, con video y fotos.", "", raiz.v.sinDato || 0)
               color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Contar como sin permiso"); active: true; onClicked: raiz.elegir("no") }
            GlassButton { text: qsTr("Autorizaron"); onClicked: raiz.elegir("si") }
        }
        Text { visible: raiz.error !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: raiz.error
               color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    }
}

// Cómo entra a votar cada uno: el QR para los de la sala, el enlace para los que están lejos, y el
// televisor con las dos cosas en grande. El código lo da la puerta.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var enlace: Studio.publico.enlace || ({})
    readonly property string url: enlace.ok === true ? enlace.url || "" : ""
    readonly property var teles: Studio.pantallas ? Studio.pantallas.pantallas || [] : []
    spacing: 10
    /// Sin salida a internet se vota igual, con el wifi de la sala.
    readonly property bool soloAca: url !== "" && enlace.remoto === false
    Component.onCompleted: Studio.publico.pedirEnlace(true)
    onEnlaceChanged: if (enlace.ok === false && enlace.remoto === true) Qt.callLater(() => Studio.publico.pedirEnlace(false))

    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Para votar"); color: Theme.textDim; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
    Rectangle { // blanco en todos los temas: el QR se lee así
        visible: raiz.url !== ""
        Layout.fillWidth: true; Layout.preferredHeight: width
        radius: Theme.redondeo(14); color: Theme.papel; border { width: 1; color: Theme.glassBorder }
        ImagenQr { anchors { fill: parent; margins: 12 } texto: raiz.url }
        Accessible.role: Accessible.Graphic; Accessible.name: qsTr("El QR para votar")
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.url !== "" ? qsTr("Se escanea y se pone el código que dieron en la puerta.") : raiz.enlace.mensaje || qsTr("Preparando el enlace…")
        color: raiz.url !== "" || raiz.enlace.ok === undefined ? Theme.text : Theme.amber
        font { family: Theme.font; pixelSize: 14 }
    }
    Text { visible: raiz.soloAca; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("No hay internet: votan los que estén en el wifi de la sala. Los que están lejos no pueden entrar."); color: Theme.amber; font { family: Theme.font; pixelSize: 14 } }
    GlassButton { visible: raiz.soloAca; Layout.fillWidth: true; implicitHeight: 40; text: qsTr("Volver a probar con internet"); onClicked: Studio.publico.pedirEnlace(true) }
    GlassButton { visible: raiz.url !== ""; Layout.fillWidth: true; implicitHeight: 40; text: qsTr("Copiar el enlace para votar"); onClicked: { Studio.copiar(raiz.url); Studio.notify(qsTr("Enlace copiado"), "ok") } }
    // Uno prestado para los que no trajeron: después de cada voto se limpia solo y pide otro código.
    GlassButton { visible: raiz.url !== ""; Layout.fillWidth: true; implicitHeight: 40; text: qsTr("Teléfono de la mesa"); onClicked: Studio.mostrarQr(raiz.url + "&mesa=1", qsTr("Teléfono de la mesa"), qsTr("Escanealo con el teléfono que prestan en la mesa. Después de cada voto se limpia solo."), "verde") }
    GlassButton {
        Layout.fillWidth: true; implicitHeight: 40
        text: qsTr("Mostrar en un televisor")
        onClicked: { if (raiz.teles.length === 0) Studio.pantallas.buscar(); menu.popup() }
        Menu {
            id: menu
            MenuItem { enabled: false; visible: raiz.teles.length === 0; height: visible ? implicitHeight : 0
                       text: Studio.pantallas && Studio.pantallas.buscando ? qsTr("Buscando en la red…") : qsTr("No aparece ninguno. Prendelo en la misma red.") }
            ItemsDeMenu {
                menu: menu
                model: raiz.teles
                delegate: MenuItem { required property var modelData; text: modelData.nombre; onTriggered: Studio.pantallas.mostrar(modelData.id, "votacion", {}) }
            }
        }
    }
}

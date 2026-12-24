// El proyector de la sala, a mano durante la celebración: qué ven quienes están ahí y tres botones para
// cambiarlo. Cómo se ve la letra y en qué pantalla sale se elige antes, en controls/PanelPantallaSala.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    peso: implicitHeight / 100
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property string que: vista.proyector || "letra"
    readonly property var gente: pantallas.deLaGente
    readonly property bool conOrden: gente.length > 0 && gente.every(m => m.grafico === "orden-celebracion")
    readonly property string estado: que === "negro" ? qsTr("Está en negro")
        : conOrden ? qsTr("Muestra el orden de hoy") : que === "cartel" ? qsTr("Muestra el cartel")
        : vista.visible && vista.actual && vista.actual.parte ? qsTr("Muestra la letra") : qsTr("Espera la letra, con el fondo quieto")
    PantallasDeSala { id: pantallas }

    function poner(grafico, modo) {
        pantallas.mostrarALaGente(grafico)
        if (oficio && que !== modo) oficio.hacer("proyector", { que: modo, sinDeshacer: true })
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.gente.length > 0 ? raiz.estado : qsTr("No hay un proyector elegido.")
        color: raiz.que === "negro" && raiz.gente.length > 0 ? Theme.amber : Theme.textDim
        font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton {
        visible: raiz.gente.length === 0
        text: qsTr("Elegirlo")
        onClicked: ApplicationWindow.window.irA("3") // el paso «La sala»
    }
    Flow {
        visible: raiz.gente.length > 0
        Layout.fillWidth: true; spacing: 6
        GlassButton { text: qsTr("La letra"); aire: 20; active: raiz.que === "letra" && !raiz.conOrden; onClicked: raiz.poner("letra-sala", "letra") }
        GlassButton { visible: !!pantallas.escenas["orden-celebracion"]; text: qsTr("El orden de hoy"); aire: 20; active: raiz.que !== "negro" && raiz.conOrden; onClicked: raiz.poner("orden-celebracion", "letra") }
        GlassButton { visible: !!raiz.vista.sala && !!raiz.vista.sala.cartel; text: qsTr("El cartel"); aire: 20; active: raiz.que === "cartel" && !raiz.conOrden; onClicked: raiz.poner("letra-sala", "cartel") }
        GlassButton { text: qsTr("Negro"); aire: 20; active: raiz.que === "negro"; onClicked: if (raiz.oficio) raiz.oficio.hacer("proyector", { que: raiz.que === "negro" ? "letra" : "negro", sinDeshacer: true }) }
    }
}

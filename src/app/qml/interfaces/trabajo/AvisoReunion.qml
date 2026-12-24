// Un aviso para todos en la página de la reunión: «Empezamos diez minutos más tarde».
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var webVm: Studio.evento.webVm
    readonly property string publicado: (webVm.web.aviso || {}).texto || ""

    Text {
        Layout.fillWidth: true
        text: qsTr("Un aviso para todos")
        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
    }
    TextField {
        id: aviso
        Layout.fillWidth: true
        text: raiz.publicado
        placeholderText: qsTr("Empezamos diez minutos más tarde")
        Accessible.name: qsTr("Un aviso para todos")
        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: aviso.activeFocus ? 2 : 0; color: Theme.text } }
        onAccepted: raiz.webVm.setAvisoWeb(text, "info")
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Mostrarlo en la página"); enabled: aviso.text.trim() !== "" && aviso.text.trim() !== raiz.publicado
                      onClicked: raiz.webVm.setAvisoWeb(aviso.text, "info") }
        GlassButton { visible: raiz.publicado !== ""; text: qsTr("Sacarlo"); onClicked: { aviso.clear(); raiz.webVm.setAvisoWeb("", "info") } }
    }
}

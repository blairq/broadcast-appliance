// La página de la reunión: el enlace para el que no pudo venir y un aviso para todos. La ve solo quien tiene
// el enlace completo, con su clave.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property var webVm: Studio.evento.webVm
    readonly property string publicado: (webVm.web.aviso || {}).texto || ""
    Component.onCompleted: datos.asegurarPagina()

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("El que no pudo venir toca su nombre y ve lo que le quedó, lo que se decidió y los documentos. Solo con este enlace.")
        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: enlace.implicitHeight + 24
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: datos.pagina !== "" && !datos.internet ? Theme.warn : Theme.glassBorder }
        Text {
            id: enlace
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            wrapMode: datos.pagina !== "" ? Text.WrapAnywhere : Text.WordWrap; textFormat: Text.PlainText
            text: datos.pagina !== "" ? datos.pagina : qsTr("Todavía no hay enlace. Aparece cuando la reunión tiene temas o algo anotado.")
            color: datos.pagina !== "" ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
    }
    AvisoEnlace { visible: datos.pagina !== "" && (!internet || provisorio) }
    Text {
        visible: datos.pagina !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Se ve mientras este programa está abierto. Para que quede después, guardala en una carpeta y subila a tu sitio.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { active: true; enabled: datos.pagina !== ""; text: qsTr("Copiar el enlace")
                      onClicked: { Studio.copiar(datos.pagina); Studio.notify(qsTr("Enlace copiado"), "ok") } }
        GlassButton { enabled: datos.pagina !== ""; text: qsTr("Ver la página"); onClicked: Qt.openUrlExternally(datos.pagina) }
        GlassButton { enabled: datos.pagina !== ""; text: "QR"; Accessible.name: qsTr("Mostrar el código QR")
                      onClicked: Studio.mostrarQr(datos.pagina, qsTr("La página de la reunión"), "", "") }
    }
    Text {
        Layout.fillWidth: true; Layout.topMargin: 10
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
    Item { Layout.fillHeight: true }
}

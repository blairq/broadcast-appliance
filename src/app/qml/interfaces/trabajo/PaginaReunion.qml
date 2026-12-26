// La página de la reunión: el enlace para el que no pudo venir, si muestra las reuniones anteriores y un
// aviso para todos. La ve solo quien tiene
// el enlace completo, con su clave.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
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
        color: Theme.panel; border { width: 1; color: datos.pagina !== "" && (!datos.internet || datos.provisorio) ? Theme.warn : Theme.glassBorder }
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
        text: !datos.internet ? qsTr("Anda solo en tu red. Para que se abra desde afuera, activá la entrada en «Invitar».")
              : datos.provisorio ? qsTr("Este enlace cambia en un rato. Para mandarlo y que siga andando mañana, dejalo fijo.")
                                 : qsTr("Se abre mientras esta computadora esté prendida con el programa abierto. Si la vas a apagar, mandá la minuta.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton { visible: datos.pagina !== "" && datos.provisorio; text: qsTr("Dejarlo fijo"); onClicked: ApplicationWindow.window.laSala.dejarloFijo() }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { active: true; enabled: datos.pagina !== ""; text: qsTr("Copiar el enlace")
                      onClicked: { Studio.copiar(datos.pagina); Studio.notify(qsTr("Enlace copiado"), "ok") } }
        GlassButton { enabled: datos.pagina !== ""; text: qsTr("Ver la página"); onClicked: Qt.openUrlExternally(datos.pagina) }
        GlassButton { enabled: datos.pagina !== ""; text: "QR"; Accessible.name: qsTr("Mostrar el código QR")
                      onClicked: Studio.mostrarQr(datos.pagina, qsTr("La página de la reunión"), "", "") }
    }
    RowLayout {
        visible: (datos.privado.reuniones || []).length > 0
        Layout.fillWidth: true; Layout.topMargin: 10
        spacing: 12
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Mostrar también lo que se decidió en las anteriores"); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
        Toggle { checked: datos.privado.anterioresEnPagina === true; onToggled: (si) => datos.hacer("reunion", { anterioresEnPagina: si })
                 Accessible.role: Accessible.CheckBox; Accessible.checked: checked; Accessible.name: qsTr("Mostrar también lo que se decidió en las anteriores") }
    }
    AvisoReunion { Layout.topMargin: 10 }
    Item { Layout.fillHeight: true }
}

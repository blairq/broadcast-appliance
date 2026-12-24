// Lo que hay que saber de un enlace ANTES de mandarlo o de imprimir su QR: anda solo en esta red, o la
// dirección cambia al reconectar (Studio.enlaces.provisorio). Con el botón que lo resuelve.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Rectangle {
    id: aviso
    readonly property var enlaces: Studio.enlaces
    readonly property bool internet: !!enlaces && enlaces.hayTunel
    readonly property bool provisorio: internet && enlaces.provisorio
    property bool conectando: false
    visible: !internet || provisorio
    Layout.fillWidth: true
    implicitHeight: fila.implicitHeight + 20
    radius: Theme.redondeo(12)
    color: Theme.panel; border { width: 1; color: Theme.warn }
    onInternetChanged: conectando = false
    // Si no conectó, se puede volver a intentar (el motivo lo avisa el programa).
    Timer { running: aviso.conectando; interval: 30000; onTriggered: aviso.conectando = false }
    GridLayout {
        id: fila
        columns: aviso.width < 460 ? 1 : 2 // angosto: el botón, abajo
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 10 }
        columnSpacing: 12; rowSpacing: 8
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
            text: aviso.provisorio ? aviso.enlaces.avisoTunel : qsTr("Por ahora el enlace anda solo para los que están en esta misma red.")
            color: Theme.text; font { family: Theme.font; pixelSize: 14 }
        }
        GlassButton {
            objectName: "enlace:arreglar"
            Layout.maximumWidth: fila.width
            visible: !!aviso.enlaces
            enabled: !aviso.conectando
            text: aviso.provisorio ? qsTr("Que no cambie") : aviso.conectando ? qsTr("Conectando…") : qsTr("Que entren desde afuera")
            onClicked: {
                if (!aviso.provisorio) { aviso.conectando = true; aviso.enlaces.activar("tunel", true); return }
                Studio.seccionConfig = "Pinggy" // Configuración → Acceso remoto
                Studio.ventanas.abrir(["pagina:configuracion"], "")
            }
        }
    }
}

// Una hoja sobre la ventana para cargar algo de los carteles: título, campos, y un botón que dice qué hace.
//
//   HojaCartelera { titulo: …; aceptar: qsTr("Guardar"); hace: () => raiz.hacer("lista", {…}); CampoCartelera {…} }
//
// `hace` devuelve "" (se cierra) o el error (queda abierta, con lo escrito).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Popup {
    id: hoja
    property string titulo: ""
    property string aceptar: qsTr("Guardar")
    property var hace: () => ""
    /// Una que solo se lee: no hay nada que cancelar.
    property bool soloLee: false
    default property alias campos: cuerpo.data
    function probar() { if (hace() === "") close() }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, (parent ? parent.width : 520) - 40)
    height: Math.min(implicitHeight, (parent ? parent.height : 700) - 40)
    modal: true
    focus: true
    padding: 24
    background: Rectangle { radius: Theme.redondeo(18); color: Theme.bg; border.color: Theme.glassBorder }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.paletaOscura, 0.6) }
    contentItem: ColumnLayout {
        spacing: 16
        Text { Layout.fillWidth: true; text: hoja.titulo; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 23; weight: Font.Bold } }
        Flickable {
            Layout.fillWidth: true; Layout.fillHeight: true
            implicitHeight: cuerpo.implicitHeight
            contentHeight: cuerpo.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ColumnLayout { id: cuerpo; width: parent.width; spacing: 12 }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Item { Layout.fillWidth: true }
            GlassButton { visible: !hoja.soloLee; implicitHeight: 44; letra: 15; text: qsTr("Cancelar"); onClicked: hoja.close() }
            GlassButton { implicitHeight: 44; letra: 15; active: true; text: hoja.aceptar; onClicked: hoja.probar() }
        }
    }
}

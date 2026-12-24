// La lista de miembros: se copia de la planilla y se pega. Se puede volver a pegar corregida: quien ya
// estaba conserva su código, su poder y si llegó.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var miembros: p.miembros || []
    readonly property int poderes: miembros.filter(m => m.apoderado !== "").length
    property string error: ""
    property string hecho: ""
    property bool pegando: false
    readonly property bool cargando: pegando || miembros.length === 0
    spacing: 12
    function guardar(cual) {
        const r = Studio.oficio.guardarArchivo(cual)
        hecho = r ? qsTr("Quedó en la carpeta de la asamblea: %1").arg(r) : ""
        error = r ? "" : qsTr("No se pudo guardar.")
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: raiz.cargando
        text: qsTr("Copiá la lista de tu planilla y pegala acá, una persona por línea. Si trae títulos (Unidad, Nombre, Coeficiente, Correo, Debe), el orden de las columnas no importa.")
        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
    }
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: 200
        visible: raiz.cargando
        TextArea {
            id: texto
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("1.º A; García, Marta; 4,25\n1.º B; Pérez, Juan; 3,80")
            font { family: Theme.font; pixelSize: 15 }
            wrapMode: TextEdit.NoWrap
            leftPadding: 14; topPadding: 12
            Accessible.name: qsTr("La lista")
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: texto.activeFocus ? 2 : 1; color: texto.activeFocus ? Theme.text : Theme.glassBorder } }
        }
    }
    RowLayout {
        visible: raiz.cargando
        spacing: 8
        GlassButton {
            implicitHeight: 46; radius: Theme.redondeo(14); letra: 16; active: true; enabled: texto.text.trim() !== ""
            text: raiz.miembros.length > 0 ? qsTr("Reemplazar la lista") : qsTr("Cargar la lista")
            onClicked: {
                raiz.error = Studio.oficio.hacer("cargar", { texto: texto.text })
                if (raiz.error === "") { texto.clear(); raiz.pegando = false }
            }
        }
        GlassButton { implicitHeight: 46; radius: Theme.redondeo(14); visible: raiz.miembros.length > 0; text: qsTr("Dejarla como está"); onClicked: { raiz.pegando = false; raiz.error = "" } }
    }
    AsambleaAvisos { error: raiz.error; avisos: raiz.p.avisos || [] }
    RowLayout {
        visible: !raiz.cargando
        Layout.fillWidth: true
        spacing: 28
        component Numero: ColumnLayout {
            property string cuanto: ""
            property string que: ""
            spacing: 0
            Text { text: parent.cuanto; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 38; weight: Font.Bold } }
            Text { text: parent.que; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        }
        Numero { cuanto: raiz.miembros.length; que: qsTr("en la lista") }
        Numero { cuanto: raiz.poderes; que: qsTr("dieron poder") }
        Numero { visible: raiz.p.coeficientes === true; cuanto: Number(raiz.p.suma || 0).toLocaleString(Qt.locale(), "f", 2); que: qsTr("suman los coeficientes") }
        Item { Layout.fillWidth: true }
    }
    Flow {
        visible: !raiz.cargando
        Layout.fillWidth: true
        spacing: 8
        GlassButton { implicitHeight: 42; text: qsTr("Pegar la lista corregida"); onClicked: raiz.pegando = true }
        GlassButton { implicitHeight: 42; text: qsTr("Planilla para firmar en papel"); onClicked: raiz.guardar("asistencia") }
        GlassButton { implicitHeight: 42; text: qsTr("Papelitos con el código"); onClicked: raiz.guardar("codigos") }
        GlassButton {
            implicitHeight: 42; text: qsTr("Borrar las llegadas del ensayo")
            visible: raiz.miembros.some(m => m.presente) || !!raiz.p.constituida
            onClicked: ApplicationWindow.window.confirm({ title: qsTr("Borrar las llegadas del ensayo"), accept: qsTr("Borrar"), reject: qsTr("Dejarlas"),
                text: qsTr("Todos vuelven a faltar y se borran los resultados. Quedan la lista, los poderes, las reglas y los asuntos."),
                action: () => { raiz.error = Studio.oficio.hacer("todos_afuera", {}) } })
        }
    }
    AsambleaCelular { visible: !raiz.cargando }
    Text { visible: raiz.hecho !== ""; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; text: raiz.hecho; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
}

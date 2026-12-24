// Las clases guardadas: abrir una, repetirla para otro curso o borrarla. Todo sale de
// Studio.configuraciones; las plantillas, para empezar una nueva, están en el inicio.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cf: Studio.configuraciones
    readonly property var ventana: Window.window
    property string copiar: "" ///< la clase de la que se está escribiendo el nombre de la copia
    property bool mismaLista: false
    readonly property var copia: cf.copia || ({})

    function abrir(clase) {
        ventana.confirm({ title: qsTr("¿Abrir «%1»?").arg(clase.nombre),
            text: qsTr("El programa se cierra y vuelve a abrirse con esa clase. Si estás dando una, se corta."),
            accept: qsTr("Abrir"), reject: qsTr("Cancelar"), action: () => cf.cambiarUi(clase.nombre) })
    }
    function borrar(clase) {
        ventana.confirm({ title: qsTr("¿Borrar «%1»?").arg(clase.nombre),
            text: qsTr("Va a la papelera con sus grabaciones y se puede recuperar durante un mes."),
            accept: qsTr("Borrar"), reject: qsTr("Cancelar"), action: () => cf.borrarUi(clase.nombre) })
    }
    function crear(clase, nombre) {
        if (nombre.trim() !== "" && cf.repetirUi(nombre.trim(), clase.activa ? "" : clase.nombre, mismaLista, false)) copiar = ""
    }

    Text {
        visible: !!raiz.copia.nombre
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: qsTr("Copiando «%1»…").arg(raiz.copia.nombre || "") + (raiz.copia.total > 0 ? " " + Math.min(100, Math.round(100 * raiz.copia.hechos / raiz.copia.total)) + " %" : "")
        color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 200
        clip: true
        spacing: 8
        model: raiz.cf.lista
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property bool copiando: raiz.copiar === modelData.nombre
            width: lista.width
            height: cuerpo.implicitHeight + 22
            radius: Theme.redondeo(14)
            color: modelData.activa ? Qt.alpha(Theme.accent, 0.12) : Theme.velo(0.05)
            border.color: modelData.activa ? Theme.accent : "transparent"
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 12 }
                spacing: 6
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.modelData.nombre
                       color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                Text { Layout.fillWidth: true; elide: Text.ElideRight
                       text: [fila.modelData.activa ? qsTr("Abierta ahora") : fila.modelData.creada_ms > 0 ? Qt.formatDate(new Date(fila.modelData.creada_ms), Qt.locale().dateFormat(Locale.ShortFormat)) : "",
                              fila.modelData.bytes_grabaciones > 0 ? qsTr("%1 de videos").arg(Theme.tamano(fila.modelData.bytes_grabaciones)) : ""].filter(x => x !== "").join(" · ")
                       visible: text !== ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                Flow {
                    visible: !fila.copiando
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { compact: true; letra: 13; visible: !fila.modelData.activa; active: true; text: qsTr("Abrir"); onClicked: raiz.abrir(fila.modelData) }
                    GlassButton { compact: true; letra: 13; text: qsTr("Repetir para otro curso"); onClicked: { raiz.copiar = fila.modelData.nombre; raiz.mismaLista = false; nombre.text = qsTr("%1 (otro curso)").arg(fila.modelData.nombre); nombre.forceActiveFocus(); nombre.selectAll() } }
                    GlassButton { compact: true; letra: 13; visible: !fila.modelData.activa; text: qsTr("Borrar"); onClicked: raiz.borrar(fila.modelData) }
                }
                ColumnLayout {
                    visible: fila.copiando
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: nombre
                        Layout.fillWidth: true
                        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                        background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: nombre.activeFocus ? Theme.accent : Theme.glassBorder }
                        leftPadding: 12; rightPadding: 12; implicitHeight: 38
                        Accessible.name: qsTr("El nombre de la copia")
                        onAccepted: raiz.crear(fila.modelData, text)
                    }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                           text: qsTr("Van los temas, los materiales y la tarea. No pasan los videos, las preguntas ni quién estuvo.") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: [qsTr("Sin alumnos"), qsTr("Con la misma lista")]
                            GlassButton { required property string modelData; required property int index
                                          compact: true; letra: 13; text: modelData; active: raiz.mismaLista === (index === 1); activeColor: Theme.destacado; onClicked: raiz.mismaLista = index === 1 }
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        GlassButton { compact: true; letra: 13; active: true; enabled: nombre.text.trim() !== ""; text: qsTr("Crear la copia"); onClicked: raiz.crear(fila.modelData, nombre.text) }
                        GlassButton { compact: true; letra: 13; text: qsTr("Cancelar"); onClicked: raiz.copiar = "" }
                    }
                }
            }
        }
    }
    Repeater {
        model: Array.from(raiz.cf.papelera || []).filter(p => p.borrado_ms !== 1).slice(0, 2)
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("Borrada: %1").arg(parent.modelData.nombre); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            GlassButton { compact: true; letra: 13; text: qsTr("Recuperar"); onClicked: raiz.cf.recuperarUi(parent.modelData.id) }
        }
    }
    GlassButton { Layout.fillWidth: true; text: qsTr("Empezar otra clase"); onClicked: raiz.ventana.enInicio = true }
}

// Las clases guardadas: abrir una, armar la próxima del mismo curso, repetirla para otro, cambiarle el nombre o borrarla. Todo sale de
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
    property bool siguiente: false ///< la copia es la próxima clase del mismo curso, no la misma para otro
    property string renombrar: ""
    property string mas: "" ///< la que tiene a la vista los demás botones
    readonly property var copia: cf.copia || ({})
    /// Las que tienen lo escrito en el buscador; la abierta y las más nuevas, primero.
    readonly property var clases: Array.from(cf.lista || []).filter(c => buscar.text.trim() === "" || plano(c.nombre).includes(plano(buscar.text)))
        .sort((a, b) => (b.activa === true) - (a.activa === true) || (b.creada_ms || 0) - (a.creada_ms || 0))
    function plano(t) { return t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim() }
    /// «Biología 3B 22/12»: el nombre de la próxima, con la fecha de hoy en lugar de la que tenía.
    function proxima(nombre) {
        const base = nombre.replace(/\s*[-–(]?\s*\d{1,2}[\/.\-]\d{1,2}([\/.\-]\d{2,4})?\)?\s*$/, "").trim() || nombre
        return base + " " + Qt.formatDate(new Date(), "d-M")
    }
    function copiarla(clase, laSiguiente) {
        renombrar = ""; siguiente = laSiguiente; mismaLista = laSiguiente
        copiar = clase.nombre
    }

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
    TextField {
        id: buscar
        visible: (raiz.cf.lista || []).length > 6 || text !== ""
        Layout.fillWidth: true
        implicitHeight: 38; leftPadding: 12; rightPadding: 12
        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: buscar.activeFocus ? Theme.accent : Theme.glassBorder }
        placeholderText: qsTr("Buscar una clase")
        Accessible.name: placeholderText
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 200
        clip: true
        spacing: 8
        model: raiz.clases
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property bool abierto: raiz.mas === modelData.nombre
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
                    visible: !fila.copiando && raiz.renombrar !== fila.modelData.nombre
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { compact: true; letra: 13; visible: !fila.modelData.activa; active: true; text: qsTr("Abrir"); onClicked: raiz.abrir(fila.modelData) }
                    GlassButton { compact: true; letra: 13; text: qsTr("Armar la próxima"); onClicked: { raiz.copiarla(fila.modelData, true); nombre.empezar(raiz.proxima(fila.modelData.nombre)) } }
                    GlassButton { compact: true; letra: 13; visible: fila.abierto; text: qsTr("Repetir para otro curso"); onClicked: { raiz.copiarla(fila.modelData, false); nombre.empezar(qsTr("%1 (otro curso)").arg(fila.modelData.nombre)) } }
                    GlassButton { compact: true; letra: 13; visible: fila.abierto && !fila.modelData.activa; text: qsTr("Cambiar el nombre"); onClicked: { raiz.copiar = ""; raiz.renombrar = fila.modelData.nombre; otro.text = fila.modelData.nombre; otro.forceActiveFocus(); otro.selectAll() } }
                    GlassButton { compact: true; letra: 13; visible: fila.abierto && !fila.modelData.activa; text: qsTr("Borrar"); onClicked: raiz.borrar(fila.modelData) }
                    GlassButton { compact: true; letra: 13; visible: !fila.abierto; text: "⋯"; Accessible.name: qsTr("Más para «%1»").arg(fila.modelData.nombre); onClicked: raiz.mas = fila.modelData.nombre }
                }
                RowLayout {
                    visible: raiz.renombrar === fila.modelData.nombre
                    Layout.fillWidth: true
                    spacing: 6
                    TextField { id: otro; Layout.fillWidth: true; implicitHeight: 38; leftPadding: 12; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                                background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: otro.activeFocus ? Theme.accent : Theme.glassBorder }
                                Accessible.name: qsTr("El nombre nuevo")
                                onAccepted: { const de = fila.modelData.nombre, a = text.trim(); raiz.renombrar = ""; if (a !== "" && a !== de) raiz.cf.renombrarUi(de, a) } }
                    GlassButton { compact: true; letra: 13; active: true; text: qsTr("Guardar"); onClicked: otro.accepted() }
                    GlassButton { compact: true; letra: 13; text: qsTr("Cancelar"); onClicked: raiz.renombrar = "" }
                }
                ColumnLayout {
                    visible: fila.copiando
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: nombre
                        function empezar(t) { text = t; forceActiveFocus(); selectAll() }
                        Layout.fillWidth: true
                        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                        background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: nombre.activeFocus ? Theme.accent : Theme.glassBorder }
                        leftPadding: 12; rightPadding: 12; implicitHeight: 38
                        Accessible.name: qsTr("El nombre de la copia")
                        onAccepted: raiz.crear(fila.modelData, text)
                    }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                           text: raiz.siguiente ? qsTr("Va con la lista del curso, en cero, y con los temas y los materiales de esta para que los cambies.")
                                            : qsTr("Van los temas, los materiales y la tarea. No pasan los videos, las preguntas ni quién estuvo.") }
                    Flow {
                        visible: !raiz.siguiente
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
                        GlassButton { compact: true; letra: 13; active: true; enabled: nombre.text.trim() !== ""; text: raiz.siguiente ? qsTr("Crear la próxima") : qsTr("Crear la copia"); onClicked: raiz.crear(fila.modelData, nombre.text) }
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

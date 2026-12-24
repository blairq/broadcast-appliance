// Los materiales de la clase: archivos y enlaces. De cada uno se dice a qué tema va, si lo ve el curso y, si es una
// lámina, se la pone para mostrar. Los archivos son de Studio.documentos; los enlaces, de la clase.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: Window.window
    readonly property var docs: Studio.documentos
    readonly property var lista: Array.from(docs.lista)
    readonly property var enlaces: (ventana.clase.materiales || []).filter(m => m.enlace && !m.documento)
    /// Los temas, como los guarda un documento: {clave, nombre}.
    readonly property var temas: [{ clave: "", nombre: qsTr("Para toda la clase") }].concat(ventana.bloques.map((b, i) => ({ clave: b.id || String(i + 1), nombre: String(b.nombre).replace(/[‹›]/g, "") })))
    readonly property var momentos: [{ id: "", titulo: qsTr("Para toda la clase") }].concat(ventana.clase.momentos || [])
    readonly property var lamina: Studio.pdfEscena ? Array.from(Studio.pdfEscena.fuentes)[0] || null : null

    FileDialog {
        id: elegir
        title: qsTr("Materiales de la clase")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Documentos (*.pdf *.doc *.docx *.odt *.rtf *.pptx *.xls *.xlsx *.ods *.csv *.html *.htm *.md *.txt *.png *.jpg *.jpeg *.webp)"), qsTr("Todos (*)")]
        onAccepted: raiz.docs.agregarUi(selectedFiles.map(u => u.toString()))
    }
    /// «ejemplo.org/mapa» también sirve; otra cosa que no sea una página, no.
    function direccion(t) {
        const u = t.trim()
        return /^https?:\/\/\S+\.\S+/i.test(u) ? u : /^[\w-]+(\.[\w-]+)+(\/\S*)?$/.test(u) ? "https://" + u : ""
    }
    function sumarEnlace() {
        const u = direccion(donde.text)
        if (u === "") { Studio.notify(qsTr("Eso no parece un enlace. Copialo de la barra del navegador."), "error"); return }
        if (ventana.enLaClase("material", { titulo: que.text.trim() || u.replace(/^https?:\/\/(www\.)?/, "").split("/")[0], enlace: u })) { que.clear(); donde.clear() }
    }

    component Campo: TextField {
        implicitHeight: 38; leftPadding: 12; rightPadding: 12
        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: parent.activeFocus ? Theme.accent : Theme.glassBorder }
        Accessible.name: placeholderText
    }
    component Fila: Rectangle {
        property alias contenido: adentro.data
        width: hoja.width; height: Math.max(58, adentro.implicitHeight + 18)
        radius: Theme.redondeo(14); color: Theme.velo(0.05)
        RowLayout { id: adentro; anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 10 } spacing: 10 }
    }
    component Dos: ColumnLayout {
        property string titulo; property string detalle
        Layout.fillWidth: true; spacing: 1
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: parent.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: parent.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 64
        radius: Theme.redondeo(14)
        color: soltar.containsDrag ? Qt.alpha(Theme.accent, 0.14) : Theme.velo(0.05)
        border { width: soltar.containsDrag ? 2 : 1; color: soltar.containsDrag ? Theme.accent : Theme.glassBorder }
        DropArea { id: soltar; anchors.fill: parent; onDropped: (d) => { if (d.hasUrls) raiz.docs.agregarUi(d.urls.map(u => u.toString())) } }
        RowLayout {
            anchors { fill: parent; leftMargin: 16; rightMargin: 14 }
            spacing: 12
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Arrastrá acá la guía o las láminas. Un Word o una presentación se pasan solos a PDF."); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { active: true; text: qsTr("Elegir archivos…"); onClicked: elegir.open() }
        }
    }
    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 160
        clip: true
        contentHeight: hoja.height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: hoja
            width: parent.width
            spacing: 6
            Text { visible: raiz.lista.length + raiz.enlaces.length === 0; width: parent.width; wrapMode: Text.WordWrap; topPadding: 8
                   text: qsTr("Todavía no hay materiales. La clase se puede dar igual."); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            Repeater {
                model: raiz.lista.length
                delegate: Fila {
                    id: doc
                    required property int index
                    readonly property var d: raiz.lista[index] || ({})
                    readonly property bool puesta: !!raiz.lamina && raiz.lamina.documento === d.id
                    contenido: [
                        Dos { titulo: doc.d.titulo || doc.d.archivo || ""; detalle: doc.d.publico !== false ? qsTr("Lo ve el curso en la página") : qsTr("Solo para vos: no está en la página") },
                        ComboBox {
                            Layout.preferredWidth: 170
                            model: raiz.temas.map(t => t.nombre)
                            currentIndex: Math.max(0, raiz.temas.findIndex(t => t.clave !== "" && Array.from(doc.d.secciones || []).includes(t.clave)))
                            onActivated: (i) => raiz.docs.editarUi(doc.d.id, { secciones: i > 0 ? [raiz.temas[i].clave] : [] })
                            Accessible.name: qsTr("A qué tema va «%1»").arg(doc.d.titulo || "")
                        },
                        Toggle { checked: doc.d.publico !== false; onToggled: (si) => raiz.docs.editarUi(doc.d.id, { publico: si })
                                 Accessible.role: Accessible.CheckBox; Accessible.checked: checked; Accessible.name: qsTr("Que el curso vea «%1»").arg(doc.d.titulo || "") },
                        GlassButton { visible: !!raiz.lamina && (doc.d.paginas || 0) > 0; compact: true; letra: 13; active: doc.puesta; activeColor: Theme.destacado
                                      text: doc.puesta ? qsTr("Es la lámina") : qsTr("Usar de lámina"); onClicked: Studio.pdfEscena.elegir(raiz.lamina.nombre, doc.d.id, 1) },
                        GlassButton { compact: true; letra: 13; text: qsTr("Abrir"); onClicked: raiz.docs.abrirUi(doc.d.id) },
                        GlassButton { implicitWidth: 30; compact: true; text: "✕"; Accessible.name: qsTr("Quitar «%1»").arg(doc.d.titulo || "")
                                      onClicked: raiz.ventana.confirm({ title: qsTr("¿Quitar «%1» de la clase?").arg(doc.d.titulo || ""), text: qsTr("Tu archivo original no se toca."),
                                          accept: qsTr("Quitar"), reject: qsTr("Cancelar"), action: () => raiz.docs.quitarUi(doc.d.id) }) }
                    ]
                }
            }
            Repeater {
                model: raiz.enlaces.length
                delegate: Fila {
                    id: enlace
                    required property int index
                    readonly property var m: raiz.enlaces[index] || ({})
                    contenido: [
                        Dos { titulo: enlace.m.titulo || ""; detalle: enlace.m.enlace || "" },
                        ComboBox {
                            Layout.preferredWidth: 170
                            model: raiz.momentos.map(t => t.titulo)
                            currentIndex: Math.max(0, raiz.momentos.findIndex(t => t.id === enlace.m.momento))
                            onActivated: (i) => raiz.ventana.enLaClase("material", { id: enlace.m.id, momento: raiz.momentos[i].id })
                            Accessible.name: qsTr("A qué tema va «%1»").arg(enlace.m.titulo || "")
                        },
                        GlassButton { compact: true; letra: 13; text: qsTr("Abrir"); onClicked: Qt.openUrlExternally(enlace.m.enlace) },
                        GlassButton { implicitWidth: 30; compact: true; text: "✕"; Accessible.name: qsTr("Quitar «%1»").arg(enlace.m.titulo || ""); onClicked: raiz.ventana.enLaClase("quitar", { id: enlace.m.id }) }
                    ]
                }
            }
        }
    }
    Text { Layout.fillWidth: true; text: qsTr("Un video, un mapa o un formulario de otra página"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Campo { id: que; Layout.fillWidth: true; Layout.preferredWidth: 2; placeholderText: qsTr("Cómo se llama"); onAccepted: donde.forceActiveFocus() }
        Campo { id: donde; objectName: "clase:enlace"; Layout.fillWidth: true; Layout.preferredWidth: 3; placeholderText: qsTr("Pegá el enlace"); inputMethodHints: Qt.ImhUrlCharactersOnly; onAccepted: raiz.sumarEnlace() }
        GlassButton { text: qsTr("Agregar el enlace"); enabled: donde.text.trim() !== ""; onClicked: raiz.sumarEnlace() }
    }
}

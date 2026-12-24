// Lo que hay que leer antes o mostrar durante la reunión. De cada documento se elige si lo ven todos los que
// tienen el enlace o queda solo acá, para mostrarlo; de entrada, solo acá.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var lista: Studio.documentos ? Array.from(Studio.documentos.lista) : []

    // Lo que se suma acá queda solo acá hasta que alguien decida: el enlace de la página lo tiene también el cliente.
    property int esperados: 0
    property var habia: []
    function sumar(archivos) {
        habia = lista.map(d => d.id)
        esperados += archivos.length
        dejar.restart()
        Studio.documentos.agregarUi(archivos)
    }
    onListaChanged: {
        if (esperados <= 0) return
        const nuevos = lista.filter(d => !habia.includes(d.id))
        if (nuevos.length === 0) return
        habia = lista.map(d => d.id)
        esperados = Math.max(0, esperados - nuevos.length)
        for (const d of nuevos) if (d.publico !== false) Studio.documentos.editarUi(d.id, { publico: false })
    }
    // Una planilla larga tarda en pasarse a PDF; si una no se pudo sumar, no se la espera para siempre.
    Timer { id: dejar; interval: 180000; onTriggered: raiz.esperados = 0 }

    FileDialog {
        id: elegir
        title: qsTr("Documentos para la reunión")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Documentos (*.pdf *.doc *.docx *.odt *.rtf *.pptx *.xls *.xlsx *.ods *.csv *.html *.htm *.md *.txt *.png *.jpg *.jpeg *.webp)"), qsTr("Todos (*)")]
        onAccepted: raiz.sumar(selectedFiles.map(u => u.toString()))
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: entrada.implicitHeight + 32
        radius: Theme.redondeo(12)
        color: soltar.containsDrag ? Qt.alpha(Theme.accent, 0.14) : Theme.panel
        border { width: soltar.containsDrag ? 2 : 1; color: soltar.containsDrag ? Theme.accent : Theme.glassBorder }
        DropArea {
            id: soltar
            anchors.fill: parent
            onDropped: (d) => { if (d.hasUrls) raiz.sumar(d.urls.map(u => u.toString())) }
        }
        ColumnLayout {
            id: entrada
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
            spacing: 10
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Arrastrá acá los números, la propuesta o el contrato. Un Word, una planilla o una presentación se pasan solos a PDF. Nadie de afuera los ve hasta que los prendas.")
                color: Theme.text; font { family: Theme.font; pixelSize: 15 }
            }
            GlassButton { active: raiz.lista.length === 0; text: qsTr("Elegir archivos…"); onClicked: elegir.open() }
        }
    }
    Repeater {
        model: raiz.lista.length
        delegate: Rectangle {
            id: fila
            required property int index
            readonly property var d: raiz.lista[index] || ({})
            readonly property bool publico: d.publico === true
            Layout.fillWidth: true
            implicitHeight: Math.max(56, cuerpo.implicitHeight + 20)
            radius: Theme.redondeo(12)
            color: Theme.panel; border { width: 1; color: Theme.glassBorder }
            RowLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 10 }
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                           text: fila.d.titulo || fila.d.archivo || ""; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: fila.publico ? qsTr("Lo ven los que tienen el enlace de la página") : qsTr("Solo acá: no está en la página")
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                }
                Toggle { checked: fila.publico; onToggled: (si) => Studio.documentos.editarUi(fila.d.id, { publico: si })
                         Accessible.role: Accessible.CheckBox; Accessible.checked: checked; Accessible.name: qsTr("Mostrar «%1» en la página").arg(fila.d.titulo || "") }
                GlassButton { compact: true; text: qsTr("Abrir"); onClicked: Studio.documentos.abrirUi(fila.d.id) }
                GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Quitar «%1»").arg(fila.d.titulo || "")
                              onClicked: ApplicationWindow.window.confirm({
                                  title: qsTr("¿Quitar «%1» de la reunión?").arg(fila.d.titulo || ""), text: qsTr("Tu archivo original no se toca."),
                                  accept: qsTr("Quitar"), reject: qsTr("Cancelar"), action: function() { Studio.documentos.quitarUi(fila.d.id) } }) }
            }
        }
    }
    Item { Layout.fillHeight: true }
}

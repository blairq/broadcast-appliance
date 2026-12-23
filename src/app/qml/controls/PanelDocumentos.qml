// La documentación del evento (PDF, sobre todo): las carátulas en una grilla (con ◀ ▶
// se elige qué página del PDF hace de carátula), agregar
// (o arrastrar) archivos, y al elegir uno, su título, descripción, si es público y a
// qué puntos del orden del día y secciones del guion corresponde. Sin relaciones es del
// evento en general. La página web del evento la muestra y deja bajar.
// Modelo: Studio.documentos (ui/DocumentosViewModel); lo mismo por MCP: documento_*.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Item {
    id: pd
    readonly property var dv: Studio.documentos
    readonly property var docs: dv ? dv.lista : []
    readonly property var puntos: Studio.ordenDelDia ? Studio.ordenDelDia.puntos : []
    /// Las secciones del guion: la clave de cada una (el id del bloque, o su número).
    property var bloques: []
    property string elegido: ""
    readonly property var doc: { for (const d of docs) if (d.id === elegido) return d; return null }

    function clave(b, i) { return b.id && b.id !== "" ? b.id : String(i + 1) }
    function relaciones(d) {
        const l = []
        for (const n of (d.puntos || [])) l.push(qsTr("Punto %1").arg(n))
        for (const s of (d.secciones || [])) {
            let nom = qsTr("Sección %1").arg(s)
            for (let i = 0; i < pd.bloques.length; ++i) if (pd.clave(pd.bloques[i], i) === s) nom = pd.bloques[i].nombre
            l.push(nom)
        }
        return l.length ? l : [qsTr("General")]
    }
    function cambiar(c) { pd.dv.editarUi(pd.elegido, c) }
    function agregar(urls) {
        pd.dv.agregarUi(urls)
    }

    FileDialog {
        id: elegir
        title: qsTr("Documentos para el evento")
        fileMode: FileDialog.OpenFiles
        // Lo que no es PDF ni imagen se pasa a PDF al agregarlo (APdf: WordCraft, DeckCraft, GridCraft o Qt, del bundle).
        nameFilters: [qsTr("Documentos (*.pdf *.doc *.docx *.odt *.rtf *.pptx *.xls *.xlsx *.ods *.csv *.html *.htm *.md *.txt *.png *.jpg *.jpeg *.webp)"),
                      qsTr("PDF e imágenes (*.pdf *.png *.jpg *.jpeg *.webp)"), qsTr("Todos (*)")]
        onAccepted: pd.agregar(selectedFiles.map(u => u.toString()))
    }

    RowLayout {
        id: partes
        anchors.fill: parent
        spacing: 12
        readonly property bool angosto: width < 600 // de a uno: la grilla o el elegido

        // --- Las carátulas -------------------------------------------------------
        ColumnLayout {
            visible: !partes.angosto || !pd.doc
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                GlassButton { icon: "+"; text: qsTr("Agregar documentos…"); onClicked: elegir.open() }
                GlassButton { compact: true; text: qsTr("Abrir la carpeta"); onClicked: pd.dv.abrirCarpetaUi()
                              ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: qsTr("Donde están guardados estos documentos") }
                Item { Layout.fillWidth: true }
                Text { text: qsTr("%n documento", "", pd.docs.length); color: Theme.textDim; font.pixelSize: 12 }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.redondeo(10)
                color: soltar.containsDrag ? Qt.alpha(Theme.accent, 0.12) : Theme.velo(0.03)
                border.color: soltar.containsDrag ? Theme.accent : Theme.glassBorder
                DropArea {
                    id: soltar
                    anchors.fill: parent
                    onDropped: (d) => { if (d.hasUrls) pd.agregar(d.urls.map(u => u.toString())) }
                }
                Text {
                    anchors.centerIn: parent
                    visible: pd.docs.length === 0
                    width: parent.width - 60
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: Theme.textFaint
                    text: qsTr("Arrastrá acá los documentos (o «Agregar documentos…»): un Word, una planilla o una "
                               + "presentación se pasan solos a PDF. Elegís cuáles se ven en la página web y "
                               + "en qué momento va cada uno.")
                }
                GridView {
                    id: grilla
                    anchors { fill: parent; margins: 10 }
                    clip: true
                    cellWidth: 172
                    cellHeight: 258
                    model: pd.docs
                    delegate: Item {
                        required property var modelData
                        width: grilla.cellWidth
                        height: grilla.cellHeight
                        Rectangle {
                            anchors { fill: parent; margins: 6 }
                            radius: Theme.redondeo(10)
                            color: pd.elegido === modelData.id ? Qt.alpha(Theme.accent, 0.16) : (ma.containsMouse ? Theme.velo(0.07) : Theme.velo(0.04))
                            border.color: pd.elegido === modelData.id ? Theme.accent : Theme.glassBorder
                            ColumnLayout {
                                anchors { fill: parent; margins: 8 }
                                spacing: 4
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 150
                                    radius: 4
                                    color: Theme.papel
                                    clip: true
                                    Image {
                                        anchors.fill: parent
                                        source: modelData.url_miniatura || ""
                                        fillMode: Image.PreserveAspectFit
                                        cache: false
                                        asynchronous: true
                                        visible: !!modelData.url_miniatura
                                    }
                                    Text { anchors.centerIn: parent; visible: !modelData.url_miniatura; text: "PDF"; color: Theme.perillaOscura; font.pixelSize: 22 }
                                    Rectangle {
                                        visible: modelData.publico === false
                                        anchors { right: parent.right; top: parent.top; margins: 4 }
                                        radius: 4; color: Theme.sobreVideo(0.7); width: priv.implicitWidth + 8; height: 18
                                        Text { id: priv; anchors.centerIn: parent; text: qsTr("privado"); color: Theme.textoEnVideo; font.pixelSize: 10 }
                                    }
                                }
                                Text { Layout.fillWidth: true; text: modelData.titulo; color: Theme.text; font.pixelSize: 12; font.weight: Font.DemiBold
                                       elide: Text.ElideRight; maximumLineCount: 2; wrapMode: Text.WordWrap }
                                Text { Layout.fillWidth: true; color: Theme.textFaint; font.pixelSize: 10; elide: Text.ElideRight
                                       text: modelData.paginas ? qsTr("%1 pág. · %2").arg(modelData.paginas).arg(Theme.tamano(modelData.bytes)) : Theme.tamano(modelData.bytes) }
                                Text { Layout.fillWidth: true; color: Theme.accent; font.pixelSize: 10; elide: Text.ElideRight
                                       text: pd.relaciones(modelData).join(" · ") }
                                Item { Layout.fillHeight: true }
                            }
                            MouseArea {
                                id: ma
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: pd.elegido = modelData.id
                                onDoubleClicked: pd.dv.abrirUi(modelData.id)
                            }
                            ToolTip.visible: ma.containsMouse; ToolTip.delay: 600
                            ToolTip.text: qsTr("%1\n(doble clic: abrirlo)").arg(modelData.descripcion || modelData.titulo)
                        }
                    }
                }
            }
        }

        // --- El elegido --------------------------------------------------------------
        Rectangle {
            visible: !partes.angosto || !!pd.doc
            Layout.fillWidth: partes.angosto
            Layout.preferredWidth: 330
            Layout.fillHeight: true
            radius: Theme.redondeo(10)
            color: Theme.velo(0.03)
            border.color: Theme.glassBorder
            Text {
                anchors.centerIn: parent
                visible: !pd.doc
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: Theme.textFaint
                text: qsTr("Elegí un documento para describirlo y decir a qué punto o sección corresponde.")
            }
            ScrollView {
                id: edScroll
                anchors { fill: parent; margins: 12 }
                visible: !!pd.doc
                contentWidth: availableWidth
                clip: true
                ColumnLayout {
                    width: edScroll.availableWidth
                    spacing: 8
                    GlassButton { visible: partes.angosto; compact: true; text: qsTr("‹ Todos los documentos"); onClicked: pd.elegido = "" }
                    // La carátula: con ◀ ▶ se elige otra página del PDF (rehace la miniatura de la web).
                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 170
                        Layout.preferredHeight: 220
                        radius: 4
                        color: Theme.papel
                        clip: true
                        Image {
                            anchors.fill: parent
                            source: pd.doc && pd.doc.url_miniatura ? pd.doc.url_miniatura : ""
                            fillMode: Image.PreserveAspectFit
                            cache: false
                            asynchronous: true
                        }
                    }
                    RowLayout {
                        readonly property bool esPdf: !!pd.doc && /\.pdf$/i.test(pd.doc.archivo || "") && (pd.doc.paginas || 0) > 1
                        readonly property int pag: pd.doc ? (pd.doc.pagina_tapa || 1) : 1
                        visible: esPdf
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 6
                        GlassButton {
                            compact: true; text: "◀"; enabled: parent.pag > 1
                            onClicked: pd.cambiar({ pagina_tapa: parent.pag - 1 })
                        }
                        Text {
                            text: qsTr("Carátula: página %1 de %2").arg(parent.pag).arg(pd.doc ? pd.doc.paginas : 0)
                            color: Theme.textDim; font.pixelSize: 11
                        }
                        GlassButton {
                            compact: true; text: "▶"; enabled: !!pd.doc && parent.pag < pd.doc.paginas
                            onClicked: pd.cambiar({ pagina_tapa: parent.pag + 1 })
                        }
                    }
                    Text { text: qsTr("Título"); color: Theme.textDim; font.pixelSize: 11 }
                    TextField {
                        Layout.fillWidth: true
                        text: pd.doc ? pd.doc.titulo : ""
                        color: Theme.text
                        onEditingFinished: if (pd.doc && text !== pd.doc.titulo) pd.cambiar({ titulo: text })
                    }
                    Text { text: qsTr("Descripción (la ve el público)"); color: Theme.textDim; font.pixelSize: 11 }
                    TextArea {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 90
                        wrapMode: TextEdit.Wrap
                        text: pd.doc ? pd.doc.descripcion : ""
                        color: Theme.text
                        placeholderText: qsTr("De qué se trata, para qué sirve…")
                        onEditingFinished: if (pd.doc && text !== pd.doc.descripcion) pd.cambiar({ descripcion: text })
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: qsTr("Público en la web del evento"); color: Theme.text; font.pixelSize: 13 }
                        Toggle { checked: !!pd.doc && pd.doc.publico !== false; onToggled: (q) => pd.cambiar({ publico: q }) }
                    }
                    Text { text: qsTr("Puntos del orden del día"); color: Theme.textDim; font.pixelSize: 11; Layout.topMargin: 6 }
                    Text { visible: pd.puntos.length === 0; text: qsTr("Sin orden del día cargado."); color: Theme.textFaint; font.pixelSize: 11 }
                    Repeater {
                        model: pd.puntos
                        delegate: CheckBox {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.n + ". " + (modelData.titulo || modelData.expediente || "")
                            checked: !!pd.doc && (pd.doc.puntos || []).indexOf(modelData.n) >= 0
                            onToggled: {
                                let l = (pd.doc.puntos || []).filter(x => x !== modelData.n)
                                if (checked) l.push(modelData.n)
                                pd.cambiar({ puntos: l })
                            }
                        }
                    }
                    Text { text: qsTr("Secciones del guion"); color: Theme.textDim; font.pixelSize: 11; Layout.topMargin: 6 }
                    Text { visible: pd.bloques.length === 0; text: qsTr("El guion no tiene secciones."); color: Theme.textFaint; font.pixelSize: 11 }
                    Repeater {
                        model: pd.bloques
                        delegate: CheckBox {
                            required property var modelData
                            required property int index
                            readonly property string k: pd.clave(modelData, index)
                            Layout.fillWidth: true
                            text: modelData.nombre || qsTr("Sección %1").arg(index + 1)
                            checked: !!pd.doc && (pd.doc.secciones || []).indexOf(k) >= 0
                            onToggled: {
                                let l = (pd.doc.secciones || []).filter(x => x !== k)
                                if (checked) l.push(k)
                                pd.cambiar({ secciones: l })
                            }
                        }
                    }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textFaint; font.pixelSize: 11
                           text: qsTr("Sin puntos ni secciones: es documentación del evento en general (la portada de la web).") }
                    RowLayout {
                        Layout.topMargin: 8
                        GlassButton { compact: true; text: qsTr("Abrir"); onClicked: pd.dv.abrirUi(pd.elegido) }
                        Item { Layout.fillWidth: true }
                        GlassButton {
                            compact: true; text: qsTr("Quitar")
                            onClicked: {
                                const id = pd.elegido, t = pd.doc ? pd.doc.titulo : ""
                                ApplicationWindow.window.confirm({
                                    title: qsTr("¿Quitar «%1»?").arg(t),
                                    text: qsTr("Sale de la documentación del evento (el archivo va a la papelera del evento)."),
                                    accept: qsTr("Quitar"), reject: qsTr("Cancelar"),
                                    action: function() { if (pd.dv.quitarUi(id)) pd.elegido = "" } })
                            }
                        }
                    }
                }
            }
        }
    }
}

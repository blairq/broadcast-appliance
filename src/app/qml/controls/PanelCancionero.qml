// Lo que se canta, se lee y se hace hoy, y los cantos guardados para todas las semanas.
// Una letra se pega entera: se corta sola en cada renglón vacío y «Estribillo:» marca la parte que
// se repite (oficio/Cancionero). En la celebración se pasan desde interfaces/trabajo/Letras.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Item {
    id: pc
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property var biblioteca: vista.biblioteca || []
    readonly property var orden: vista.orden || []
    readonly property var avisos: vista.avisos || ({ sinLetra: [], sinLicencia: [] })
    property string error: ""
    /// Lo que se está escribiendo: null, o {que: canto|item, id, …}.
    property var ficha: null

    function hacer(accion, datos) {
        if (!oficio) return false
        error = String(oficio.hacer(accion, datos || {}) || "")
        return error === ""
    }
    function sinTildes(s) { return String(s || "").toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "") }
    function abrirCanto(c) {
        error = ""
        ficha = { que: "canto", id: c ? c.id : "" }
        cTitulo.text = c ? c.titulo : buscar.text; cAutor.text = c ? c.autor : ""; cLicencia.text = c ? c.licencia : ""
        cLetra.text = c ? c.letra : ""; cEstribillo.checked = c ? c.estribilloSiempre : true; cPublicar.checked = c ? c.publicarLetra : false
        cTitulo.forceActiveFocus()
    }
    function abrirItem(it, tipo) {
        error = ""
        ficha = { que: "item", id: it ? it.id : "", tipo: it ? it.tipo : tipo }
        iTitulo.text = it ? it.titulo : ""; iCita.text = it ? it.cita : ""; iFuente.text = it ? it.fuente : ""; iQuien.text = it ? it.quien : ""
        iTexto.text = it ? (it.partes || []).map(p => p.texto).join("\n") : ""
        iQuieto.checked = it ? it.quieto : false; iPublicar.checked = it ? it.publicarLetra : false
        ficha.textoAntes = iTexto.text
        iTitulo.forceActiveFocus()
    }
    function guardarCanto(sumar) {
        const d = { titulo: cTitulo.text.trim(), autor: cAutor.text.trim(), licencia: cLicencia.text.trim(), letra: cLetra.text,
                    estribilloSiempre: cEstribillo.checked, publicarLetra: cPublicar.checked, agregar: sumar }
        if (ficha.id) d.id = ficha.id
        if (hacer("ponerCanto", d)) { ficha = null; buscar.clear() }
    }
    function guardarItem() {
        const d = { titulo: iTitulo.text.trim(), quieto: iQuieto.checked }
        if (ficha.tipo === "lectura") {
            Object.assign(d, { cita: iCita.text.trim(), fuente: iFuente.text.trim(), quien: iQuien.text.trim(), publicarLetra: iPublicar.checked })
            // Sin tocar el texto no se manda: repartirlo de nuevo cambiaría los cortes.
            if (!ficha.id || iTexto.text !== ficha.textoAntes) d.texto = iTexto.text
        }
        if (ficha.id) d.id = ficha.id; else d.tipo = ficha.tipo
        if (hacer(ficha.id ? "cambiar" : "agregar", d)) ficha = null
    }

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 13 } }
    component Subtitulo: Text { Layout.fillWidth: true; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
    component Escrito: TextField { Layout.fillWidth: true; font { family: Theme.font; pixelSize: 15 } }
    component Parrafo: ScrollView {
        property alias text: area.text
        property alias placeholderText: area.placeholderText
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 120
        TextArea { id: area; wrapMode: TextArea.Wrap; font { family: Theme.font; pixelSize: 15 } }
    }

    Text {
        anchors.centerIn: parent
        visible: !pc.oficio
        width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
        text: qsTr("Los cantos no están en esta versión.")
        color: Theme.textDim; font.pixelSize: 14
    }

    RowLayout {
        visible: !!pc.oficio && pc.ficha === null
        anchors { fill: parent; margins: 14 }
        spacing: 18

        // --- Los guardados ---------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
            spacing: 8
            Subtitulo { text: qsTr("Cantos guardados") }
            RowLayout {
                Layout.fillWidth: true
                Escrito { id: buscar; placeholderText: qsTr("Buscar por título, autor o un pedazo de la letra"); Accessible.name: placeholderText }
                GlassButton { text: qsTr("Canto nuevo"); active: true; onClicked: pc.abrirCanto(null) }
            }
            ListView {
                id: guardados
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                model: {
                    const q = pc.sinTildes(buscar.text).trim()
                    return pc.biblioteca.filter(c => q === "" || pc.sinTildes(c.titulo + " " + c.autor + " " + c.letra).includes(q))
                                        .sort((a, b) => a.titulo.localeCompare(b.titulo))
                }
                Rotulo {
                    visible: guardados.count === 0
                    width: guardados.width
                    text: pc.biblioteca.length === 0 ? qsTr("Pegá acá las letras que cantan siempre. Se cargan una vez y sirven para todas las semanas.")
                                                     : qsTr("Ningún canto guardado dice eso.")
                }
                delegate: Rectangle {
                    id: canto
                    required property var modelData
                    width: guardados.width; height: 52; radius: Theme.redondeo(10)
                    color: Theme.velo(0.05)
                    RowLayout {
                        anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                        spacing: 6
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 0
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: canto.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""
                                text: [canto.modelData.autor, String(canto.modelData.letra || "").trim() === "" ? qsTr("sin letra") : ""].filter(x => !!x).join(" · ")
                                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                            }
                        }
                        GlassButton { text: qsTr("Editar"); aire: 20; onClicked: pc.abrirCanto(canto.modelData) }
                        GlassButton { text: qsTr("Sumar a hoy"); aire: 20; onClicked: pc.hacer("agregar", { canto: canto.modelData.id }) }
                    }
                }
            }
        }

        // --- Lo de hoy -------------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
            spacing: 8
            Subtitulo { text: qsTr("El orden de hoy") }
            RowLayout {
                spacing: 8
                GlassButton { text: qsTr("Sumar una lectura"); onClicked: pc.abrirItem(null, "lectura") }
                GlassButton { text: qsTr("Sumar un momento"); onClicked: pc.abrirItem(null, "momento") }
                // Al repetir la celebración de otra semana queda marcado por dónde iba.
                GlassButton { text: qsTr("Volver al principio"); visible: !!pc.vista.actual; onClicked: pc.hacer("reiniciar") }
            }
            ListView {
                id: hoy
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                model: pc.orden
                Rotulo {
                    visible: hoy.count === 0
                    width: hoy.width
                    text: qsTr("Sumá los cantos, las lecturas y los momentos en el orden en que van. Un momento puede ser un saludo, una oración o un silencio.")
                }
                delegate: Rectangle {
                    id: fila
                    required property var modelData
                    required property int index
                    width: hoy.width; height: 52; radius: Theme.redondeo(10)
                    color: Theme.velo(0.05)
                    RowLayout {
                        anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                        spacing: 4
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 0
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: (fila.index + 1) + ". " + fila.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight
                                text: [fila.modelData.tipo === "canto" ? qsTr("Canto") : fila.modelData.tipo === "lectura" ? qsTr("Lectura") : qsTr("Momento"),
                                       fila.modelData.cita, fila.modelData.quien, fila.modelData.quieto ? qsTr("en silencio") : ""].filter(x => !!x).join(" · ")
                                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                            }
                        }
                        GlassButton { compact: true; text: "↑"; Accessible.name: qsTr("Subir"); enabled: fila.index > 0
                                      onClicked: pc.hacer("mover", { id: fila.modelData.id, antes: pc.orden[fila.index - 1].id }) }
                        GlassButton { compact: true; text: "↓"; Accessible.name: qsTr("Bajar"); enabled: fila.index < pc.orden.length - 1
                                      onClicked: pc.hacer("mover", { id: fila.modelData.id, antes: fila.index + 2 < pc.orden.length ? pc.orden[fila.index + 2].id : "" }) }
                        GlassButton { compact: true; text: qsTr("Editar")
                                      onClicked: {
                                          const c = fila.modelData.tipo === "canto" ? pc.biblioteca.find(x => x.id === fila.modelData.canto) : null
                                          if (c) pc.abrirCanto(c); else pc.abrirItem(fila.modelData, fila.modelData.tipo)
                                      } }
                        GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Quitar de hoy"); onClicked: pc.hacer("quitar", { id: fila.modelData.id }) }
                    }
                }
            }
            Rotulo {
                visible: pc.avisos.sinLetra.length > 0
                color: Theme.warn
                text: qsTr("Sin letra cargada: %1").arg(pc.avisos.sinLetra.join(", "))
            }
            Rotulo {
                visible: pc.avisos.sinLicencia.length > 0
                text: qsTr("Sin permiso anotado: %1. Si el canto tiene dueño, YouTube o Facebook pueden silenciar o cortar la transmisión.").arg(pc.avisos.sinLicencia.join(", "))
            }
            Rotulo { visible: pc.error !== ""; color: Theme.live; text: pc.error }
        }
    }

    // --- Un canto ----------------------------------------------------------------------------------
    RowLayout {
        visible: pc.ficha !== null && pc.ficha.que === "canto"
        anchors { fill: parent; margins: 14 }
        spacing: 18
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 3
            Subtitulo { text: qsTr("La letra") }
            Rotulo { text: qsTr("Pegala entera, con un renglón vacío entre estrofas. Escribí «Estribillo:» arriba del estribillo.") }
            Parrafo { id: cLetra }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 2
            spacing: 6
            Rotulo { text: qsTr("Título") }
            Escrito { id: cTitulo; Accessible.name: qsTr("Título") }
            Rotulo { text: qsTr("Autor") }
            Escrito { id: cAutor; Accessible.name: qsTr("Autor") }
            Rotulo { text: qsTr("Permiso para cantarlo y transmitirlo") }
            Escrito { id: cLicencia; Accessible.name: qsTr("Permiso para cantarlo y transmitirlo"); placeholderText: qsTr("Dominio público, número de licencia, propio…") }
            CheckBox { id: cEstribillo; Layout.fillWidth: true; text: qsTr("Repetir el estribillo después de cada estrofa") }
            CheckBox { id: cPublicar; Layout.fillWidth: true; text: qsTr("Mostrar la letra en la página") }
            Rotulo { text: qsTr("Mostrala en la página solo si el canto no tiene dueño o tienen permiso. Sin tildar, en la página sale el título.") }
            Rotulo { visible: pc.error !== ""; color: Theme.live; text: pc.error }
            Item { Layout.fillHeight: true }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { text: qsTr("Guardar y sumar a hoy"); visible: !!pc.ficha && !pc.ficha.id; active: true; enabled: cTitulo.text.trim() !== ""; onClicked: pc.guardarCanto(true) }
                GlassButton { text: qsTr("Guardar"); active: !!pc.ficha && !!pc.ficha.id; enabled: cTitulo.text.trim() !== ""; onClicked: pc.guardarCanto(false) }
                GlassButton { text: qsTr("Cancelar"); onClicked: { pc.ficha = null; pc.error = "" } }
                GlassButton { text: qsTr("Borrar el canto"); visible: !!pc.ficha && !!pc.ficha.id; onClicked: if (pc.hacer("quitarCanto", { id: pc.ficha.id })) pc.ficha = null }
            }
        }
    }

    // --- Una lectura o un momento --------------------------------------------------------------------
    RowLayout {
        id: hojaItem
        visible: pc.ficha !== null && pc.ficha.que === "item"
        readonly property bool lectura: pc.ficha !== null && pc.ficha.tipo === "lectura"
        anchors { fill: parent; margins: 14 }
        spacing: 18
        ColumnLayout {
            visible: hojaItem.lectura
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 3
            Subtitulo { text: qsTr("El texto") }
            Rotulo { text: qsTr("Pegalo del libro o la traducción que usan ustedes. Si queda vacío, en pantalla sale solo quién lee y qué.") }
            Parrafo { id: iTexto }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 2
            spacing: 6
            Rotulo { text: hojaItem.lectura ? qsTr("Qué se lee") : qsTr("Qué pasa en este momento") }
            Escrito { id: iTitulo; Accessible.name: qsTr("Título"); placeholderText: hojaItem.lectura ? qsTr("Primera lectura, salmo, texto del día…") : qsTr("Bienvenida, oración, entrega de anillos…") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Cita") }
            Escrito { id: iCita; visible: hojaItem.lectura; Accessible.name: qsTr("Cita"); placeholderText: qsTr("Como la escriben ustedes") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Libro o traducción") }
            Escrito { id: iFuente; visible: hojaItem.lectura; Accessible.name: qsTr("Libro o traducción") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Quién lee") }
            Escrito { id: iQuien; visible: hojaItem.lectura; Accessible.name: qsTr("Quién lee") }
            CheckBox { id: iPublicar; visible: hojaItem.lectura; Layout.fillWidth: true; text: qsTr("Mostrar el texto en la página") }
            CheckBox { id: iQuieto; Layout.fillWidth: true; text: qsTr("Es un momento de silencio") }
            Rotulo { visible: iQuieto.checked; text: qsTr("Al llegar acá, la pantalla queda limpia y los avisos de la computadora se callan hasta que toques «Silencio».") }
            Rotulo { visible: pc.error !== ""; color: Theme.live; text: pc.error }
            Item { Layout.fillHeight: true }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { text: qsTr("Guardar"); active: true; enabled: iTitulo.text.trim() !== ""; onClicked: pc.guardarItem() }
                GlassButton { text: qsTr("Cancelar"); onClicked: { pc.ficha = null; pc.error = "" } }
            }
        }
    }
}

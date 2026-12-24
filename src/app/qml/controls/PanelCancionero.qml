// Lo que se canta, se lee y se hace hoy, y los cantos guardados para todas las semanas.
// Una letra se pega entera: se corta sola en cada renglón vacío y «Estribillo:» marca la parte que
// se repite (oficio/Cancionero). En la celebración se pasan desde interfaces/trabajo/Letras.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Item {
    id: pc
    readonly property Rutas rutas: Rutas { }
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
    readonly property var trae: vista.traer || null
    /// «Canto 9» antes que «Canto 10».
    function clave(s) { return sinTildes(s).replace(/\d+/g, n => n.padStart(6, "0")) }
    /// Escribe el archivo en la carpeta de la celebración y lo abre, para imprimirlo o mandarlo.
    function sacarArchivo(cual) {
        const r = oficio.guardarArchivo(cual)
        if (r) Qt.openUrlExternally(pc.rutas.url(r))
        Studio.notify(r ? qsTr("Quedó en %1").arg(r) : qsTr("No se pudo guardar."), r ? "ok" : "error")
    }
    function sumarAHoy(c) {
        if (!hacer("agregar", { canto: c.id })) return
        hoy.positionViewAtEnd()
        Studio.notify(qsTr("«%1» quedó al final de hoy.").arg(c.titulo), "ok")
    }
    FolderDialog { id: elegirCarpeta; title: qsTr("La carpeta con los cantos"); onAccepted: pc.hacer("traer", { carpeta: pc.rutas.ruta(selectedFolder), sinDeshacer: true }) }
    function sinTildes(s) { return String(s || "").toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "") }
    /// `it`: el canto como está en el orden de hoy, si se abrió desde ahí (lo de hoy se elige aparte).
    function abrirCanto(c, clase, it) {
        error = ""
        if (oficio) oficio.hacer("muestra", { sinDeshacer: true })
        ficha = { que: "canto", id: c ? c.id : "", clase: c ? c.clase || "canto" : clase || "canto", item: it ? it.id : "" }
        cNoSale.checked = it ? it.noSale === true : false
        cCita.text = c ? c.cita || "" : ""; cSoloSala.checked = c ? c.soloSala === true : false
        cTitulo.text = c ? c.titulo : buscar.text; cAutor.text = c ? c.autor : ""; cLicencia.text = c ? c.licencia : ""
        cLetra.text = c ? c.letra : ""; cEstribillo.checked = c ? c.estribilloSiempre : true; cPublicar.checked = c ? c.publicarLetra : false
        cTitulo.forceActiveFocus()
    }
    function abrirItem(it, tipo) {
        error = ""
        ficha = { que: "item", id: it ? it.id : "", tipo: it ? it.tipo : tipo }
        iTitulo.text = it ? it.titulo : ""; iCita.text = it ? it.cita : ""; iFuente.text = it ? it.fuente : ""; iQuien.text = it ? it.quien : ""
        iTexto.text = it ? (it.partes || []).map(p => p.texto).join("\n") : ""
        iQuieto.checked = it ? it.quieto : false; iNoSale.checked = it ? it.noSale === true : false; iPublicar.checked = it ? it.publicarLetra : false
        ficha.textoAntes = iTexto.text
        iTitulo.forceActiveFocus()
    }
    function guardarCanto(sumar) {
        const d = { titulo: cTitulo.text.trim(), autor: cAutor.text.trim(), licencia: cLicencia.text.trim(), letra: cLetra.text,
                    estribilloSiempre: cEstribillo.checked, publicarLetra: cPublicar.checked, soloSala: cSoloSala.checked, clase: ficha.clase, cita: cCita.text.trim(), agregar: sumar }
        if (ficha.id) d.id = ficha.id
        // Que hoy no se transmita es de esta celebración, no del canto guardado.
        const it = ficha.item ? orden.find(x => x.id === ficha.item) : null
        if (it && (it.noSale === true) !== cNoSale.checked && !hacer("cambiar", { id: it.id, noSale: cNoSale.checked })) return
        if (hacer("ponerCanto", d)) { ficha = null; buscar.clear() }
    }
    /// El canto que se abrió está en pantalla ahora: corregirlo cambia lo que se ve.
    readonly property bool cantoEnPantalla: {
        if (!ficha || ficha.que !== "canto" || !ficha.id || !vista.actual || vista.visible !== true) return false
        const it = orden.find(x => x.id === vista.actual.item)
        return !!it && it.canto === ficha.id
    }
    function guardarItem() {
        const d = { titulo: iTitulo.text.trim(), quieto: iQuieto.checked, noSale: iNoSale.checked }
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
            Flow {
                Layout.fillWidth: true; spacing: 8
                GlassButton { text: qsTr("Oración o texto nuevo"); onClicked: pc.abrirCanto(null, "texto") }
                GlassButton { text: qsTr("Traer cantos"); onClicked: elegirCarpeta.open() }
                GlassButton { text: qsTr("Lo que se cantó"); visible: pc.biblioteca.some(c => (c.cantado || []).length > 0); onClicked: pc.sacarArchivo("cantado") }
            }
            // Qué cuenta para el informe del permiso, y cómo dejar afuera un ensayo.
            CheckBox {
                Layout.fillWidth: true
                text: qsTr("Ahora es un ensayo")
                checked: pc.vista.ensayo === true
                onToggled: pc.hacer("ensayo", { si: checked, sinDeshacer: true })
            }
            Rotulo { text: pc.vista.ensayo === true ? qsTr("Lo que se muestre no cuenta para «Lo que se cantó». Destildalo antes de la celebración.")
                                                    : qsTr("«Lo que se cantó» anota cada canto que se muestra, en la sala o en las casas. Para probar las letras sin que cuente, tildá «Ahora es un ensayo».") }
            // Lo que se encontró en la carpeta, antes de guardar nada.
            Rectangle {
                visible: pc.trae !== null
                Layout.fillWidth: true
                implicitHeight: resumen.implicitHeight + 24; radius: Theme.redondeo(12)
                color: Theme.velo(0.07)
                ColumnLayout {
                    id: resumen
                    readonly property var t: pc.trae || ({ entran: [], estaban: [], sinEstribillo: [], vacios: [] })
                    function algunos(l) { return l.slice(0, 5).join(", ") + (l.length > 5 ? "…" : "") }
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 4
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: resumen.t.listo ? qsTr("Cantos guardados: %1").arg(resumen.t.entran.length) : qsTr("Cantos para guardar: %1").arg(resumen.t.entran.length)
                        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                    }
                    Rotulo { visible: resumen.t.estaban.length > 0; text: qsTr("Ya estaban (%1): %2").arg(resumen.t.estaban.length).arg(resumen.algunos(resumen.t.estaban)) }
                    Rotulo { visible: resumen.t.sinEstribillo.length > 0; text: qsTr("Sin estribillo marcado (%1): %2").arg(resumen.t.sinEstribillo.length).arg(resumen.algunos(resumen.t.sinEstribillo)) }
                    Rotulo { visible: resumen.t.vacios.length > 0; text: qsTr("Sin letra, no entran (%1): %2").arg(resumen.t.vacios.length).arg(resumen.algunos(resumen.t.vacios)) }
                    CheckBox { id: tSoloSala; visible: !resumen.t.listo && resumen.t.entran.length > 0; Layout.fillWidth: true; text: qsTr("La letra de todos, solo en la sala") }
                    Rotulo { visible: tSoloSala.visible; text: qsTr("Tildalo si no tienen permiso para transmitir letras. Después se cambia en cada canto.") }
                    Flow {
                        Layout.fillWidth: true; Layout.topMargin: 4; spacing: 8
                        GlassButton { visible: !resumen.t.listo && resumen.t.entran.length > 0; active: true; text: qsTr("Guardarlos"); onClicked: pc.hacer("traer", { carpeta: resumen.t.carpeta, guardar: true, soloSala: tSoloSala.checked, sinDeshacer: true }) }
                        GlassButton { text: resumen.t.listo ? qsTr("Listo") : qsTr("Cancelar"); onClicked: pc.hacer("traer", { sinDeshacer: true }) }
                    }
                }
            }
            ListView {
                id: guardados
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                model: {
                    const q = pc.sinTildes(buscar.text).trim()
                    return pc.biblioteca.filter(c => q === "" || pc.sinTildes(c.titulo + " " + c.autor + " " + c.letra).includes(q))
                                        .sort((a, b) => pc.clave(a.titulo).localeCompare(pc.clave(b.titulo)))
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
                                text: [canto.modelData.clase === "texto" ? qsTr("texto") : "", canto.modelData.cita, canto.modelData.autor, String(canto.modelData.letra || "").trim() === "" ? qsTr("sin letra") : ""].filter(x => !!x).join(" · ")
                                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                            }
                        }
                        GlassButton { text: qsTr("Editar"); aire: 20; onClicked: pc.abrirCanto(canto.modelData) }
                        GlassButton { text: qsTr("Sumar a hoy"); aire: 20; onClicked: pc.sumarAHoy(canto.modelData) }
                    }
                }
            }
        }

        // --- Lo de hoy -------------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
            spacing: 8
            Subtitulo { text: qsTr("El orden de hoy") }
            Flow {
                Layout.fillWidth: true; spacing: 8
                GlassButton { text: qsTr("Sumar una lectura"); onClicked: pc.abrirItem(null, "lectura") }
                GlassButton { text: qsTr("Sumar un momento"); onClicked: pc.abrirItem(null, "momento") }
                // Al repetir la celebración de otra semana queda marcado por dónde iba.
                GlassButton { text: qsTr("Volver al principio"); visible: !!pc.vista.actual; onClicked: pc.hacer("reiniciar") }
                BotonDeshacer { }
                GlassButton { text: qsTr("Hoja del día"); visible: pc.orden.length > 0; onClicked: hojas.popup() }
                Menu {
                    id: hojas
                    MenuItem { text: qsTr("Con las lecturas y quién lee"); onTriggered: pc.sacarArchivo("hoja") }
                    MenuItem { text: qsTr("También con las letras"); onTriggered: pc.sacarArchivo("hoja-letras") }
                }
            }
            RowLayout {
                readonly property var deAntes: Array.from(pc.avisos.deAntes || [])
                visible: deAntes.length > 0
                Layout.fillWidth: true; spacing: 8
                Rotulo { color: Theme.warn; text: qsTr("Quedaron de la vez anterior: %1").arg(parent.deAntes.join(", ")) }
                GlassButton { text: qsTr("Son las de hoy"); onClicked: pc.hacer("confirmar") }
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
                                       fila.modelData.cita, fila.modelData.quien, fila.modelData.quieto ? qsTr("en silencio") : "",
                                       fila.modelData.noSale ? qsTr("no se transmite") : "", fila.modelData.soloSala ? qsTr("letra solo en la sala") : "",
                                       fila.modelData.deAntes ? qsTr("de la vez anterior") : ""].filter(x => !!x).join(" · ")
                                color: fila.modelData.deAntes ? Theme.warn : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                            }
                        }
                        GlassButton { compact: true; text: "↑"; Accessible.name: qsTr("Subir"); enabled: fila.index > 0
                                      onClicked: pc.hacer("mover", { id: fila.modelData.id, antes: pc.orden[fila.index - 1].id }) }
                        GlassButton { compact: true; text: "↓"; Accessible.name: qsTr("Bajar"); enabled: fila.index < pc.orden.length - 1
                                      onClicked: pc.hacer("mover", { id: fila.modelData.id, antes: fila.index + 2 < pc.orden.length ? pc.orden[fila.index + 2].id : "" }) }
                        GlassButton { compact: true; text: qsTr("Editar")
                                      onClicked: {
                                          // Un canto que vino de otra computadora no está guardado acá: se edita lo de hoy.
                                          const c = fila.modelData.tipo === "canto" && fila.modelData.canto ? pc.biblioteca.find(x => x.id === fila.modelData.canto) : null
                                          if (c) pc.abrirCanto(c, undefined, fila.modelData); else pc.abrirItem(fila.modelData, fila.modelData.tipo)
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
        id: hojaCanto
        visible: pc.ficha !== null && pc.ficha.que === "canto"
        readonly property bool esTexto: pc.ficha !== null && pc.ficha.clase === "texto"
        anchors { fill: parent; margins: 14 }
        spacing: 18
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 3
            Subtitulo { text: hojaCanto.esTexto ? qsTr("El texto") : qsTr("La letra") }
            Rotulo { visible: !hojaCanto.esTexto; text: qsTr("Pegala entera, con un renglón vacío entre estrofas. Escribí «Estribillo:» arriba del estribillo; donde se repite, alcanza con «Estribillo» solo.") }
            Parrafo { id: cLetra }
            GlassButton {
                text: pc.vista.muestra ? qsTr("Cerrar cómo queda") : qsTr("Ver cómo queda en pantalla")
                enabled: cLetra.text.trim() !== ""
                onClicked: pc.vista.muestra ? pc.hacer("muestra", { sinDeshacer: true })
                                            : pc.hacer("muestra", { letra: cLetra.text, estribilloSiempre: cEstribillo.checked, clase: pc.ficha.clase, sinDeshacer: true })
            }
            // Cómo se corta la letra, pantalla por pantalla, antes de guardarla.
            ListView {
                id: muestra
                visible: !!pc.vista.muestra
                Layout.fillWidth: true; Layout.preferredHeight: 220
                clip: true; spacing: 4; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                model: pc.vista.muestra || []
                delegate: Rectangle {
                    id: lamina
                    required property var modelData
                    required property int index
                    width: muestra.width; height: cuerpoLamina.implicitHeight + 12; radius: Theme.redondeo(8)
                    color: Theme.velo(0.06)
                    Column {
                        id: cuerpoLamina
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 6; leftMargin: 10 }
                        Text {
                            text: (lamina.index + 1) + ". " + (lamina.modelData.clase === "estribillo" ? qsTr("Estribillo") : lamina.modelData.clase === "puente" ? qsTr("Puente")
                                  : lamina.modelData.clase === "precoro" ? qsTr("Pre-estribillo") : lamina.modelData.clase === "estrofa" ? qsTr("Estrofa %1").arg(lamina.modelData.numero || lamina.modelData.estrofa) : "")
                            color: Theme.textDim; font { family: Theme.font; pixelSize: 12; weight: Font.Bold }
                        }
                        Text { width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: lamina.modelData.texto; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 2
            spacing: 6
            Rotulo { text: qsTr("Título") }
            Escrito { id: cTitulo; Accessible.name: qsTr("Título") }
            Rotulo { text: qsTr("Autor") }
            Escrito { id: cAutor; Accessible.name: qsTr("Autor") }
            Rotulo { visible: hojaCanto.esTexto; text: qsTr("Cita") }
            Escrito { id: cCita; visible: hojaCanto.esTexto; Accessible.name: qsTr("Cita"); placeholderText: qsTr("Como la escriben ustedes") }
            Rotulo { text: hojaCanto.esTexto ? qsTr("Permiso para mostrarlo") : qsTr("Permiso para cantarlo y transmitirlo") }
            Escrito { id: cLicencia; Accessible.name: qsTr("Permiso para cantarlo y transmitirlo"); placeholderText: qsTr("Dominio público, número de licencia, propio…") }
            CheckBox { id: cEstribillo; visible: !hojaCanto.esTexto; Layout.fillWidth: true; text: qsTr("Repetir el estribillo después de cada estrofa") }
            CheckBox { id: cPublicar; enabled: !cSoloSala.checked; Layout.fillWidth: true; text: hojaCanto.esTexto ? qsTr("Mostrar el texto en la página") : qsTr("Mostrar la letra en la página") }
            CheckBox { id: cSoloSala; onCheckedChanged: if (checked) cPublicar.checked = false; Layout.fillWidth: true; text: hojaCanto.esTexto ? qsTr("El texto se ve solo en la sala, no en la transmisión ni en la página") : qsTr("La letra se ve solo en la sala, no en la transmisión ni en la página") }
            Rotulo { text: qsTr("Mostrala en la página solo si el canto no tiene dueño o tienen permiso. Sin tildar, en la página sale el título.") }
            CheckBox { id: cNoSale; visible: !!pc.ficha && !!pc.ficha.item; Layout.fillWidth: true; text: qsTr("Hoy no se transmite") }
            Rotulo { visible: cNoSale.visible && cNoSale.checked; text: qsTr("Solo en esta celebración: al llegar se tapan la imagen y el sonido para las casas, y en la página sale sin el título.") }
            Rotulo { visible: pc.cantoEnPantalla; color: Theme.warn; text: qsTr("Este canto está en pantalla. Al guardar, la letra cambia ahí mismo y sigue en la misma estrofa.") }
            Rotulo { visible: pc.error !== ""; color: Theme.live; text: pc.error }
            Item { Layout.fillHeight: true }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { text: qsTr("Guardar y sumar a hoy"); visible: !!pc.ficha && !pc.ficha.id; active: true; enabled: cTitulo.text.trim() !== ""; onClicked: pc.guardarCanto(true) }
                GlassButton { text: qsTr("Guardar"); active: !!pc.ficha && !!pc.ficha.id; enabled: cTitulo.text.trim() !== ""; onClicked: pc.guardarCanto(false) }
                GlassButton { text: qsTr("Cancelar"); onClicked: { pc.hacer("muestra", { sinDeshacer: true }); pc.ficha = null; pc.error = "" } }
                GlassButton { text: hojaCanto.esTexto ? qsTr("Borrar el texto") : qsTr("Borrar el canto"); visible: !!pc.ficha && !!pc.ficha.id
                              onClicked: ApplicationWindow.window.confirm({
                                  title: qsTr("¿Borrar «%1»?").arg(cTitulo.text),
                                  text: qsTr("Se borra de los guardados de todas las semanas. En el orden de hoy queda."),
                                  accept: qsTr("Borrar"), reject: qsTr("Cancelar"),
                                  action: () => { if (pc.hacer("quitarCanto", { id: pc.ficha.id })) pc.ficha = null } }) }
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
            Rotulo { text: hojaItem.lectura ? qsTr("Qué se lee") : !!pc.ficha && pc.ficha.tipo === "canto" ? qsTr("Canto de otra computadora: lo de hoy se cambia acá") : qsTr("Qué pasa en este momento") }
            Escrito { id: iTitulo; Accessible.name: qsTr("Título"); placeholderText: hojaItem.lectura ? qsTr("Primera lectura, salmo, texto del día…") : qsTr("Bienvenida, oración, entrega de anillos…") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Cita") }
            Escrito { id: iCita; visible: hojaItem.lectura; Accessible.name: qsTr("Cita"); placeholderText: qsTr("Como la escriben ustedes") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Libro o traducción") }
            Escrito { id: iFuente; visible: hojaItem.lectura; Accessible.name: qsTr("Libro o traducción") }
            Rotulo { visible: hojaItem.lectura; text: qsTr("Quién lee") }
            Escrito { id: iQuien; visible: hojaItem.lectura; Accessible.name: qsTr("Quién lee") }
            CheckBox { id: iPublicar; visible: hojaItem.lectura; Layout.fillWidth: true; text: qsTr("Mostrar el texto en la página") }
            CheckBox { id: iQuieto; visible: !!pc.ficha && pc.ficha.tipo !== "canto"; Layout.fillWidth: true; text: qsTr("Es un momento de silencio") }
            Rotulo { visible: iQuieto.checked; text: qsTr("Al llegar acá, la pantalla queda limpia y los avisos del programa se callan hasta que toques «Silencio».") }
            CheckBox { id: iNoSale; Layout.fillWidth: true; text: qsTr("No se transmite") }
            Rotulo { visible: iNoSale.checked; text: qsTr("Al llegar acá se tapan la imagen y el sonido para las casas, y tampoco queda en la grabación. Vuelve cuando toques «Volver a mostrar». En la página no sale el título: dice «Un momento que no se transmite».") }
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

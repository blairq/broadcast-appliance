// Lo que la ventana de las celebraciones hace sin que nadie lo pida. No se ve nada.
//  - Una celebración repetida de otra semana, al abrirse, toma su nombre, su fecha y vuelve al principio
//    del orden (la pide PanelCelebraciones, que la deja anotada en equipo.iglesias.repetida).
//  - Cuando el cancionero dice `tapado` tapa la imagen y el sonido para las casas, y los devuelve cuando deja de
//    decirlo o cuando ya no sale ni se graba nada: si no, la semana que viene arrancaría en negro.
//  - «Deshacer» vuelve la letra y nada más: no destapa a las casas ni cambia los colores del proyector.
//  - La letra de la sala con el tema «Como el programa» toma los colores de la ventana, también al cambiarlos.
//  - Cómo se ve la sala y en qué monitor vale para todas las celebraciones de esta computadora.
//  - Anota dónde empieza cada archivo de la grabación, que se parte en varios: de ahí salen los videos.
import QtQuick
import BA

Item {
    id: ce
    visible: false
    readonly property var guion: Studio.evento.guionVm
    readonly property string abierto: guion.abierto
    readonly property bool saleAlgo: Studio.aire.transmitiendo || Studio.aire.recording || Studio.aire.reconnecting

    function estrenar() {
        const nota = String(Studio.uiValor("equipo.iglesias.repetida", ""))
        if (nota === "" || abierto === "") return
        let n = null
        try { n = JSON.parse(nota) } catch (e) { }
        if (n && n.proyecto !== Studio.configuraciones.activa) return
        // Primero se borra la nota: cambiar el nombre puede avisar otra vez que se abrió.
        Studio.uiGuardar("equipo.iglesias.repetida", "")
        if (!n) return
        guion.setNombre(n.nombre)
        if (n.fecha) guion.setFecha(n.fecha)
        if (n.inicio) guion.setInicio(n.inicio)
        guion.guardar()
        if (Studio.oficio) Studio.oficio.hacer("estrenar", { sinDeshacer: true })
        Studio.notify(qsTr("Quedó como la anterior, desde el principio. En «Música» están marcadas las lecturas para cambiar."), "ok")
    }
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property bool tapado: vista.tapado === true
    onTapadoChanged: Qt.callLater(fundir)
    /// Con una placa que solo saca este oficio; donde todavía no existe, un fundido a negro.
    property bool puesta: false
    function fundir() {
        if (puesta === tapado && !tapado) return
        puesta = tapado
        if (!Studio.salidas.placaDelOficioUi) Studio.salidas.ftbUi(tapado, 600, "bajar")
        else if (tapado) Studio.salidas.placaDelOficioUi(true, vista.viene && vista.viene.que === "fin" ? qsTr("Gracias por acompañarnos") : qsTr("Volvemos en unos minutos"),
                                                         qsTr("La celebración está tapada: se destapa con «Volver a mostrar»."))
        else Studio.salidas.placaDelOficioUi(false)
    }
    function destapar() { if (!saleAlgo && tapado) oficio.hacer("tapar", { si: false, sinDeshacer: true }) }

    // --- Lo que «deshacer» no toca ------------------------------------------------------------------
    property var queda: null
    function anotar() { queda = { tapado: vista.tapado, proyector: vista.proyector, sala: vista.sala, tramos: vista.tramos, marcas: vista.marcas } }
    Connections {
        target: ce.oficio
        function onCambioDatos(accion) {
            if (accion === "deshacer" && ce.queda) ce.oficio.hacer("reponer", Object.assign({ sinDeshacer: true }, ce.queda))
            ce.anotar()
            if (accion === "sala") ce.guardarSala()
        }
    }

    // --- La sala es una sola: vale para todas las celebraciones de esta computadora --------------------
    function guardarSala() {
        const s = Object.assign({}, sala)
        delete s.transmision // eso es de cada celebración
        Studio.uiGuardar("equipo.iglesias.sala", JSON.stringify(s))
    }
    function traerSala() {
        let s = null
        try { s = JSON.parse(String(Studio.uiValor("equipo.iglesias.sala", ""))) } catch (e) { }
        if (!s || !sala || Object.keys(s).every(k => s[k] === sala[k])) return
        oficio.hacer("sala", Object.assign({ sinDeshacer: true }, s))
    }
    PantallasDeSala { id: pantallas; onMonitoresChanged: Qt.callLater(pantallas.reponer) }

    // --- Los archivos de la grabación --------------------------------------------------------------------
    readonly property string archivo: Studio.emision && Studio.emision.grabacion ? Studio.emision.grabacion.archivo || "" : ""
    readonly property double grabaDesde: Studio.aire.grabaDesdeMs || 0
    function anotarArchivo() { if (oficio && archivo !== "" && grabaDesde > 0) oficio.hacer("tramo", { sinDeshacer: true }) }
    onArchivoChanged: Qt.callLater(anotarArchivo)
    onGrabaDesdeChanged: Qt.callLater(anotarArchivo)
    readonly property var pase: Studio.emision ? Studio.emision.remux || ({}) : ({})
    // Al terminar, el archivo puede pasar a MP4 y cambiar de nombre.
    onPaseChanged: if (oficio && pase.ok === true && pase.andando !== true && pase.destino) oficio.hacer("tramo", { antes: pase.archivo, archivo: pase.destino, sinDeshacer: true })

    readonly property var sala: vista.sala || null
    readonly property string temaDeSala: sala ? sala.tema : ""
    readonly property var colores: Theme.c ? { fondo: String(Theme.c.principal), letra: String(Theme.c.sobrePrincipal), acento: String(Theme.c.acento) } : null
    function vestirSala() {
        if (temaDeSala !== "programa" || !colores) return
        if (["fondo", "letra", "acento"].every(k => String(sala[k]) === colores[k])) return
        Studio.oficio.hacer("sala", Object.assign({ tema: "programa", sinDeshacer: true }, colores))
    }
    onTemaDeSalaChanged: Qt.callLater(vestirSala)
    onColoresChanged: Qt.callLater(vestirSala)
    // Después de que todos se enteren de que se abrió: estrenar le cambia el nombre.
    onAbiertoChanged: Qt.callLater(estrenar)
    onSaleAlgoChanged: destapar()
    Component.onCompleted: { traerSala(); anotar(); Qt.callLater(estrenar); destapar(); Qt.callLater(fundir) }
}

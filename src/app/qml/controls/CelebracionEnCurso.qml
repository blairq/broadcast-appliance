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
    /// Con una placa que solo saca este oficio.
    property bool puesta: false
    function fundir() {
        if (puesta === tapado && !tapado) return
        // Tapado durante la espera: las casas siguen viendo el texto de la espera («Ya empezamos»), no
        // «Volvemos en unos minutos», que todavía no empezó nada.
        const p = Studio.salidas ? Studio.salidas.placa || ({}) : ({})
        const espera = tapado && !puesta && p.placa === true && String(p.placa_texto || "") !== "" ? String(p.placa_texto) : ""
        puesta = tapado
        if (tapado) Studio.salidas.placaDelOficioUi(true, espera !== "" ? espera : vista.viene && vista.viene.que === "fin" ? qsTr("Gracias por acompañarnos") : qsTr("Volvemos en unos minutos"),
                                                    qsTr("La celebración está tapada: se destapa con «Volver a mostrar»."))
        else Studio.salidas.placaDelOficioUi(false)
    }
    /// Lo que se tapó para terminar vuelve solo cuando ya no sale nada. Una parte privada, no: si se cortó
    /// la transmisión en el medio, al volver tiene que seguir tapada.
    function destapar() { if (!saleAlgo && tapado && vista.alTerminar === true) oficio.hacer("tapar", { si: false, sinDeshacer: true }) }

    // --- Lo que «deshacer» no toca ------------------------------------------------------------------
    // Volver una estrofa no destapa a las casas: mostrar de nuevo lo decide una persona.
    property bool estabaTapado: false
    Connections {
        target: ce.oficio
        function onCambioDatos(accion) {
            if (accion === "deshacer" && ce.estabaTapado) ce.oficio.hacer("tapar", { si: true, sinDeshacer: true })
            ce.estabaTapado = ce.tapado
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
    /// Las escenas que van a un proyector o al coro, nunca a la transmisión.
    readonly property var deSala: Object.values(pantallas.escenas)
    PantallasDeSala { id: pantallas; onMonitoresChanged: Qt.callLater(pantallas.reponer) }

    // --- La grabación ------------------------------------------------------------------------------------
    // Si se corta y vuelve, sigue en otro archivo y los minutos se cuentan de nuevo.
    readonly property string archivo: Studio.emision && Studio.emision.grabacion ? Studio.emision.grabacion.archivo || "" : ""
    readonly property double grabaDesde: Studio.aire.grabaDesdeMs || 0
    function anotarArchivo() { if (oficio && archivo !== "" && grabaDesde > 0) oficio.hacer("tramo", { sinDeshacer: true }) }
    onArchivoChanged: Qt.callLater(anotarArchivo)
    onGrabaDesdeChanged: Qt.callLater(anotarArchivo)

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
    Component.onCompleted: { traerSala(); estabaTapado = tapado; Qt.callLater(estrenar); destapar(); Qt.callLater(fundir) }
}

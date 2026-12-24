// La ventana de un congreso, una charla, un panel, un webinar o un lanzamiento con público.
// Los pasos y el botón principal: la ventana es Guiada.qml y la agenda, oficio/Agenda.cpp.
import QtQuick
import QtQuick.Controls
import BA
import "trabajo"

Guiada {
    id: ventana
    readonly property var agenda: Studio.oficio.vista.privado || ({})
    readonly property var enCurso: agenda.enCurso || null
    function charla(id) { return (agenda.charlas || []).find(c => c.id === id) || null }
    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
        return !e
    }
    /// La sala que se está mirando en «Trabajo»: la que se transmite, salvo que se elija otra. Mirarla no
    /// cambia lo que sale.
    property var salaMirada: null
    readonly property var porSala: agenda.porSala || ({})
    readonly property var fila: salaMirada !== null && porSala[salaMirada] ? porSala[salaMirada] : enCurso
    readonly property bool variasSalas: Object.keys(porSala).length > 1
    function sale(c) { return !agenda.salaAlAire || c.sala === agenda.salaAlAire }

    // --- La pausa: lo que tapa y lo que silencia --------------------------------------------------------
    // La placa y la escena del programa tapan la imagen, no el sonido: al empezar una pausa en vivo se cierra
    // lo que está abierto y al empezar la charla se abre eso mismo, y vuelve la escena de antes. Lo que tapó
    // y cerró queda anotado con la agenda (`tapa`): una segunda pausa seguida no lo pisa, y si el programa se
    // cierra en el medio, al volver se sabe qué devolver.
    /// Se lee de la agenda cada vez: se anota en medio de un cambio de la agenda y la propiedad podría no estar al día.
    function tapaAhora() { return (Studio.oficio.vista.privado || {}).tapa || null }
    readonly property bool mudo: {
        let hay = false
        for (let i = 0; i < tiras.count; ++i) {
            const t = tiras.objectAt(i)
            if (!t) continue
            if (!t.muted) return false
            hay = true
        }
        return hay
    }
    Instantiator { id: tiras; model: Studio.mixer; delegate: QtObject { required property string name; required property bool muted } }
    function canales(abiertos) {
        const salen = []
        for (let i = 0; i < tiras.count; ++i) { const t = tiras.objectAt(i); if (t && (!abiertos || !t.muted)) salen.push(t.name) }
        return salen
    }
    function anotarTapa(t) { Studio.oficio.hacer("tapa", t ? Object.assign({ sinDeshacer: true }, t) : { quitar: true, sinDeshacer: true }) }
    /// Cierra lo que está abierto, y lo suma a lo que se abre al volver; o abre lo que cerró la pausa (si no
    /// se sabe qué, todo: lo pidió el operador con el botón).
    function silenciar(si) {
        const tapa = tapaAhora()
        const t = Object.assign({ escena: "", canales: [], placa: false }, tapa || {})
        if (!si) {
            const cuales = t.canales.length > 0 ? t.canales : canales(false)
            for (const n of cuales) Studio.mixer.setMuted(n, false)
            if (tapa) anotarTapa(Object.assign(t, { canales: [] }))
            return
        }
        const abiertas = canales(true)
        for (const n of abiertas) Studio.mixer.setMuted(n, true)
        anotarTapa(Object.assign(t, { canales: t.canales.concat(abiertas.filter(n => !t.canales.includes(n))) }))
    }

    // --- La pausa y la charla -----------------------------------------------------------------------
    /// Con el vivo andando, la imagen acompaña a la agenda: en la pausa va la escena del programa, si
    /// se la creó, o la placa con la hora de volver; al empezar una charla se vuelve a lo de antes.
    /// Nadie habla diez minutos detrás de una placa.
    readonly property string escenaPrograma: {
        const e = (agenda.pantalla || {}).escena || ""
        return escenas.includes(e) ? e : escenas.includes(qsTr("Programa")) ? qsTr("Programa") : ""
    }
    /// La cartelera, que dibuja el programa en la escena de la pausa y los rótulos. Con programa o auspiciantes
    /// tiene que estar andando: si alguien la apagó (o la plantilla vino sin ella), se prende. Si no anda, la
    /// pausa usa la placa: en vivo nunca una escena vacía.
    PluginPropio { id: cartelera; plugin: "cartelera"; nombre: qsTr("El programa en la imagen") }
    readonly property bool carteleraHace: (agenda.charlas || []).length > 0 || (agenda.auspiciantes || []).length > 0
    readonly property bool carteleraAnda: cartelera.corriendo
    function prenderCartelera() {
        if (!carteleraHace || cartelera.corriendo || !cartelera.disponible || !cartelera.vm) return
        const estado = cartelera.ficha ? cartelera.ficha.estado : ""
        if (estado !== "" && estado !== "apagado") return // arrancando, sin aprobar en vivo o caída: la pausa usa la placa
        if (!cartelera.ficha && !cartelera.vm.copiarEjemplo("cartelera", "cartelera")) return
        cartelera.vm.prender("cartelera", true)
    }
    /// La escena del programa, o la placa, está quieta a propósito: no es que se congeló la imagen. También
    /// si la ventana se volvió a abrir con la pausa ya tapada.
    readonly property bool pausaTapada: enVivo && !!tapaAhora() && !!enCurso && !!enCurso.actual && (charla(enCurso.actual) || {}).tipo === "pausa"
    onPausaTapadaChanged: Studio.alarmas.quietoAProposito("pausa", pausaTapada)
    Component.onDestruction: if (pausaTapada) Studio.alarmas.quietoAProposito("pausa", false)
    onCarteleraHaceChanged: Qt.callLater(prenderCartelera)
    /// Con varias salas y sin decir cuál se transmite, la pausa de una no le tapa ni le silencia el vivo a la otra.
    readonly property bool faltaSala: agenda.faltaSala === true
    function taparLaPausa(c) {
        if (!enVivo || faltaSala) return
        const tapa = tapaAhora()
        const t = Object.assign({ escena: "", canales: [], placa: false }, tapa || {})
        const abiertas = canales(true)
        for (const n of abiertas) Studio.mixer.setMuted(n, true)
        t.canales = t.canales.concat(abiertas.filter(n => !t.canales.includes(n)))
        if (escenaPrograma !== "" && carteleraAnda) {
            if (Studio.currentScene !== escenaPrograma) { if (!t.escena) t.escena = Studio.currentScene; Studio.escenas.takeScene(escenaPrograma) }
        } else if (!Studio.salidas.placa.placa) { // una placa puesta a mano queda como está, y la saca quien la puso
            const cola = (agenda.charlas || []).filter(x => x.dia === c.dia && x.sala === c.sala && x.estado === "pendiente")
            const despues = cola.find(x => x.inicioMs >= c.inicioMs) || null
            Studio.salidas.placaUi(true, despues ? qsTr("Volvemos a las %1").arg(despues.horaEstimada) : qsTr("Pausa"), "", 600)
            t.placa = true
        }
        anotarTapa(t)
        Studio.notify(qsTr("En la pausa no sale ni la imagen ni el sonido. Vuelven al empezar la charla."), "ok")
    }
    /// Vuelve lo que tapó y cerró la pausa: la escena de antes, solo la placa que puso ella y solo los
    /// canales que cerró (la música que estaba cerrada sigue cerrada).
    function salirDeLaPausa() {
        const t = tapaAhora()
        if (t) {
            if (t.placa && Studio.salidas.placa.placa) Studio.salidas.placaUi(false, "", "", 600)
            if (t.escena && Studio.currentScene === escenaPrograma) Studio.escenas.takeScene(t.escena)
            for (const n of t.canales || []) Studio.mixer.setMuted(n, false)
            anotarTapa(null)
        }
        Qt.callLater(() => { if (enVivo && mudo) Studio.notify(qsTr("El sonido está cerrado: abrilo en la agenda."), "warn") })
    }
    /// En qué idioma se habla, para los subtítulos: el de la charla en curso, que en el programa está escrito
    /// como lo escribió cada uno («Inglés», «English», «en»). "" = el del evento, o uno que no se reconoce.
    readonly property string idiomaDeLaCharla: {
        const c = agenda.enCurso && agenda.enCurso.actual ? charla(agenda.enCurso.actual) : null
        const dice = c && c.tipo !== "pausa" ? String(c.idioma || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim() : ""
        if (dice === "") return ""
        const de = { es: ["espanol", "castellano", "spanish"], en: ["ingles", "english"], pt: ["portugues", "portuguese"], fr: ["frances", "french", "francais"],
                     it: ["italiano", "italian"], de: ["aleman", "german", "deutsch"] }
        return Object.keys(de).find(k => dice === k || dice.startsWith(k + "-") || de[k].some(n => dice.startsWith(n))) || ""
    }
    function empezarLa(c) { hacer("empezar", { id: c.id }) }
    /// Deshace un «empezar» o un «terminar» tocado por error. A una charla que lleva rato se le pregunta:
    /// vuelve a empezar de cero, con el reloj y el video.
    function volverLa(c) {
        const lleva = c.estado === "actual" ? Math.floor((Reloj.ahora - c.empezoMs) / 60000) : 0
        if (lleva < 2) return hacer("volver", { id: c.id })
        confirm({ title: qsTr("¿Volver «%1» a pendiente?").arg(c.titulo),
                  text: qsTr("Lleva %n minuto(s). Si vuelve a pendiente, se pierde dónde empezó en la grabación y su reloj arranca de nuevo al empezarla.", "", lleva),
                  accept: qsTr("Volver a pendiente"), reject: qsTr("Cancelar"), peligro: true, action: () => hacer("volver", { id: c.id, seguro: true }) })
    }

    /// La que está en curso en la sala que se transmite, como la dejó la última vez que se miró. Se mira la
    /// agenda y no el botón: la charla también se empieza desde el teléfono del moderador o el asistente.
    property var acompanada: null
    function acompanar() {
        const id = agenda.enCurso ? agenda.enCurso.actual || "" : ""
        const antes = acompanada
        if (id === antes) return
        acompanada = id
        if (antes === null) return // recién abierto: la imagen queda como estaba
        const c = id ? charla(id) : null
        if (c) return alEmpezar(c)
        // Una pausa empezada por error se deshizo: vuelve lo que tapaba.
        const p = charla(antes)
        if (p && p.tipo === "pausa" && p.estado === "pendiente") salirDeLaPausa()
    }
    function alEmpezar(c) {
        // Sus láminas, desde la primera: también las que se ensayaron hasta el final.
        const pe = Studio.pdfEscena
        if (c.documento && pe && Array.from(pe.documentos).some(d => d.id === c.documento)) {
            if (pe.fuentes.length === 0) Studio.notify(qsTr("Sus láminas no se ven: falta una escena que las muestre. Creala en «Láminas»."), "warn")
            else if (pe.fuentes[0].documento !== c.documento || pe.fuentes[0].pagina !== 1) pe.elegir("", c.documento, 1)
        }
        if (c.tipo !== "pausa") {
            salirDeLaPausa()
            if (enVivo && !faltaSala && !c.publicarVideo && c.quien !== "" && !Studio.salidas.placa.placa)
                Studio.notify(qsTr("%1 no tiene permiso de video y está saliendo en vivo. En la agenda podés poner la placa.").arg(c.quien), "warn")
            return
        }
        taparLaPausa(c)
    }
    /// Si se sale en vivo con la pausa ya empezada, se tapa igual que si hubiera empezado en vivo.
    onEnVivoChanged: {
        if (!enVivo) return
        const c = enCurso && enCurso.actual ? charla(enCurso.actual) : null
        if (c && c.tipo === "pausa") taparLaPausa(c)
    }

    // La cartelera (plugins/cartelera) toma el tema de la ventana, salvo que se le elija uno; y con el nombre
    // del proyecto y la carpeta de la página, los papeles y los logos no se cargan dos veces.
    readonly property string proyecto: (Array.from(Studio.configuraciones.lista).find(p => p.activa) || { nombre: "" }).nombre
    readonly property string carpetaLogos: String((Studio.evento.webVm.web || {}).carpeta || "").split("\\").join("/")
    function avisar() {
        if ((agenda.charlas || []).length === 0) return
        const p = agenda.pantalla || {}
        if (tema && (p.temaVentana !== tema.id || p.carpetaLogos !== carpetaLogos)) hacer("pantalla", { temaVentana: tema.id, carpetaLogos: carpetaLogos, sinDeshacer: true })
        if ((agenda.papeles || {}).proyecto !== proyecto) hacer("papeles", { proyecto: proyecto, sinDeshacer: true })
    }
    /// Las láminas de quien dio permiso salen en la página: el permiso de la charla publica su documento, y
    /// sin permiso no sale (un documento de OurSummit nace privado). Lo hace el permiso, venga de la ficha,
    /// del asistente o de donde sea.
    readonly property var documentos: Studio.documentos ? Studio.documentos.lista : []
    function publicarLaminas() {
        const quiere = {}
        for (const c of agenda.charlas || []) if (c.documento) quiere[c.documento] = quiere[c.documento] === true || c.publicarDocumento === true
        for (const d of documentos) {
            if (quiere[d.id] === undefined || (d.publico !== false) === quiere[d.id]) continue
            Studio.documentos.editarUi(d.id, { publico: quiere[d.id] })
        }
    }
    onDocumentosChanged: publicarLaminas()
    onTemaChanged: avisar()
    /// Lo que la agenda pide al cambiar se hace después del cambio: escribir en ella desde acá adentro
    /// vuelve a cambiar `agenda` mientras se está calculando.
    function alCambiarLaAgenda() { avisar(); acompanar(); publicarLaminas() }
    onAgendaChanged: Qt.callLater(alCambiarLaAgenda)
    onCarpetaLogosChanged: avisar()

    // --- Los auspiciantes -----------------------------------------------------------------------------
    /// La escena que ve el público, para contar solo los logos: en vivo y sin una placa encima.
    readonly property bool enVivo: Studio.aire.transmitiendo
    readonly property string escenaVista: enVivo && !Studio.salidas.placa.placa ? Studio.currentScene : ""
    readonly property string escenasConLogo: (agenda.auspiciantes || []).map(a => (a.escena || "") + (a.logo ? "*" : "")).join("|") + (agenda.pantalla || {}).apoyo
    readonly property bool cuentan: (agenda.auspiciantes || []).some(a => a.escena || a.desdeMs > 0 || (a.logo && (agenda.pantalla || {}).apoyo))
    /// Al abrir, primero se cierra lo que quedó contando (el rato con el programa cerrado no se vio) y recién
    /// después se cuenta lo que está a la vista.
    property bool abierta: false
    function contarLogos() { if (abierta && cuentan) hacer("auspicio_escena", { escena: escenaVista, sinDeshacer: true }) }
    onEscenaVistaChanged: contarLogos()
    onEscenasConLogoChanged: contarLogos()
    Connections { target: ventana; function onEnVivoChanged() { if (!ventana.enVivo && ventana.cuentan) ventana.hacer("auspicio_corte", { sinDeshacer: true }) } }
    Component.onCompleted: {
        Qt.callLater(prenderCartelera)
        if (cuentan) hacer("auspicio_corte", { alAbrir: true, sinDeshacer: true })
        abierta = true
        contarLogos()
    }
    Timer { interval: 60000; repeat: true; running: ventana.cuentan; onTriggered: ventana.contarLogos() }

    // --- El pasador de láminas --------------------------------------------------------------------------
    // Manda las mismas teclas que en otros oficios tocan el botón grande. Acá pasan la lámina y nunca tocan
    // la agenda: el orador lo tiene en la mano en pleno vivo. Mientras no se escriba, el foco está en
    // `teclado`, que tiene `checkable` para que Trabajo.qml sepa que las teclas son suyas (`teclasLibres`).
    readonly property bool enTrabajo: !enInicio && !preparando
    function pasarLamina(d) {
        const cc = Studio.modulos.prendidos.carruseles ? Studio.carruseles : null
        if (cc && cc.enEscena !== "" && cc.laminas.length > 0) return cc.ir(Math.max(0, Math.min(cc.laminas.length - 1, cc.posicion + d)))
        // Solo las que se ven: el pasador en la mano del orador no mueve láminas que nadie está mirando.
        const pdf = Studio.pdfEscena ? Array.from(Studio.pdfEscena.fuentes).find(f => f.alAire) || null : null
        if (pdf && pdf.pagina + d >= 1 && pdf.pagina + d <= pdf.paginas) Studio.pdfEscena.paso(pdf.nombre, d)
    }
    signal escapar() ///< Esc con el foco en el pasador: lo que esté desplegado se cierra
    function teclaDelPasador(e) {
        if (e.key === Qt.Key_Escape) escapar()
        // Av Pág y Re Pág llegan acá cuando algo desplegado frena los atajos de abajo.
        const d = [Qt.Key_Space, Qt.Key_Right, Qt.Key_Down, Qt.Key_PageDown].includes(e.key) ? 1
                : [Qt.Key_Left, Qt.Key_Up, Qt.Key_PageUp].includes(e.key) ? -1 : 0
        if (d === 0 || !enTrabajo) return
        e.accepted = true
        if (!e.isAutoRepeat) pasarLamina(d)
    }
    function tomarTeclas() {
        const f = activeFocusItem
        if (!enTrabajo || f === teclado) return
        if (f && f.visible && (f.cursorPosition !== undefined || f.activeFocusOnTab || f.checkable !== undefined || f.currentIndex !== undefined)) return
        for (let p = f; p; p = p.parent) if (p === teclado.capa) return // una pregunta abierta
        teclado.forceActiveFocus()
    }
    /// Después de usar un campo o un desplegable: las teclas vuelven a pasar láminas.
    function volverAlPasador() { if (enTrabajo) teclado.forceActiveFocus() }
    onActiveFocusItemChanged: Qt.callLater(tomarTeclas)
    onEnTrabajoChanged: Qt.callLater(tomarTeclas)
    Item {
        id: teclado
        readonly property bool checkable: false
        readonly property Item capa: Overlay.overlay
        Keys.onPressed: (e) => ventana.teclaDelPasador(e)
    }
    // Estas dos no escriben nada: andan también con el cursor en un campo.
    Shortcut { sequence: "PgDown"; autoRepeat: false; enabled: ventana.enTrabajo; onActivated: ventana.pasarLamina(1) }
    Shortcut { sequence: "PgUp"; autoRepeat: false; enabled: ventana.enTrabajo; onActivated: ventana.pasarLamina(-1) }

    // --- Lo que se le pide desde el asistente ------------------------------------------------------------
    property double pedidoVisto: Date.now()
    readonly property var pedido: agenda.pedido || ({ que: "", ms: 0 })
    onPedidoChanged: {
        if (pedido.ms <= pedidoVisto) return
        pedidoVisto = pedido.ms
        if (pedido.que === "guardar_cuenta") {
            const r = Studio.oficio.guardarArchivo("auspiciantes")
            Studio.notify(r ? qsTr("La cuenta de los auspiciantes quedó en %1").arg(r) : qsTr("No se pudo guardar la cuenta de los auspiciantes."), r ? "ok" : "error")
        } else if (Studio.aire.recording) Studio.notify(qsTr("Dejá de grabar para separar los videos."), "warn")
        else separarVideos()
    }
    function separarVideos() {
        const de = id => (Studio.cortador.trabajos[id] || {}).estado
        const faltan = (agenda.charlas || []).filter(c => c.estado === "hecho" && c.tipo !== "pausa" && c.grabaArchivo && !c.separado && !["listo", "espera", "cortando"].includes(de(c.id)))
        for (const c of faltan) {
            const e = Studio.cortador.cortar(c.id, c.grabaArchivo, c.grabaDesdeSeg, c.grabaHastaSeg, c.quien ? c.titulo + " - " + c.quien : c.titulo)
            if (e) { Studio.notify(e, "error"); return }
        }
        if (faltan.length > 0) Studio.notify(qsTr("Separando %n video(s). Se ven en «Terminar».", "", faltan.length), "ok")
    }

    /// Empezar la que sigue o terminar la que está. Terminar se pregunta siempre, y un segundo toque enseguida no cuenta.
    property double ultimoToque: 0
    function unaVez(f) {
        if (Date.now() - ultimoToque < 2000) return
        ultimoToque = Date.now()
        f()
    }
    function botonPrincipal() {
        const pdf = Studio.pdfEscena && Studio.pdfEscena.fuentes.length > 0 ? Studio.pdfEscena.fuentes[0] : null
        const atras = pdf && pdf.pagina > 1 ? { texto: qsTr("Lámina anterior"), hace: () => Studio.pdfEscena.paso(pdf.nombre, -1) } : null
        const donde = variasSalas && fila ? "\n" + (fila.sala || qsTr("Sin sala")) : ""
        const actual = fila && fila.actual ? charla(fila.actual) : null
        if (actual) {
            const quedan = Math.floor((actual.terminaMs - Reloj.ahora) / 60000)
            return { texto: actual.tipo === "pausa" ? qsTr("Terminar la pausa") : qsTr("Terminar la charla"), icono: "■", activo: true, anterior: atras,
                     confirmar: (quedan >= 2 ? qsTr("¿Terminar «%1»? Le quedan %2 minutos.").arg(actual.titulo).arg(quedan) : qsTr("¿Terminar «%1»?").arg(actual.titulo)) + donde,
                     hace: () => unaVez(() => hacer("terminar", { id: actual.id })) }
        }
        const sigue = fila && fila.sigue ? charla(fila.sigue) : null
        if (sigue)
            return { texto: sigue.tipo === "pausa" ? qsTr("Empezar la pausa") : qsTr("Empezar la charla que sigue"), icono: "▶", activo: true, anterior: atras,
                     confirmar: sigue.inicioMs - Reloj.ahora > 15 * 60000 ? qsTr("«%1» está anunciada a las %2. ¿Empezarla ahora?").arg(sigue.titulo).arg(sigue.hora) + donde
                                : !sale(sigue) ? qsTr("¿Empezar «%1»? No es la sala que se transmite.").arg(sigue.titulo) + donde : "",
                     hace: () => unaVez(() => empezarLa(sigue)) }
        if (!conGuion) return { texto: qsTr("Cargar el programa"), icono: "→", activo: true, confirmar: "", hace: () => { paso = 0; preparando = true } }
        // Sin programa cargado y con guion, el guion.
        return { texto: conGuion && !enMarcha ? qsTr("Empezar el evento") : qsTr("Siguiente"), icono: "→", activo: true, confirmar: "", hace: () => avanzar() }
    }
    /// «Nombre, día 2, jueves 15 de mayo»: con dos días, dos vivos con el mismo título se confunden.
    readonly property string tituloDelVivo: {
        const dias = [...new Set((agenda.charlas || []).map(c => c.dia))].sort()
        const base = (agenda.papeles || {}).evento || proyecto
        const i = enCurso ? dias.indexOf(enCurso.dia) : -1
        if (dias.length < 2 || i < 0) return base
        return qsTr("%1, día %2, %3").arg(base).arg(i + 1).arg(new Date(dias[i] + "T12:00:00").toLocaleDateString(Qt.locale(), qsTr("dddd d 'de' MMMM")))
    }
    transmision: ({
        titulo: tituloDelVivo,
        falta: faltaSala ? qsTr("Hay varias salas: decí en la agenda cuál se transmite.") : "",
        espera: qsTr("Ya empezamos"), conEspera: true, grabar: true, calla: true,
        caras: true, // para los planos del público
        habla: idiomaDeLaCharla
    })
    inicio: ({
        arte: "Conferencias", ancha: false, letra: "Sora-Bold", texto: "Sora",
        temas: [
            { id: "escenario", nombre: qsTr("Escenario"),
              color: { fondo: "#05262c", tinta: "#eefafa", tenue: "#a5c6ca", principal: "#0a3d46", sobrePrincipal: "#eefafa",
                       acento: "#ff8fb1", sobreAcento: "#2a0714", tarjeta: "#0c3a42", linea: "#1e535c" } },
            { id: "auditorio", nombre: qsTr("Auditorio"),
              color: { fondo: "#fbfbfd", tinta: "#171c38", tenue: "#575d7a", principal: "#243170", sobrePrincipal: "#f3f5ff",
                       acento: "#ff8261", sobreAcento: "#2a0d05", tarjeta: "#f0f2fa", linea: "#d8dcee" } },
            { id: "neon", nombre: qsTr("Neón"),
              color: { fondo: "#0c0a16", tinta: "#f3f0ff", tenue: "#aaa3c8", principal: "#251a4d", sobrePrincipal: "#f4f0ff",
                       acento: "#5ef0c0", sobreAcento: "#05241a", tarjeta: "#171230", linea: "#332957" } },
            { id: "papel", nombre: qsTr("Papel"),
              color: { fondo: "#fdf8f0", tinta: "#22333b", tenue: "#5d6a70", principal: "#c4481f", sobrePrincipal: "#fff9f3",
                       acento: "#22333b", sobreAcento: "#fdf8f0", tarjeta: "#f7eddd", linea: "#e6d6bf" } }
        ],
        titulo: qsTr("¿Qué vas a presentar?"), bajada: qsTr("Oradores, láminas y preguntas del público, en orden."),
        empezar: qsTr("Empezar un evento"), guardados: qsTr("Tus eventos"), enBlanco: qsTr("Evento en blanco"),
        pedido: qsTr("Prepará un panel con tres invitados y 15 minutos de preguntas"),
        sugeridos: [qsTr("Repetí el último webinar"), qsTr("Escribí la bienvenida")],
        plantillas: {
            "conferencia": [qsTr("Charla con público"), qsTr("Oradores, láminas y preguntas")],
            "panel": [qsTr("Panel"), qsTr("Moderador, invitados y turnos")],
            "webinar": [qsTr("Webinar"), qsTr("Online, con inscriptos")],
            "lanzamiento": [qsTr("Lanzamiento"), qsTr("Video, anuncio y prensa")]
        }
    })
    trabajo: ({
        izquierda: ["Agenda"], centro: ["Programa", "Votacion", "Auspiciantes"], abajo: "Escenas", derecha: ["LaminasCharla", "Preguntas"],
        titulos: { Agenda: qsTr("Agenda"), LaminasCharla: qsTr("Láminas"), Votacion: qsTr("Encuesta"), Auspiciantes: qsTr("Auspiciantes"), Preguntas: qsTr("Preguntas del público") },
        empezar: qsTr("Empezar el evento"), seguir: qsTr("Siguiente"), principal: ventana.botonPrincipal, microfonos: true,
        pedido: qsTr("Avisale al orador que le quedan 5 minutos")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Cargá el programa y las presentaciones. Los horarios se corren solos cuando algo se atrasa."),
          piezas: [
            [ { que: "trabajo:AgendaArmar", titulo: qsTr("Programa"), alto: 3 },
              { que: "control:PanelDocumentos", titulo: qsTr("Presentaciones y documentos"), alto: 2 } ] ] },
        { titulo: qsTr("Difundir"),
          ayuda: qsTr("Generá la página del evento, abrí la inscripción y pasá el enlace."),
          piezas: [
            { que: "control:PanelEventoWeb", titulo: qsTr("Página del evento"), ancho: 3 },
            [ { que: "trabajo:Auspiciantes", titulo: qsTr("Auspiciantes"), ancho: 2, alto: 1 },
              { que: "trabajo:EnLaImagen", titulo: qsTr("El programa en la imagen"), ancho: 2, alto: 1 } ] ] },
        { titulo: qsTr("Oradores"),
          ayuda: qsTr("Probá a cada uno antes de que le toque: cámara, sonido y láminas. Los que hablan a distancia entran con el enlace."),
          piezas: [
            { que: "trabajo:Oradores", titulo: qsTr("Quién está listo"), ancho: 6 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 4, alto: 3 },
              { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 4, alto: 4 },
              { que: "trabajo:Microfonos", titulo: qsTr("Micrófonos de la mesa"), ancho: 4, alto: 3 } ],
            [ { que: "tarjeta:Guests", titulo: qsTr("Enlace para oradores"), ancho: 6 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 6 },
              { que: "trabajo:RelojOrador", titulo: qsTr("Reloj del orador"), ancho: 6, alto: 2 } ] ] },
        { titulo: qsTr("Recibir"),
          ayuda: qsTr("Marcá a quien llega. Al que no está en la lista lo podés anotar en el momento."),
          piezas: [
            { que: "trabajo:Puerta", titulo: qsTr("La puerta"), ancho: 3 },
            { que: "trabajo:Papeles", titulo: qsTr("Credenciales y certificados"), ancho: 2 } ] },
        { titulo: qsTr("Preguntas"),
          ayuda: qsTr("Elegí qué pregunta se responde y mostrala en pantalla. Una encuesta se abre acá y se ve en «Trabajo»."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            [ { que: "trabajo:Preguntas", titulo: qsTr("Preguntas del público"), ancho: 2, alto: 3 },
              { que: "trabajo:Encuesta", titulo: qsTr("Encuesta"), ancho: 2, alto: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación, separá el video de cada charla y publicalo."),
          piezas: [
            [ { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 2, alto: 3 },
              { que: "trabajo:Auspiciantes", titulo: qsTr("Cuánto se vio cada auspiciante"), ancho: 2, alto: 2 } ],
            { que: "trabajo:Cortes", titulo: qsTr("El video de cada charla"), ancho: 2 },
            [ { que: "trabajo:Papeles", titulo: qsTr("Credenciales y certificados"), ancho: 2, alto: 3 },
              { que: "trabajo:CerrarElDia", titulo: qsTr("Antes de irte"), ancho: 2, alto: 2 } ] ] }
    ]
}

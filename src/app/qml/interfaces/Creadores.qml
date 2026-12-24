// La ventana de quien transmite juegos o graba un podcast, casi siempre solo: conduce, opera y lee el
// chat a la vez. La ventana es Guiada.qml; acá están los pasos y lo que comparten sus piezas
// (interfaces/trabajo/): taparse, marcar un momento, repetir la jugada y los recortes.
import QtQuick
import BA

Guiada {
    id: win

    // --- Taparse ------------------------------------------------------------------------------
    // El negro con el sonido abajo, sin preguntar y sin fundido: es para cuando entra alguien a la
    // pieza o aparece una dirección en la pantalla. Volver tarda un poco, así no asusta.
    readonly property bool tapado: Studio.salidas.placa.ftb === true
    property double tapadoDesde: 0
    /// Con los nervios se toca dos veces: el segundo toque enseguida no destapa. Con retardo el programa pide
    /// dos segundos largos antes de destapar (motor/Retardo.hpp); acá se dice antes de intentarlo.
    readonly property int dobleToqueMs: retardo > 0 ? 2300 : 1500
    function taparse() {
        if (tapado && Date.now() - tapadoDesde < dobleToqueMs) { toast(qsTr("Tapado. Tocá de nuevo para mostrar."), "info"); return }
        Studio.salidas.ftbUi(!tapado, tapado ? 300 : 0, "bajar")
    }
    // Se anota lo haya tapado el botón, la tecla, el celular o el asistente: eso sigue en la grabación.
    onTapadoChanged: {
        if (!tapado) return
        tapadoDesde = Date.now()
        if (Studio.oficio && Studio.aire.recording) Studio.oficio.hacer("tapo", { sinDeshacer: true })
    }

    // --- Los micrófonos ---------------------------------------------------------------------------
    // El sonido del juego también es una entrada de audio («Lo que suena en…»), pero no es la voz.
    readonly property var micros: Array.from(Studio.inputs.audioInputs).filter(e => !String(e.tecnico || "").startsWith("loopback:")).map(e => e.name)
    Instantiator {
        id: canalesDeAudio
        model: Studio.mixer
        delegate: QtObject { required property string name; required property bool muted }
    }
    /// Los micrófonos abiertos ahora: el mudo también se cambia desde el mezclador.
    readonly property var abiertos: {
        const l = []
        for (let i = 0; i < canalesDeAudio.count; ++i) {
            const t = canalesDeAudio.objectAt(i)
            if (t && micros.includes(t.name) && !t.muted) l.push(t.name)
        }
        return l
    }
    readonly property bool callado: micros.length > 0 && abiertos.length === 0
    /// Los que cerró el botón, para abrir esos y no otro que estaba cerrado a propósito.
    property var callados: []
    function callar() {
        if (micros.length === 0) return
        if (!callado) {
            callados = abiertos.slice()
            for (const n of callados) Studio.mixer.setMuted(n, true)
            return
        }
        const abrir = callados.filter(n => micros.includes(n))
        for (const n of abrir.length > 0 ? abrir : micros) Studio.mixer.setMuted(n, false)
        callados = []
    }
    /// En estas escenas nadie habla: con el micrófono abierto se oye lo que no se quería.
    readonly property bool escenaCallada: /espera|pausa|cierre|standby|break|closing/i.test(escenaAhora)

    // --- La pausa ---------------------------------------------------------------------------------
    // Pone la escena de pausa y cierra el micrófono; volver deshace las dos cosas. Sin una escena de
    // pausa usa la placa. Si se elige otra escena a mano, la pausa se terminó igual.
    property string dePausa: ""
    property var cerrados: []
    readonly property bool enPausa: dePausa !== ""
    readonly property string escenaDeEspera: escenas.find(e => /^(espera|standby)$/i.test(e)) || ""
    readonly property string escenaDePausa: escenas.find(e => /pausa|break/i.test(e)) || ""
    function pausar() {
        if (enPausa) { terminarPausa(true); return }
        cerrados = abiertos.slice()
        for (const n of cerrados) Studio.mixer.setMuted(n, true)
        dePausa = Studio.currentScene
        if (escenaDePausa !== "") Studio.escenas.takeScene(escenaDePausa)
        else Studio.salidas.placaUi(true, qsTr("Ya vuelvo"), "", 300)
    }
    function terminarPausa(volver) {
        const a = dePausa
        dePausa = ""
        if (escenaDePausa === "") Studio.salidas.placaUi(false, "", "", 300)
        else if (volver) Studio.escenas.takeScene(a)
        for (const n of cerrados) Studio.mixer.setMuted(n, false)
        if (cerrados.length > 0 && !volver) toast(qsTr("Terminó la pausa: el micrófono está abierto."), "warn")
        cerrados = []
    }

    // --- Los datos del programa: temas, momentos y meta (Studio.oficio) --------------------------
    /// Hace una acción y dice si salió bien; el error se muestra.
    function anotar(accion, datos) {
        const e = Studio.oficio ? Studio.oficio.hacer(accion, datos) : qsTr("Abrí primero un programa.")
        if (e) toast(e, "error")
        return !e
    }
    /// Dónde está la cara en la escena que se ve: la cámara más grande de las que ocupan un rincón. Va con
    /// cada momento, así el recorte sale bien aunque después se mueva.
    Instantiator {
        id: capas
        model: Studio.sources
        delegate: QtObject {
            required property string typeId
            required property bool shown
            required property real rx; required property real ry; required property real rw; required property real rh
        }
    }
    function anotarCamara() {
        const l = Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos : [], m = l[l.length - 1]
        if (!m || m.camara !== undefined || m.escena !== Studio.sources.scene) return
        let c = null
        for (let i = 0; i < capas.count; ++i) {
            const s = capas.objectAt(i)
            if (s && s.shown && s.typeId === "ba_gst_fuente" && s.rw * s.rh < 0.25 && (!c || s.rw * s.rh > c.rw * c.rh)) c = s
        }
        Studio.oficio.hacer("momento", { id: m.id, camara: c ? [c.rx, c.ry, c.rw, c.rh] : [], sinDeshacer: true })
    }
    function marcar(texto) { anotar("marcar", { titulo: texto }) }
    function deshacer() { anotar("deshacer", {}) }
    // Se avisa igual si lo marcó la ventana, el atajo con el juego adelante, el celular o el asistente.
    // La pausa, la repetición y los micrófonos se piden por el mismo camino.
    Connections {
        target: Studio.oficio
        ignoreUnknownSignals: true
        function onCambioDatos(accion) {
            if (accion === "pausa") win.pausar()
            else if (accion === "repetir") win.repetir()
            else if (accion === "microfono") win.callar()
            if (accion !== "marcar") return
            win.anotarCamara()
            win.toast(Studio.aire.recording ? qsTr("Momento marcado") : qsTr("Momento anotado. Sin grabar no se puede recortar."),
                      Studio.aire.recording ? "ok" : "warn")
        }
    }
    /// Las teclas que andan aunque el juego esté adelante: {accion: tecla}. Vacío, en esta computadora no se puede.
    readonly property bool hayTeclas: !!Studio.acciones && Studio.acciones.globalesDisponibles
    readonly property var teclas: {
        const t = {}
        if (hayTeclas) for (const x of Array.from(Studio.acciones.atajos)) if (x.global && !t[x.accion]) t[x.accion] = x.tecla
        return t
    }
    readonly property string teclaMarcar: teclas["oficio_marcar"] || ""
    /// Las de fábrica. Las traen las plantillas; un programa en blanco o uno viejo, no.
    readonly property var teclasDeFabrica: ({ oficio_repetir: "Ctrl+Shift+F5", oficio_microfono: "Ctrl+Shift+F6", oficio_pausa: "Ctrl+Shift+F7",
                                              oficio_marcar: "Ctrl+Shift+F8", ftb: "Ctrl+Shift+F9", ftb_sacar: "Ctrl+Shift+F10" })
    readonly property bool faltanTeclas: hayTeclas && Object.keys(teclasDeFabrica).some(a => !teclas[a])
    function ponerTeclas() {
        const usadas = Array.from(Studio.acciones.atajos).map(x => x.tecla)
        for (const a in teclasDeFabrica)
            if (!teclas[a] && !usadas.includes(teclasDeFabrica[a])) Studio.acciones.asignarUi(teclasDeFabrica[a], a, true)
        toast(qsTr("Teclas puestas. Probalas con el juego abierto."), "ok")
    }
    /// Al aire, un clic de más deja la noche sin recortes: se pregunta antes de dejar de grabar.
    function pedirGrabar() {
        if (!Studio.aire.recording || !Studio.aire.transmitiendo) { Studio.emision.toggleRecording(); return }
        confirm({ title: qsTr("¿Dejar de grabar?"), text: qsTr("El vivo sigue. De acá en más no va a haber recortes."),
                  accept: qsTr("Dejar de grabar"), reject: qsTr("Cancelar"),
                  action: function() { if (Studio.aire.recording) Studio.emision.toggleRecording() } })
    }

    // --- El retardo -------------------------------------------------------------------------------
    /// Los segundos que tarda en verse lo que pasa. «Privacidad» descarta lo que todavía no salió.
    readonly property int retardo: Number(Studio.settings.draft["stream.retardoS"]) || 0
    /// Lo que pasa de verdad con el retardo al aire: {pedido_s, s, tapado}, o null.
    readonly property var retardoReal: {
        const s = Array.from(Studio.emision.saludSalidas || []).find(x => x.activo && x.retardo)
        return s ? s.retardo : null
    }
    readonly property int segundosReales: retardoReal && retardoReal.s > 0 ? Math.round(retardoReal.s) : retardo
    readonly property string retardoTexto: retardo === 0 && !retardoReal ? ""
        : !Studio.aire.transmitiendo ? qsTr("Vas a salir con %1 segundos de retardo.").arg(retardo)
        : retardoReal && retardoReal.tapado ? qsTr("Tapado: lo que faltaba salir se borró.")
        : retardoReal && !(retardoReal.s > 0) ? qsTr("Juntando el retardo…")
        : qsTr("Te ven %1 segundos después. El chat también te llega tarde.").arg(segundosReales)
    // Lo que todavía no salió se pierde al cortar: se espera a que la gente vea la despedida.
    property int terminaEn: 0
    function terminarConRetardo() {
        confirm({ title: qsTr("¿Terminar la transmisión?"),
                  text: qsTr("Se corta sola dentro de %1 segundos, cuando todos hayan visto el final. Quedate en la escena de cierre.").arg(segundosReales + 2),
                  accept: qsTr("Terminar"), reject: qsTr("Cancelar"), action: function() { terminaEn = segundosReales + 2 } })
    }
    Timer {
        interval: 1000; repeat: true; running: win.terminaEn > 0
        onTriggered: {
            if (!Studio.aire.transmitiendo) { win.terminaEn = 0; return }
            if (--win.terminaEn > 0) return
            Studio.emision.stopStreaming()
            Studio.cuentas.vivos.cortarUi("todos")
        }
    }
    function ponerRetardo(s) {
        Studio.settings.setValue("stream.retardoS", s)
        const e = Studio.settings.apply()
        if (e) toast(e, "error")
    }
    Shortcut { sequence: "Ctrl+M"; enabled: !win.enInicio; onActivated: win.marcar("") }

    // --- Los colores en pantalla -------------------------------------------------------------------
    // Siguen el tema de la ventana, salvo que se elija otro para la pantalla. Lo sabe el programa, así
    // el gráfico sale igual aunque la ventana se abra en otra computadora.
    readonly property var coloresEnPantalla: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.colores || ({}) : ({})
    /// El tema elegido para la pantalla, o "" si sigue el de la ventana.
    readonly property string temaEnPantalla: coloresEnPantalla.tema || ""
    function pintarGraficos(id) {
        const t = temas.find(x => x.id === id) || tema
        if (!t || !Studio.oficio) return
        Studio.oficio.hacer("colores", { tema: id, acento: t.color.acento, fondo: t.color.fondo, tinta: t.color.tinta,
                                         redondeo: Math.round(14 * (t.forma ?? 1)), sinDeshacer: true })
        pintar.restart()
    }
    // La meta y la votación las pinta el programa. Las placas de la plantilla (la espera, la pausa, el cierre,
    // los títulos) no son suyas: acá se les pone el mismo acento, a cada una una sola vez por color.
    property var pintadas: ({})
    function pintarPlacas() {
        const acento = coloresEnPantalla.acento
        if (enInicio || !acento) return
        for (const f of Array.from(Studio.rotulador.fuentes)) {
            const fija = ["espera", "pausa", "cierre"].includes(f.grafico)
            if ((!fija && !["placa-titulo", "zocalo"].includes(f.grafico)) || !f.campos.some(c => c.clave === "acento") || pintadas[f.id] === acento) continue
            pintadas[f.id] = acento
            Studio.rotulador.setValor(f.id, "acento", acento)
            if (fija || f.enAire) Studio.rotulador.disparar(f.id, false) // un título que no está puesto no se muestra
        }
    }
    onColoresEnPantallaChanged: pintar.restart()
    Timer { id: pintar; interval: 400; onTriggered: win.pintarPlacas() }
    Connections { target: Studio.rotulador; ignoreUnknownSignals: true; function onCambio() { pintar.restart() } }
    function seguirTema() { if (!enInicio && temaEnPantalla === "") pintarGraficos("") }
    onTemaChanged: Qt.callLater(seguirTema)
    onEnInicioChanged: Qt.callLater(seguirTema)

    property string tituloDeHoy: ""
    function ponerTitulo(t) { tituloDeHoy = t; Studio.uiGuardar("creadores.titulo", t) }

    // --- Repetir la jugada -------------------------------------------------------------------------
    // El programa guarda los últimos segundos y los arma en la escena «Repetición». Acá se mandan al
    // aire y, cuando terminan, se vuelve a la escena de antes; si alguien cambió de escena, se queda ahí.
    readonly property var repeticion: Studio.emision.grabacion.replay || ({})
    readonly property int segundosRepeticion: repeticion.segundos > 0 ? repeticion.segundos : 15
    property string volverA: ""
    property bool pidiendo: false
    readonly property bool repitiendo: volverA !== "" && !pidiendo
    readonly property string armada: Studio.escenaArmada
    readonly property string escenaAhora: Studio.currentScene
    function repetir() {
        if (repitiendo) { Studio.escenas.takeScene(volverA); return }
        if (pidiendo) return
        if (repeticion.activa !== true) {
            Studio.settings.setValue("record.replay", segundosRepeticion)
            Studio.settings.apply()
            toast(qsTr("Repetición prendida. Desde ahora se guardan los últimos %1 segundos.").arg(segundosRepeticion), "info")
            return
        }
        volverA = Studio.currentScene
        pidiendo = true
        noLlego.restart()
        Studio.escenas.repetirUi()
    }
    onArmadaChanged: if (pidiendo && armada === win.nombreRepeticion) Qt.callLater(Studio.escenas.take)
    /// El nombre lo pone el programa (EscenasViewModel.cpp), igual en todos los idiomas.
    readonly property string nombreRepeticion: "Repetición"
    onEscenaAhoraChanged: {
        if (enPausa && escenaDePausa !== "" && escenaAhora !== escenaDePausa) terminarPausa(false)
        if (escenaAhora === nombreRepeticion && pidiendo) { pidiendo = false; noLlego.stop(); vuelve.restart() }
        else if (repitiendo && escenaAhora !== nombreRepeticion) { volverA = ""; vuelve.stop() }
    }
    Timer { id: vuelve; interval: win.segundosRepeticion * 1000 + 300; onTriggered: if (win.repitiendo) Studio.escenas.takeScene(win.volverA) }
    Timer { id: noLlego; interval: 10000; onTriggered: { win.pidiendo = false; win.volverA = "" } }

    // --- Los recortes verticales (plugin «recortes») ---------------------------------------------------
    readonly property var plugins: Studio.modulos.prendidos.plugins ? Studio.plugins : null
    readonly property var recortador: plugins ? Array.from(plugins.lista).find(p => p.id === "recortes") || null : null
    readonly property bool hayRecortes: !!recortador
    readonly property var avance: plugins && plugins.valores.recortes ? plugins.valores.recortes : ({})
    readonly property bool recortando: porCortar.length > 0 || avance.estado === "cortando"
    readonly property string carpetaRecortes: {
        const c = String(avance.carpeta || "").split("\\").join("/")
        return c === "" ? "" : (c[0] === "/" ? "file://" : "file:///") + c
    }
    readonly property string porQueNo: {
        const que = avance.motivo === "sin_archivo" ? qsTr("no está la grabación en esta computadora")
                  : avance.motivo === "sin_grabar" ? qsTr("ahí no se estaba grabando") : qsTr("no se pudo cortar")
        return avance.cual ? qsTr("«%1»: %2.").arg(avance.cual).arg(que) : que[0].toUpperCase() + que.slice(1) + "."
    }
    readonly property string recorteTexto: porCortar.length > 0 ? qsTr("Preparando los recortes…")
        : avance.estado === "cortando" ? qsTr("Cortando: %1 de %2").arg(avance.hechos).arg(avance.total)
        : avance.estado === "listo" && avance.error ? qsTr("Listos %1 de %2.").arg(avance.hechos).arg(avance.total) + " " + porQueNo
        : avance.estado === "listo" ? qsTr("Listos: %1 recortes para subir.").arg(avance.hechos)
        : avance.estado === "error" ? qsTr("No salieron los recortes.") + " " + porQueNo : ""
    property var porCortar: []
    /// Lo que ya se cortó, con sus nombres: si no cambió nada, no se ofrece hacerlo de nuevo.
    property string cortado: ""
    readonly property string porHacer: JSON.stringify(Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos.filter(m => m.desdeSeg >= 0).map(m => [m.id, m.titulo, m.desdeSeg, m.dura, !m.cuidado || m.revisado === true, m.camara]) : [])
    readonly property bool alDia: avance.estado === "listo" && !avance.error && cortado === porHacer
    /// Los que pisan algo que se tapó quedan afuera hasta que alguien los mire.
    readonly property int sinRevisar: Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos.filter(m => m.cuidado && !m.revisado).length : 0
    function recortar() {
        const l = Studio.oficio.vista.privado.momentos.filter(m => m.desdeSeg >= 0 && (!m.cuidado || m.revisado))
        if (l.length === 0 || !recortador) {
            if (sinRevisar > 0) toast(qsTr("Primero mirá los marcados con «Revisar»: ahí tapaste algo."), "warn")
            return
        }
        porCortar = l
        cortado = porHacer
        if (recortador.estado === "corriendo") mandarRecortes()
        else plugins.prender("recortes", true) // sigue abajo, cuando arranque
    }
    function mandarRecortes() {
        if (porCortar.length === 0) return
        plugins.controlUi("recortes", "recortar", JSON.stringify({ momentos: porCortar }))
        porCortar = []
    }
    onRecortadorChanged: if (recortador && recortador.estado === "corriendo") mandarRecortes()
    Connections {
        target: win.plugins
        ignoreUnknownSignals: true
        function onRespuesta(id, control, texto, ok) { if (id === "recortes" && !ok) win.toast(texto, "error") }
    }

    // --- Dónde sale --------------------------------------------------------------------------------------
    function irAlPaso(i) { paso = i; preparando = true }
    /// Los destinos que salieron en este vivo y nadie cortó: si uno de estos se detiene, se cayó.
    property var salio: []
    function anotarSalidas(filas) {
        if (!Studio.aire.transmitiendo) { if (salio.length > 0) salio = []; return }
        const nuevos = filas.filter(f => f.estado !== "detenido" && !salio.includes(f.uid)).map(f => f.uid)
        if (nuevos.length > 0) salio = salio.concat(nuevos)
    }
    /// Corta un solo destino; los demás siguen.
    function cortarUno(d) {
        confirm({ title: qsTr("¿Cortar solo %1?").arg(d.plataformaNombre || d.nombre), text: qsTr("Los demás siguen en vivo."),
                  accept: qsTr("Cortar"), reject: qsTr("Cancelar"),
                  action: function() { salio = salio.filter(u => u !== d.uid); Studio.cuentas.vivos.cortarUi(d.uid) } })
    }
    Component.onCompleted: { tituloDeHoy = String(Studio.uiValor("creadores.titulo") || "") }

    transmision: ({
        privacidad: "public", titulo: tituloDeHoy, espera: qsTr("Ya empezamos"), grabar: true,
        // Con la escena de espera, que tiene la cuenta regresiva: la placa la taparía. Es un programa público: no
        // se pregunta cada noche.
        conEspera: true, escenaEspera: escenaDeEspera, calla: true, avisoPublico: ""
    })
    inicio: ({
        arte: "Creadores", ancha: true, letra: "Rubik-Bold", texto: "Rubik",
        temas: [
            { id: "estudio", nombre: qsTr("Estudio"),
              color: { fondo: "#101218", tinta: "#f5f6fa", tenue: "#a9afc0", principal: "#1b1f2a", sobrePrincipal: "#f5f6fa",
                       acento: "#ff4d8d", sobreAcento: "#1a0410", tarjeta: "#1b1f2a", linea: "#31374a" } },
            { id: "arcade", forma: 0.35, nombre: qsTr("Arcade"),
              color: { fondo: "#120c26", tinta: "#f4f0ff", tenue: "#afa5cf", principal: "#2a1a5e", sobrePrincipal: "#f6f2ff",
                       acento: "#3df0d0", sobreAcento: "#04231d", tarjeta: "#1d1439", linea: "#3c2c6b" } },
            { id: "claro", nombre: qsTr("Claro"),
              color: { fondo: "#ffffff", tinta: "#17181f", tenue: "#5d606c", principal: "#f0eef6", sobrePrincipal: "#17181f",
                       acento: "#d6246a", sobreAcento: "#ffffff", tarjeta: "#f6f5fa", linea: "#dfdde8" } },
            { id: "lava", nombre: qsTr("Lava"),
              color: { fondo: "#180d0a", tinta: "#fff2ec", tenue: "#cbaba0", principal: "#3d1a10", sobrePrincipal: "#fff2ec",
                       acento: "#ff7a2f", sobreAcento: "#230c02", tarjeta: "#27150f", linea: "#51291c" } }
        ],
        titulo: qsTr("¿Qué sale hoy?"), bajada: qsTr("Elegí, probá y salí en vivo."),
        empezar: qsTr("Armar uno nuevo"), guardados: qsTr("Tus programas"), enBlanco: qsTr("Programa en blanco"),
        pedido: qsTr("Armá el próximo capítulo igual que el último"),
        sugeridos: [qsTr("Poneles nombre a los momentos de anoche"), qsTr("Escribí el título")],
        plantillas: {
            "streaming-juegos": [qsTr("Juego"), qsTr("Partida, cámara y chat")],
            "entrevista": [qsTr("Podcast con invitado"), qsTr("Charla con buen audio y video para redes")],
            "charla-chat": [qsTr("Charla con el chat"), qsTr("Vos y los mensajes")]
        }
    })
    trabajo: ({
        izquierda: ["Canales", "Marcados"], centro: ["Programa", "Pauta", "ChatJuega", "Preguntas", "Titulo"], abajo: "Mando", derecha: ["ChatJunto"],
        titulos: { Canales: qsTr("Dónde sale"), Marcados: qsTr("Momentos"), ChatJunto: qsTr("Chat de todos"), Pauta: qsTr("Temas y meta"), ChatJuega: qsTr("El chat juega"), Preguntas: qsTr("Preguntas"), Titulo: qsTr("Título") },
        empezar: qsTr("Empezar el programa"),
        principal: () => !Studio.aire.transmitiendo
            ? { texto: qsTr("Salir en vivo"), icono: "▶", activo: true, confirmar: "", hace: () => win.openStreamDialog() }
            : { texto: qsTr("Marcar momento"), icono: "★", activo: true, confirmar: "", hace: () => win.marcar("") },
        pedido: qsTr("Marcá los momentos graciosos")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el programa desde una plantilla y conectá las cámaras, el juego y los micrófonos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus programas"), ancho: 1 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 } ],
            { que: "trabajo:ColoresPantalla", titulo: qsTr("Colores en pantalla"), alto: 0.35 } ] },
        { titulo: qsTr("Canal"),
          ayuda: qsTr("Un título para todos lados, la categoría y dónde vas a salir. Conectá cada cuenta una sola vez."),
          piezas: [
            [ { que: "trabajo:Titulo", titulo: qsTr("Cómo se llama hoy"), ancho: 1 },
              { que: "trabajo:Pauta", titulo: qsTr("Temas y meta"), ancho: 1 } ],
            { que: "trabajo:Canales", titulo: qsTr("Dónde sale"), ancho: 1 } ] },
        { titulo: qsTr("Invitados"),
          ayuda: qsTr("Pasá el enlace a tus invitados y probá cómo se escuchan."),
          piezas: [
            [ { que: "tarjeta:Guests", titulo: qsTr("Enlace para invitados"), ancho: 1 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ],
            { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("En vivo"),
          ayuda: qsTr("Todo junto, por si preferís esta vista. Para conducir es más cómoda la pantalla de trabajo."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 2 },
              { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Despedite, cortá la transmisión y la grabación, y hacé los recortes de lo que marcaste."),
          piezas: [
            { que: "trabajo:Canales", titulo: qsTr("Dónde sale"), ancho: 1 },
            { que: "trabajo:Marcados", titulo: qsTr("Momentos y recortes"), ancho: 1 } ] }
    ]
}

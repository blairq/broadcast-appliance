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
    /// Cuándo se destapó: lo guardado para repetir tiene lo de antes, y no se repite hasta que pase entero.
    property double destapadoDesde: 0
    /// Con los nervios se toca dos veces: el segundo toque enseguida no destapa. Con retardo el programa pide
    /// dos segundos largos antes de destapar (motor/Retardo.hpp); acá se dice antes de intentarlo.
    readonly property int dobleToqueMs: retardo > 0 ? 2300 : 1500
    function taparse() {
        if (tapado && Date.now() - tapadoDesde < dobleToqueMs) { toast(qsTr("Tapado. Tocá de nuevo para mostrar."), "info"); return }
        Studio.salidas.ftbTodasUi(!tapado, tapado ? 300 : 0, "bajar")
    }
    // Se anota lo haya tapado el botón, la tecla, el celular o el asistente: eso sigue en la grabación.
    // La tecla y el celular tapan la salida principal; acá se le suman las demás (la vertical, por ejemplo).
    onTapadoChanged: {
        Studio.salidas.ftbTodasUi(tapado, tapado ? 0 : 300, "bajar")
        sonar()
        if (!tapado) { destapadoDesde = Date.now(); return }
        tapadoDesde = Date.now()
        if (Studio.oficio && Studio.aire.recording) Studio.oficio.hacer("tapo", { sinDeshacer: true })
    }

    // Las caras tapadas (chicos en casa, un vivo en la calle) lo están en el vivo y no en la grabación, salvo que
    // se elija: los momentos de ese rato piden que alguien los mire antes de hacer el recorte.
    readonly property bool carasSueltas: {
        const s = Array.from(Studio.salidas.filasLista || []).find(x => x.porOmision) || ({}), c = s.cuidado || ({})
        return c.modo === "tapar" && c.grabacion !== true
    }
    function anotarCaras() { if (!enInicio && Studio.oficio) Studio.oficio.hacer("caras", { tapadas: carasSueltas, sinDeshacer: true }) }
    onCarasSueltasChanged: anotarCaras()
    // También al empezar a grabar, cuando ya se sabe en qué archivo: así queda anotada la grabación.
    Timer { interval: 3000; running: Studio.aire.recording === true; onTriggered: anotarCaras() }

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
    onCalladoChanged: sonar()
    /// Los que cerró el botón, para abrir esos y no otro que estaba cerrado a propósito.
    property var callados: []
    function callar() {
        if (micros.length === 0) return
        // Quien está en pausa cree que no lo oyen: un toque de más no abre nada.
        if (enPausa) {
            for (const n of abiertos) Studio.mixer.setMuted(n, true)
            toast(qsTr("En pausa el micrófono queda cerrado. Se abre al volver."), "warn")
            sonar()
            return
        }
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
    readonly property bool escenaCallada: esCallada(escenaAhora)

    // --- La pausa ---------------------------------------------------------------------------------
    // Pone la escena de pausa y cierra el micrófono; volver deshace las dos cosas. Sin una escena de
    // pausa usa la placa. Si se elige a mano otra escena en la que se habla, la pausa se terminó igual.
    // Mientras dura, ningún micrófono se abre: ni con «Micrófono», ni porque la espera los devuelve.
    property string dePausa: ""
    property bool enPausa: false
    // La escena de pausa es quieta a propósito: no es que se congeló el programa. Al terminar se vuelve a vigilar.
    onEnPausaChanged: Studio.alarmas.quietoAProposito("pausa", enPausa)
    Component.onDestruction: if (enPausa) Studio.alarmas.quietoAProposito("pausa", false)
    property var cerrados: []
    readonly property string escenaDeEspera: escenas.find(e => /^(espera|standby)$/i.test(e)) || ""
    readonly property string escenaDePausa: escenas.find(e => /pausa|break/i.test(e)) || ""
    /// En estas no se habla, y adonde vuelve la pausa no puede ser una de estas ni la repetición.
    function esCallada(e) { return /espera|pausa|cierre|standby|break|closing/i.test(e) }
    /// La última escena en la que se hablaba: adonde vuelve la pausa si se la puso desde otra.
    property string ultimaConVoz: ""
    function pausar() {
        if (enPausa) { terminarPausa(true); return }
        // Desde una repetición se vuelve a lo que se estaba viendo antes; desde la escena de pausa elegida
        // a mano (o la espera), a la última en la que se hablaba.
        const actual = Studio.currentScene
        const de = repitiendo || pidiendo ? volverA : (actual === nombreRepeticion || esCallada(actual) ? ultimaConVoz : actual)
        if (repitiendo || pidiendo) { volverA = ""; pidiendo = false; vuelve.stop(); noLlego.stop() }
        cerrados = abiertos.slice()
        for (const n of cerrados) Studio.mixer.setMuted(n, true)
        dePausa = de
        enPausa = true
        if (escenaDePausa !== "") Studio.escenas.takeScene(escenaDePausa)
        else Studio.salidas.placaUi(true, qsTr("Ya vuelvo"), "", 300)
    }
    /// `volver`: se tocó «Pausa» otra vez. `abrir`: los micrófonos que cerró la pausa se abren.
    function terminarPausa(volver, abrir) {
        const a = dePausa
        enPausa = false
        dePausa = ""
        let abre = abrir !== false
        if (escenaDePausa === "") Studio.salidas.placaUi(false, "", "", 300)
        else if (volver && a !== "" && a !== escenaDePausa && Array.from(escenas).includes(a)) Studio.escenas.takeScene(a)
        else if (volver) { abre = false; toast(qsTr("Elegí a qué escena volver. El micrófono sigue cerrado: abrilo con «Micrófono»."), "warn") }
        if (abre) {
            for (const n of cerrados) Studio.mixer.setMuted(n, false)
            if (cerrados.length > 0 && !volver) toast(qsTr("Terminó la pausa: el micrófono está abierto."), "warn")
        } else if (cerrados.length > 0) {
            callados = cerrados.slice() // «Micrófono» abre esos, y no otro
        }
        cerrados = []
    }
    // Lo que abre otro (la cuenta de espera que termina, el mezclador) se vuelve a cerrar: se abre al volver.
    // Fuera del aviso de cambio, que es de otro: un cambio adentro de ese se pierde.
    onAbiertosChanged: if (enPausa && abiertos.length > 0) Qt.callLater(cerrarEnPausa)
    function cerrarEnPausa() {
        if (!enPausa || abiertos.length === 0) return
        const l = abiertos.slice()
        cerrados = cerrados.concat(l.filter(n => !cerrados.includes(n)))
        for (const n of l) Studio.mixer.setMuted(n, true)
        toast(qsTr("En pausa el micrófono queda cerrado. Se abre al volver."), "warn")
    }

    // --- Los datos del programa: temas, momentos y meta (Studio.oficio) --------------------------
    /// Hace una acción y dice si salió bien; el error se muestra.
    function anotar(accion, datos) {
        const e = Studio.oficio ? Studio.oficio.hacer(accion, datos) : qsTr("Abrí primero un programa.")
        if (e) toast(e, "error")
        return !e
    }
    /// Qué es un aviso del chat, con cuántos o cuánto: «Regaló 5 suscripciones», «Super Chat de $ 5».
    function nombreDeAlerta(a) {
        return a.tipo === "regalo" ? (a.cantidad > 1 ? qsTr("Regaló %1 suscripciones").arg(a.cantidad) : qsTr("Regaló una suscripción"))
             : a.tipo === "raid" ? (a.cantidad > 1 ? qsTr("Raid con %1 personas").arg(a.cantidad) : qsTr("Raid"))
             : a.tipo === "superchat" ? (a.monto ? qsTr("Super Chat de %1").arg(a.monto) : qsTr("Super Chat"))
             : a.tipo === "miembro" ? qsTr("Miembro del canal") : a.cantidad > 1 ? qsTr("Suscripción, %1 meses").arg(a.cantidad) : qsTr("Suscripción")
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
    /// Deshace lo último que se hizo con esa acción, y solo eso: los votos y lo tapado mientras tanto quedan.
    function reponer(accion) {
        const p = Array.from(Studio.oficio.vista.privado.pasos || []).find(x => x.accion === accion)
        if (p) anotar("deshacer", { paso: p.id })
    }
    // Se avisa igual si lo marcó la ventana, el atajo con el juego adelante, el celular o el asistente.
    // La pausa, la repetición y los micrófonos se piden por el mismo camino.
    Connections {
        target: Studio.oficio
        ignoreUnknownSignals: true
        function onCambioDatos(accion) {
            if (accion === "pausa") win.pausar()
            else if (accion === "repetir") win.repetir()
            else if (accion === "microfono") win.callar()
            else if (accion === "cuenta") win.avisoCuenta = false
            if (accion !== "marcar") return
            win.sonar()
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
                                              oficio_marcar: "Ctrl+Shift+F8", tapar: "Ctrl+Shift+F9", destapar: "Ctrl+Shift+F10" })
    /// Con el juego adelante no se ve si la tecla anduvo: un sonido corto lo dice. Sale por la escucha de las
    /// alarmas, nunca por el programa; pero si se transmite lo que suena en la computadora, también se oye ahí.
    property bool conSonido: false
    readonly property bool seOyeAlAire: Array.from(Studio.inputs.audioInputs).some(e => String(e.tecnico || "").startsWith("loopback:"))
    function ponerSonido(si) {
        conSonido = si
        Studio.uiGuardar("creadores.sonido", si)
        if (si) Studio.alarmas.sonido.probar("aviso")
    }
    function sonar() { if (conSonido && Qt.application.state !== Qt.ApplicationActive) Studio.alarmas.sonido.probar("aviso") }
    /// La tilde queda de una noche a la otra, y el sonido del juego se suma después: se avisa al salir.
    readonly property bool sonidoAlAire: conSonido && seOyeAlAire && Studio.aire.transmitiendo
    onSonidoAlAireChanged: if (sonidoAlAire) toast(qsTr("El sonido de las teclas puede salir al aire junto con el del juego. Se apaga en «Preparar»."), "warn")
    readonly property bool faltanTeclas: hayTeclas && Object.keys(teclasDeFabrica).some(a => !teclas[a])
    function ponerTeclas() {
        // Las de tapar de un programa anterior tapaban con un fundido: la tecla pasa a la de ahora.
        for (const a in teclasDeFabrica) {
            if (teclas[a]) continue
            const t = teclasDeFabrica[a], de = Array.from(Studio.acciones.atajos).find(x => x.tecla === t)
            if (de && de.accion !== a) { // una tecla que alguien eligió para otra cosa no se toca
                if (de.accion !== "ftb" && de.accion !== "ftb_sacar") continue
                Studio.acciones.quitarUi(t)
            }
            Studio.acciones.asignarUi(t, a, true)
        }
        const quedan = Object.keys(teclasDeFabrica).filter(a => !Array.from(Studio.acciones.atajos).some(x => x.global && x.accion === a)).map(a => teclasDeFabrica[a])
        if (quedan.length === 0) toast(qsTr("Teclas puestas. Probalas con el juego abierto."), "ok")
        else toast(qsTr("No se pudieron poner: %1. Ya las usa otra acción.").arg(quedan.join(", ")), "warn")
    }
    /// Un clic de más deja la noche sin recortes: se pregunta antes de dejar de grabar.
    function pedirGrabar() {
        if (!Studio.aire.recording) { Studio.emision.toggleRecording(); return }
        confirm({ title: qsTr("¿Dejar de grabar?"), text: Studio.aire.transmitiendo ? qsTr("El vivo sigue. De acá en más no va a haber recortes.") : qsTr("Si después volvés a grabar, queda en otro video."),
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
    onEnInicioChanged: { Qt.callLater(seguirTema); Qt.callLater(anotarCaras) }

    // --- La cuenta regresiva ------------------------------------------------------------------------
    // El gráfico de la escena de espera. Arranca sola al salir en vivo ahí, con los minutos de siempre, salvo
    // que haya una corriendo (hasta las 21:30, por ejemplo): la que ya venció se empieza de nuevo. Al pasar
    // a otra escena se terminó.
    readonly property int cuenta: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.cuenta ?? -1 : -1
    property int minutosDeCuenta: 5
    property bool avisoCuenta: false
    readonly property bool esperando: escenaDeEspera !== "" && escenaAhora === escenaDeEspera
    readonly property bool esperandoAlAire: esperando && Studio.aire.transmitiendo
    function contar(minutos) {
        minutosDeCuenta = minutos
        Studio.uiGuardar("creadores.cuenta", minutos)
        anotar("cuenta", { minutos: minutos, sinDeshacer: true })
    }
    onEsperandoAlAireChanged: {
        if (esperandoAlAire && cuenta <= 0) anotar("cuenta", { minutos: minutosDeCuenta, sinDeshacer: true })
        else if (!esperandoAlAire && cuenta >= 0) anotar("cuenta", { sinDeshacer: true })
    }
    onCuentaChanged: if (cuenta === 0 && esperandoAlAire && !avisoCuenta) { avisoCuenta = true; toast(qsTr("Terminó la cuenta: pasá a la escena que sigue."), "warn"); sonar() }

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
        // La repetición abre el sonido y deja la pausa: en pausa no se repite.
        if (enPausa) { toast(qsTr("En pausa no se repite. Volvé primero."), "warn"); sonar(); return }
        // Lo guardado son los últimos segundos: con algo tapado ahí adentro, no se repite hasta que pase.
        if (tapado) { toast(qsTr("Estás tapado: no se repite nada."), "warn"); sonar(); return }
        const falta = Math.ceil((destapadoDesde + (segundosRepeticion + 2) * 1000 - Date.now()) / 1000)
        if (destapadoDesde > 0 && falta > 0) {
            toast(qsTr("Lo guardado para repetir tiene lo que tapaste. Se puede repetir en %1 segundos.").arg(falta), "warn")
            sonar()
            return
        }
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
        if (escenaAhora !== "" && escenaAhora !== nombreRepeticion && !esCallada(escenaAhora)) ultimaConVoz = escenaAhora
        // Otra escena elegida a mano termina la pausa; si en esa tampoco se habla, el micrófono sigue cerrado.
        if (enPausa && escenaDePausa !== "" && escenaAhora !== escenaDePausa)
            terminarPausa(false, escenaAhora !== nombreRepeticion && !esCallada(escenaAhora))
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
    readonly property string carpetaRecortes: url(avance.carpeta || "")
    function porMotivo(motivo) {
        return motivo === "sin_archivo" ? qsTr("no está la grabación en esta computadora")
             : motivo === "revisar" ? qsTr("falta que alguien lo mire")
             : motivo === "ajeno" ? qsTr("no está entre los momentos")
             : motivo === "sin_grabar" ? qsTr("ahí no se estaba grabando")
             : motivo === "cortada" ? qsTr("la grabación quedó cortada y ese pedazo no se puede leer") : qsTr("no se pudo cortar")
    }
    readonly property string porQueNo: {
        const que = porMotivo(avance.motivo)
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
    /// Cómo quedó cada uno al cortarlo: el que cambió después ya no es el del archivo.
    property var cortados: ({})
    function forma(m) { return JSON.stringify([m.titulo, m.desdeSeg, m.dura, m.camara]) }
    function recorteDe(m) { return avance.rutas && cortados[m.id] === forma(m) ? avance.rutas[m.id] || "" : "" }
    function url(ruta) { // en Windows la ruta no empieza con barra
        const r = String(ruta).split("\\").join("/")
        return r === "" ? "" : (r[0] === "/" ? "file://" : "file:///") + r.split("/").map(encodeURIComponent).join("/").replace("%3A", ":")
    }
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
        const c = {}
        for (const m of l) c[m.id] = forma(m)
        cortados = c
        pedirle("recortar", { momentos: l, idioma: Qt.locale().name.slice(0, 2) })
    }
    /// Lo que se le pide al complemento mientras arranca, para mandárselo cuando esté.
    property var pedidos: []
    function pedirle(control, args) {
        pedidos = pedidos.concat([[control, JSON.stringify(args)]])
        if (recortador.estado === "corriendo") mandarPedidos()
        else plugins.prender("recortes", true)
    }
    function mandarPedidos() {
        const l = pedidos
        pedidos = []
        porCortar = []
        for (const p of l) plugins.controlUi("recortes", p[0], p[1])
    }
    onRecortadorChanged: if (recortador && recortador.estado === "corriendo" && pedidos.length > 0) mandarPedidos()
    // --- Subir uno a YouTube ---------------------------------------------------------------------------
    // Privado: se mira allá y se publica desde la página de YouTube. Un vertical corto queda como Short.
    readonly property var yt: Studio.modulos.prendidos.youtube ? Studio.youtube : null
    readonly property var subida: yt && yt.upload && yt.upload.path ? yt.upload : null
    readonly property int subidaParte: subida && subida.total > 0 ? Math.floor(100 * subida.sent / subida.total) : 0
    function subir(m) {
        const ruta = recorteDe(m)
        if (ruta === "" || !yt) return
        if (!yt.loggedIn) { toast(qsTr("Primero conectá YouTube, en «Dónde sale»."), "warn"); return }
        yt.uploadRecording(ruta, String(m.titulo).slice(0, 100), tituloDeHoy, "private")
    }
    Connections {
        target: win.yt
        ignoreUnknownSignals: true
        function onVideoSubido(ruta, enlace) {
            const m = Studio.oficio.vista.privado.momentos.find(x => win.recorteDe(x) === ruta)
            if (m) win.anotar("momento", { id: m.id, subido: enlace, sinDeshacer: true })
        }
    }
    Connections {
        target: win.plugins
        ignoreUnknownSignals: true
        function onRespuesta(id, control, texto, ok) { if (id === "recortes" && !ok && control !== "ubicar") win.toast(texto, "error") }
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
    Component.onCompleted: {
        tituloDeHoy = String(Studio.uiValor("creadores.titulo") || "")
        conSonido = Studio.uiValor("creadores.sonido") === true
        minutosDeCuenta = Number(Studio.uiValor("creadores.cuenta")) || 5
    }

    transmision: ({
        privacidad: "public", titulo: tituloDeHoy, espera: qsTr("Ya empezamos"), grabar: true,
        // Con la escena de espera, que tiene la cuenta regresiva: la placa la taparía. Es un programa público: no
        // se pregunta cada noche.
        conEspera: true, escenaEspera: escenaDeEspera, calla: true, avisoPublico: "", caras: true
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
        izquierda: ["Canales", "Marcados"], centro: ["Programa", "Pauta", "ChatJuega", "Alertas", "Preguntas", "Titulo"], abajo: "Mando", derecha: ["ChatJunto"],
        titulos: { Canales: qsTr("Dónde sale"), Marcados: qsTr("Momentos"), ChatJunto: qsTr("Chat de todos"), Pauta: qsTr("Temas y meta"), ChatJuega: qsTr("El chat juega"), Alertas: qsTr("Alertas"), Preguntas: qsTr("Preguntas"), Titulo: qsTr("Título") },
        // Con retardo, cuánto falta para que lo de ahora se vea: hay que tenerlo presente al leer el chat.
        renglon: () => (escenaAhora !== "" ? qsTr("Se ve: %1").arg(escenaAhora) : "")
                       + (Studio.aire.transmitiendo && segundosReales > 0 ? " · " + qsTr("te ven %1 s después").arg(segundosReales) : ""),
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
            [ { que: "trabajo:ColoresPantalla", titulo: qsTr("Colores en pantalla"), ancho: 1 },
              { que: "trabajo:Alertas", titulo: qsTr("Alertas"), ancho: 1 },
              { que: "trabajo:Teclas", titulo: qsTr("Teclas con el juego adelante"), ancho: 1 } ] ] },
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
            [ { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 1 },
              { que: "trabajo:Rostros", titulo: qsTr("Tapar caras"), ancho: 1 } ] ] },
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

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
    function taparse() { Studio.salidas.ftbUi(!tapado, tapado ? 300 : 0, "bajar") }

    // --- La pausa ---------------------------------------------------------------------------------
    // Pone la escena de pausa y cierra el micrófono; volver deshace las dos cosas. Sin una escena de
    // pausa usa la placa. Si se elige otra escena a mano, la pausa se terminó igual.
    property string dePausa: ""
    property var cerrados: []
    readonly property bool enPausa: dePausa !== ""
    readonly property string escenaDePausa: escenas.find(e => /pausa|break/i.test(e)) || ""
    function pausar(micros, yaCallado) {
        if (enPausa) { terminarPausa(true); return }
        cerrados = yaCallado ? [] : micros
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
    function marcar(texto) { anotar("marcar", { titulo: texto }) }
    // Se avisa igual si lo marcó la ventana, el atajo con el juego adelante, el celular o el asistente.
    Connections {
        target: Studio.oficio
        ignoreUnknownSignals: true
        function onCambioDatos(accion) {
            if (accion !== "marcar") return
            win.toast(Studio.aire.recording ? qsTr("Momento marcado") : qsTr("Momento anotado. Sin grabar no se puede recortar."),
                      Studio.aire.recording ? "ok" : "warn")
        }
    }
    /// La tecla que marca aunque el juego esté adelante, o "" (en este sistema no hay, o se la sacaron).
    readonly property string teclaMarcar: {
        const a = Studio.acciones && Studio.acciones.globalesDisponibles ? Studio.acciones.atajos.find(x => x.accion === "oficio_marcar" && x.global) : null
        return a ? a.tecla : ""
    }

    // --- El retardo -------------------------------------------------------------------------------
    /// Los segundos que tarda en verse lo que pasa. «Privacidad» descarta lo que todavía no salió.
    readonly property int retardo: Number(Studio.settings.draft["stream.retardoS"]) || 0
    function ponerRetardo(s) {
        Studio.settings.setValue("stream.retardoS", s)
        const e = Studio.settings.apply()
        if (e) toast(e, "error")
    }
    Shortcut { sequence: "Ctrl+M"; enabled: !win.enInicio; onActivated: win.marcar("") }

    // --- Los colores de la meta y la votación en la escena ------------------------------------------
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
    }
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
        if (enPausa && escenaDePausa !== "" && escenaAhora !== escenaDePausa && escenaAhora !== dePausa) terminarPausa(false)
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
    readonly property string recorteTexto: porCortar.length > 0 ? qsTr("Preparando los recortes…")
        : avance.estado === "cortando" ? qsTr("Cortando: %1 de %2").arg(avance.hechos).arg(avance.total)
        : avance.estado === "listo" && avance.error ? qsTr("Listos %1 de %2. Uno no salió: %3").arg(avance.hechos).arg(avance.total).arg(avance.error)
        : avance.estado === "listo" ? qsTr("Listos: %1 recortes para subir.").arg(avance.hechos)
        : avance.estado === "error" ? qsTr("No salieron los recortes: %1").arg(avance.error) : ""
    property var porCortar: []
    /// Lo que ya se cortó, con sus nombres: si no cambió nada, no se ofrece hacerlo de nuevo.
    property string cortado: ""
    readonly property string porHacer: JSON.stringify(Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos.filter(m => m.desdeSeg >= 0).map(m => [m.id, m.titulo]) : [])
    readonly property bool alDia: avance.estado === "listo" && !avance.error && cortado === porHacer
    function recortar() {
        const l = Studio.oficio.vista.privado.momentos.filter(m => m.desdeSeg >= 0)
        if (l.length === 0 || !recortador) return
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
    /// Corta un solo destino; los demás siguen.
    function cortarUno(d) {
        confirm({ title: qsTr("¿Cortar solo %1?").arg(d.plataformaNombre || d.nombre), text: qsTr("Los demás siguen en vivo."),
                  accept: qsTr("Cortar"), reject: qsTr("Cancelar"),
                  action: function() { Studio.cuentas.vivos.cortarUi(d.uid) } })
    }
    Component.onCompleted: { tituloDeHoy = String(Studio.uiValor("creadores.titulo") || "") }

    transmision: ({
        privacidad: "public", titulo: tituloDeHoy, espera: qsTr("Ya empezamos"), conEspera: true, grabar: true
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
        empezar: qsTr("Salir en vivo"), guardados: qsTr("Tus programas"), enBlanco: qsTr("Programa en blanco"),
        pedido: qsTr("Armá el próximo capítulo igual que el último"),
        sugeridos: [qsTr("Buscá los mejores momentos"), qsTr("Escribí el título")],
        plantillas: {
            "streaming-juegos": [qsTr("Juego"), qsTr("Partida, cámara y chat")],
            "entrevista": [qsTr("Podcast con invitado"), qsTr("Charla con buen audio y video para redes")],
            "charla-chat": [qsTr("Charla con el chat"), qsTr("Vos y los mensajes")]
        }
    })
    trabajo: ({
        izquierda: ["Canales", "Marcados"], centro: ["Programa", "Pauta", "ChatJuega"], abajo: "Mando", derecha: ["ChatJunto"],
        titulos: { Canales: qsTr("Dónde sale"), Marcados: qsTr("Momentos"), ChatJunto: qsTr("Chat de todos"), Pauta: qsTr("Temas y meta"), ChatJuega: qsTr("El chat juega") },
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
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 } ] ] },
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
            { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("En vivo"),
          ayuda: qsTr("Todo junto, por si preferís esta vista. Para conducir es más cómoda la pantalla de trabajo."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 2 },
              { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Despedite, cortá la transmisión y la grabación, y hacé los recortes de lo que marcaste."),
          piezas: [
            { que: "trabajo:Canales", titulo: qsTr("Dónde sale"), ancho: 1 },
            { que: "trabajo:Marcados", titulo: qsTr("Momentos y recortes"), ancho: 1 } ] }
    ]
}

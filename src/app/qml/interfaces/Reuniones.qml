// La ventana de una reunión de trabajo, con gente en la sala y a distancia: los temas con su tiempo, lo que
// se acuerda con quién y para cuándo, y la minuta. Una reunión no se transmite: salir en vivo está en un paso
// aparte, y no en la pantalla de trabajo. La ventana es Guiada.qml.
import QtQuick
import BA
import "trabajo"

Guiada {
    id: reunion
    /// El enlace, el chat, quién pidió hablar y quiénes estuvieron: vive con la ventana, no con una pantalla.
    readonly property SalaReunion laSala: SalaReunion { parent: reunion.contentItem }
    /// La pieza que está recorriendo las escenas para poner o tapar algo (trabajo/EnCadaEscena.qml).
    property var turnoDeFuentes: null
    // Sin «Salidas»: de ahí se sale en vivo sin las tres confirmaciones de «Transmitir».
    avanzado: ["guion", "escenas", "entradas", "entradas_audio", "audio", "camaras", "medios", "graficos", "rotulos",
               "pantallas", "botonera", "asistente", "enlaces", "registro", "configuracion"]

    readonly property var vista: Studio.oficio && Studio.oficio.vista ? Studio.oficio.vista : ({})
    readonly property var temas: vista.temas || []
    readonly property bool enTema: temas.some(t => t.estado === "actual")
    readonly property bool quedanTemas: temas.some(t => t.estado === "pendiente" || t.estado === "a_medias")
    readonly property bool huboTemas: temas.some(t => t.estado === "hecho")
    /// Se tocó «Empezar» en una reunión sin temas.
    property bool empezada: false
    property real ultimoToque: 0
    /// Un segundo toque enseguida (o el pasador de diapositivas que rebota) no cierra el tema recién abierto.
    function pasar(accion) {
        if (Date.now() - ultimoToque < 1500) return
        ultimoToque = Date.now()
        const error = Studio.oficio.hacer(accion, {})
        if (error) Studio.notify(error, "error")
    }
    function empezar() {
        empezada = true
        // El guion se pone en marcha solo si no toca la imagen: empezar no puede cambiar lo que ven los de afuera.
        const bloques = Studio.evento.guionVm.guion.bloques || []
        if (conGuion && !enMarcha && bloques.length > 0 && bloques.every(b => (b.cues || []).every(c => c.tipo === "nota"))) avanzar()
        if (quedanTemas) pasar("siguiente")
    }
    /// Lo que toca ahora, en un solo botón: empezar, pasar de tema y, al final, terminar.
    function loQueToca() {
        if (!enTema && !huboTemas && !empezada && !enMarcha)
            return { texto: qsTr("Empezar la reunión"), icono: "▶", activo: quedanTemas || conGuion, hace: () => empezar() }
        const anterior = huboTemas ? { texto: qsTr("Volver al tema anterior"), hace: () => pasar("anterior") } : null
        if (enTema || quedanTemas)
            return { texto: quedanTemas ? qsTr("Siguiente tema") : qsTr("Cerrar el tema"), icono: "→", activo: true, anterior: anterior,
                     hace: () => pasar("siguiente") }
        return { texto: qsTr("Terminar"), icono: "✓", activo: true, anterior: anterior, peligro: false,
                 confirmar: [Studio.aire.recording ? qsTr("¿Terminar la reunión? Se deja de grabar y se abre la minuta.") : qsTr("¿Terminar la reunión? Se abre la minuta.")]
                            .concat(avisosAlCerrar(false)).join("\n\n"),
                 hace: () => terminar() }
    }
    /// Lo que pasa al cerrar la reunión («Terminar» o «Preparar la próxima»), para decirlo en la pregunta.
    function avisosAlCerrar(grabacion) {
        const lejos = laSala.aDistancia
        return [grabacion && Studio.aire.recording ? qsTr("Se deja de grabar.") : "",
                lejos === 1 ? qsTr("Queda 1 persona a distancia: se la despide, así no sigue viendo ni oyendo lo que se habla después. Si vuelve a tocar el enlace, espera hasta que la admitas.")
                : lejos > 1 ? qsTr("Quedan %1 personas a distancia: se las despide a todas, así no siguen viendo ni oyendo lo que se habla después. Si vuelven a tocar el enlace, esperan hasta que las admitas.").arg(lejos) : "",
                laSala.guardaTexto ? qsTr("Lo que se dice deja de quedar escrito.") : ""].filter(x => x !== "")
    }
    /// Alguien dijo «Sí, grabar» en esta reunión. Sin eso no graba nadie, tampoco el asistente ni «Grabar también»; las
    /// tres cosas de «Transmitir» no alcanzan, porque hablan de otra cosa. Dura hasta terminar o cambiar de reunión.
    property bool avisadoGrabar: false
    readonly property string laReunion: Studio.evento.guionVm.abierto || ""
    onLaReunionChanged: {
        avisadoGrabar = false
        // Lo que se dice no queda escrito de una reunión a otra, ni de un día para otro: se vuelve a prender en «Probar».
        if (laSala.dejarDeGuardarTexto()) Studio.notify(qsTr("Lo que se dice dejó de quedar escrito. Si hace falta, prendelo de nuevo en «Probar»."), "info")
    }
    /// Se pregunta antes de grabar: los de la sala no tienen otra forma de enterarse.
    function empezarAGrabar() {
        confirm({
            title: qsTr("¿Ya les avisaste que se graba?"),
            text: qsTr("Preguntá si alguien no quiere. A los que entraron por el enlace les aparece solo; a los de la sala, no."),
            accept: qsTr("Sí, grabar"), reject: qsTr("Todavía no"),
            action: function() { avisadoGrabar = true; if (!Studio.aire.recording) Studio.emision.toggleRecording() }
        })
    }
    // --- El tablero de la imagen ------------------------------------------------------------------
    readonly property var tablero: (vista.privado || {}).tablero || ({})
    readonly property bool conTablero: !!tablero.muestra && tablero.muestra !== "nada"
    /// Acompaña al tema de la ventana, salvo que le hayan elegido uno.
    readonly property string temaDelTablero: Theme.tema ? Theme.tema.id : ""
    readonly property bool otroTema: conTablero && tablero.sigue !== "no" && temaDelTablero !== "" && tablero.tema !== temaDelTablero
    onOtroTemaChanged: if (otroTema) Studio.oficio.hacer("tablero", { tema: temaDelTablero, sinDeshacer: true })
    /// Al salir en vivo, quién hace qué y lo decidido dejan de verse: son de la reunión, no del público.
    readonly property bool alPublico: Studio.aire.transmitiendo
    onAlPublicoChanged: {
        olvidarDichos()
        if (!alPublico || (tablero.muestra !== "tareas" && tablero.muestra !== "decisiones")) return
        if (!Studio.oficio.hacer("tablero", { muestra: "ahora", sinDeshacer: true })) Studio.notify(qsTr("El tablero volvió al tema de ahora: la reunión se está viendo en internet."), "info")
    }
    /// Lo que se confirma en «Transmitir» (trabajo/TransmitirReunion.qml). Vale para esa vez: al irse de ese paso, o al
    /// salir en vivo, se vuelve a preguntar.
    property var dichos: [false, false, false]
    readonly property bool enTransmitir: preparando && !enInicio && paso === pasos.length - 1
    onEnTransmitirChanged: if (!enTransmitir) olvidarDichos()
    function olvidarDichos() { dichos = [false, false, false] }
    /// Cerrar la reunión deja todo como para la próxima: sin grabar, sin nadie a distancia, sin guardar lo que se
    /// dice, con el guion parado y sin el «Sí, grabar» de esta. Lo hacen «Terminar» y «Preparar la próxima», la toque
    /// quien la toque (la ventana o el asistente).
    function cerrarLaReunion() {
        if (Studio.aire.recording) Studio.emision.toggleRecording()
        laSala.despedirATodos()
        laSala.dejarDeGuardarTexto()
        if (enMarcha) corridaVm.parar()
        empezada = false
        avisadoGrabar = false
    }
    /// Cada «Preparar la próxima» sube el número de la reunión en el motor: ahí se cierra la anterior.
    readonly property string reunionYNumero: laReunion + "|" + ((vista.privado || {}).numero || 0)
    property string reunionYNumeroVisto: ""
    onReunionYNumeroChanged: {
        const [r, n] = reunionYNumero.split("|"), [rv, nv] = reunionYNumeroVisto.split("|")
        reunionYNumeroVisto = reunionYNumero
        if (r === "" || r !== rv || !(+n > +nv) || +nv === 0) return
        cerrarLaReunion()
    }
    function terminar() {
        cerrarLaReunion()
        paso = pasos.findIndex(p => p.minuta === true)
        preparando = true
    }
    transmision: ({
        privacidad: "unlisted", avisoPublico: qsTr("Cualquiera va a poder ver y oír la reunión."),
        conEspera: true, grabar: false,
        caras: true, // en «Salir en vivo» se pueden tapar las caras: puede haber quien no quiera aparecer
        falta: reunion.dichos.every(d => d) ? "" : qsTr("Una reunión no sale a internet sin avisar: antes confirmá las tres cosas en «Transmitir»."),
        faltaGrabar: reunion.avisadoGrabar ? "" : qsTr("Antes de grabar hay que avisarles a todos. Tocá «Grabar» y confirmá que ya lo saben.")
    })
    inicio: ({
        arte: "Reuniones", ancha: false, letra: "Figtree-Bold", texto: "Figtree",
        temas: [
            { id: "coral", nombre: qsTr("Coral"),
              color: { fondo: "#ffffff", tinta: "#1c2326", tenue: "#566166", principal: "#ff7657", sobrePrincipal: "#1c1210",
                       acento: "#0f5c63", sobreAcento: "#ffffff", tarjeta: "#f3f5f5", linea: "#dde3e4" } },
            { id: "bosque", nombre: qsTr("Bosque"),
              color: { fondo: "#fbfcfa", tinta: "#17261f", tenue: "#54655c", principal: "#1f6350", sobrePrincipal: "#f3fbf7",
                       acento: "#f2b84b", sobreAcento: "#1f1705", tarjeta: "#eff5f1", linea: "#d5e3db" } },
            { id: "ciruela", nombre: qsTr("Ciruela"),
              color: { fondo: "#fdfafb", tinta: "#2b1522", tenue: "#6d5563", principal: "#6d2e55", sobrePrincipal: "#fff3f8",
                       acento: "#f4a68f", sobreAcento: "#2b1522", tarjeta: "#f7eff3", linea: "#e6d4dd" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#14191b", tinta: "#f0f4f4", tenue: "#a3b0b2", principal: "#26454a", sobrePrincipal: "#f1f8f8",
                       acento: "#ff7657", sobreAcento: "#1c1210", tarjeta: "#1d2527", linea: "#35474a" } }
        ],
        titulo: qsTr("¿Con quién te reunís?"), bajada: qsTr("Un enlace para entrar, los temas con su tiempo y la minuta escrita."),
        empezar: qsTr("Empezar una reunión"), guardados: qsTr("Tus reuniones"), enBlanco: qsTr("Reunión en blanco"),
        pedido: qsTr("Armá la reunión del lunes con los temas pendientes"),
        sugeridos: [qsTr("Resumime la de ayer"), qsTr("Mandá el enlace a todos")],
        plantillas: {
            "reunion-chica": [qsTr("Reunión chica"), qsTr("Hasta diez personas")],
            "reunion-hibrida": [qsTr("Sala y remotos"), qsTr("Unos en la mesa, otros en su casa")],
            "directorio": [qsTr("Directorio"), qsTr("Temas, documentos y minuta")],
            "presentacion-cliente": [qsTr("Presentar a un cliente"), qsTr("Tu pantalla y tu cámara")]
        }
    })
    trabajo: ({
        izquierda: ["Temas", "GenteReunion"], centro: ["Programa"], abajo: "Escenas", derecha: ["Acuerdos"],
        titulos: { Temas: qsTr("Temas"), GenteReunion: qsTr("A distancia"), Acuerdos: qsTr("Lo que se acuerda") },
        empezar: qsTr("Empezar la reunión"), seguir: qsTr("Siguiente"), principal: () => reunion.loQueToca(), enVivo: false, microfonos: true,
        pedido: qsTr("Anotá que Laura manda el presupuesto el viernes")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Escribí los temas con sus minutos, tocalos para corregirlos y sumá lo que haya que leer antes."),
          piezas: [
            { que: "trabajo:TemasPreparar", titulo: qsTr("Temas"), ancho: 3 },
            { que: "trabajo:DocumentosReunion", titulo: qsTr("Documentos"), ancho: 2 } ] },
        { titulo: qsTr("Invitar"),
          ayuda: qsTr("Mandá un solo enlace. Los que llegan esperan hasta que los dejes entrar."),
          piezas: [
            { que: "trabajo:Invitar", titulo: qsTr("La invitación"), ancho: 3 },
            { que: "trabajo:GenteDetalle", titulo: qsTr("Quién llegó"), ancho: 2 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Fijate que se vea la mesa entera y que el sonido se mueva cuando habla el que está más lejos."),
          piezas: [
            { que: "trabajo:ReunionLista", titulo: qsTr("¿Está todo listo?"), ancho: 2 },
            [ { que: "programa", titulo: qsTr("Lo que ven los de afuera"), ancho: 3, alto: 3 },
              { que: "trabajo:Lectura", titulo: qsTr("Subtítulos"), ancho: 3, alto: 2 } ],
            [ { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 2 },
              { que: "trabajo:SonidoReunion", titulo: qsTr("Sonido"), ancho: 2 },
              { que: "trabajo:Microfonos", titulo: qsTr("Micrófonos de la mesa"), ancho: 2 } ] ] },
        { titulo: qsTr("Mostrar"),
          ayuda: qsTr("Poné a la vista el tema de ahora y tapá lo que no tiene que salir de tu pantalla, en la escena que quieras y sin mostrársela a nadie."),
          piezas: [
            { que: "trabajo:Tapar", titulo: qsTr("Tapar una parte de la imagen"), ancho: 3 },
            { que: "trabajo:Tablero", titulo: qsTr("Tablero de la reunión"), ancho: 2 } ] },
        { titulo: qsTr("Reunión"),
          ayuda: qsTr("Durante la reunión: un documento, otra escena o quién está del otro lado."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que ven los de afuera"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "trabajo:MostrarDocumento", titulo: qsTr("Mostrar un documento"), ancho: 2, alto: 2 },
              { que: "trabajo:GenteDetalle", titulo: qsTr("A distancia"), ancho: 2, alto: 3 } ] ] },
        { titulo: qsTr("Terminar"), minuta: true,
          ayuda: qsTr("Completá lo que falte, mandá la minuta y dejá la página para el que no pudo venir."),
          piezas: [
            { que: "trabajo:Minuta", titulo: qsTr("La minuta"), ancho: 3 },
            { que: "trabajo:PaginaReunion", titulo: qsTr("Página de la reunión"), ancho: 2 } ] },
        { titulo: qsTr("Transmitir"),
          ayuda: qsTr("Una reunión no sale a internet. Usá esto solo si alguien decidió que la vea gente de afuera, y avisales a todos antes."),
          piezas: [
            { que: "trabajo:TransmitirReunion", titulo: qsTr("Salir en vivo"), ancho: 1 } ] }
    ]
}

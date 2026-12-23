// La ventana de un congreso, una charla, un panel, un webinar o un lanzamiento con público.
// Los pasos y el botón principal: la ventana es Guiada.qml y la agenda, oficio/Agenda.cpp.
import QtQuick
import BA

Guiada {
    id: ventana
    readonly property var agenda: Studio.oficio.vista.privado || ({})
    readonly property var enCurso: agenda.enCurso || null
    function charla(id) { return (agenda.charlas || []).find(c => c.id === id) || null }
    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
    }
<<<<<<< HEAD
    /// Con el vivo andando, la placa acompaña a la agenda: se pone en la pausa, con la hora de volver,
    /// y se saca al empezar una charla. Nadie habla diez minutos detrás de una placa.
    function empezarLa(c) {
        hacer("empezar", { id: c.id })
        if (!Studio.aire.transmitiendo) return
        if (c.tipo !== "pausa") { if (Studio.salidas.placa.placa) Studio.salidas.placaUi(false, "", "", 600); return }
=======
    /// Con el vivo andando, la imagen acompaña a la agenda: en la pausa va la escena del programa, si
    /// se la creó, o la placa con la hora de volver; al empezar una charla se vuelve a lo de antes.
    /// Nadie habla diez minutos detrás de una placa.
    readonly property string escenaPrograma: qsTr("Programa") // el nombre con que la crea trabajo/EnLaImagen
    property string antesDeLaPausa: ""
    function empezarLa(c) {
        hacer("empezar", { id: c.id })
        if (!Studio.aire.transmitiendo) return
        if (c.tipo !== "pausa") {
            if (Studio.salidas.placa.placa) Studio.salidas.placaUi(false, "", "", 600)
            if (antesDeLaPausa !== "" && Studio.currentScene === escenaPrograma) Studio.escenas.takeScene(antesDeLaPausa)
            antesDeLaPausa = ""
            return
        }
        if (escenas.includes(escenaPrograma)) {
            if (Studio.currentScene !== escenaPrograma) { antesDeLaPausa = Studio.currentScene; Studio.escenas.takeScene(escenaPrograma) }
            Studio.notify(qsTr("El programa tapa la imagen, no el sonido: cerrá los micrófonos."), "info")
            return
        }
>>>>>>> origin/claude/project-thread-ef9bw1
        const fila = (agenda.charlas || []).filter(x => x.dia === c.dia && x.sala === c.sala && x.estado !== "cancelada")
        const despues = fila[fila.findIndex(x => x.id === c.id) + 1]
        Studio.salidas.placaUi(true, despues ? qsTr("Volvemos a las %1").arg(despues.horaEstimada) : qsTr("Pausa"), "", 600)
        Studio.notify(qsTr("La placa tapa la imagen, no el sonido: cerrá los micrófonos."), "info")
    }
<<<<<<< HEAD
=======
    // La cartelera (plugins/cartelera) toma el tema de la ventana, salvo que se le elija uno.
    readonly property string temaDeLaCartelera: (agenda.pantalla || {}).temaVentana || ""
    function avisarTema() { if (tema && (agenda.charlas || []).length > 0 && temaDeLaCartelera !== tema.id) hacer("pantalla", { temaVentana: tema.id, sinDeshacer: true }) }
    onTemaChanged: avisarTema()
    onAgendaChanged: avisarTema()
>>>>>>> origin/claude/project-thread-ef9bw1
    /// La escena que ve el público, para contar solo los logos: al aire o grabando, y sin una placa encima.
    readonly property string escenaVista: (Studio.aire.transmitiendo || Studio.aire.recording) && !Studio.salidas.placa.placa ? Studio.currentScene : ""
    readonly property string escenasConLogo: (agenda.auspiciantes || []).map(a => a.escena || "").join("|")
    function contarLogos() { if (escenasConLogo.replace(/\|/g, "") !== "") hacer("auspicio_escena", { escena: escenaVista, sinDeshacer: true }) }
    onEscenaVistaChanged: contarLogos()
    onEscenasConLogoChanged: contarLogos()
    /// Empezar la que sigue o terminar la que está. Terminar antes de tiempo se pregunta: la barra
    /// espaciadora hace lo mismo que el botón.
    function botonPrincipal() {
        const actual = enCurso && enCurso.actual ? charla(enCurso.actual) : null
        if (actual) {
            const quedan = Math.floor((actual.terminaMs - Reloj.ahora) / 60000)
            return { texto: actual.tipo === "pausa" ? qsTr("Terminar la pausa") : qsTr("Terminar la charla"), icono: "■", activo: true,
                     confirmar: quedan >= 2 ? qsTr("¿Terminar «%1»? Le quedan %2 minutos.").arg(actual.titulo).arg(quedan) : "",
                     hace: () => hacer("terminar", { id: actual.id }) }
        }
        const sigue = enCurso && enCurso.sigue ? charla(enCurso.sigue) : null
        if (sigue)
            return { texto: sigue.tipo === "pausa" ? qsTr("Empezar la pausa") : qsTr("Empezar la charla que sigue"), icono: "▶", activo: true,
                     confirmar: sigue.inicioMs - Reloj.ahora > 15 * 60000 ? qsTr("«%1» está anunciada a las %2. ¿Empezarla ahora?").arg(sigue.titulo).arg(sigue.hora) : "",
                     hace: () => empezarLa(sigue) }
        // Sin programa cargado (un webinar de una sola persona), el guion.
        return { texto: conGuion && !enMarcha ? qsTr("Empezar el evento") : qsTr("Siguiente"), icono: "→", activo: true, confirmar: "", hace: () => avanzar() }
    }
    transmision: ({
        titulo: (Array.from(Studio.configuraciones.lista).find(p => p.activa) || { nombre: "" }).nombre,
        espera: qsTr("Ya empezamos"), conEspera: true, grabar: true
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
        izquierda: ["Agenda"], centro: ["Programa"], abajo: "Escenas", derecha: ["Laminas", "Preguntas"],
        titulos: { Agenda: qsTr("Agenda"), Preguntas: qsTr("Preguntas del público") },
        empezar: qsTr("Empezar el evento"), seguir: qsTr("Siguiente"), principal: ventana.botonPrincipal,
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
<<<<<<< HEAD
            { que: "trabajo:Auspiciantes", titulo: qsTr("Auspiciantes"), ancho: 2 } ] },
=======
            [ { que: "trabajo:Auspiciantes", titulo: qsTr("Auspiciantes"), ancho: 2, alto: 1 },
              { que: "trabajo:EnLaImagen", titulo: qsTr("El programa en la imagen"), ancho: 2, alto: 1 } ] ] },
>>>>>>> origin/claude/project-thread-ef9bw1
        { titulo: qsTr("Oradores"),
          ayuda: qsTr("Probá a cada uno antes de que le toque: cámara, sonido y láminas. Los que hablan a distancia entran con el enlace."),
          piezas: [
            { que: "trabajo:Oradores", titulo: qsTr("Quién está listo"), ancho: 6 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 4 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 4 } ],
            [ { que: "tarjeta:Guests", titulo: qsTr("Enlace para oradores"), ancho: 6 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 6 },
              { que: "trabajo:RelojOrador", titulo: qsTr("Reloj del orador"), ancho: 6, alto: 2 } ] ] },
        { titulo: qsTr("Recibir"),
          ayuda: qsTr("Marcá a quien llega. Al que no está en la lista lo podés anotar en el momento."),
<<<<<<< HEAD
          piezas: [ { que: "trabajo:Puerta", titulo: qsTr("La puerta") } ] },
=======
          piezas: [
            { que: "trabajo:Puerta", titulo: qsTr("La puerta"), ancho: 3 },
            { que: "trabajo:Papeles", titulo: qsTr("Credenciales y certificados"), ancho: 2 } ] },
>>>>>>> origin/claude/project-thread-ef9bw1
        { titulo: qsTr("En vivo"),
          ayuda: qsTr("Empezá y terminá cada charla en la agenda: el reloj, la página y el nombre en pantalla la siguen."),
          piezas: [
            { que: "trabajo:Agenda", titulo: qsTr("Agenda"), ancho: 2 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "trabajo:Laminas", titulo: qsTr("Láminas"), ancho: 2 } ] ] },
        { titulo: qsTr("Preguntas"),
          ayuda: qsTr("Elegí qué pregunta se responde y mostrala en pantalla."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            { que: "trabajo:Preguntas", titulo: qsTr("Preguntas del público"), ancho: 2 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación, separá el video de cada charla y publicalo."),
          piezas: [
            [ { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 2 },
              { que: "trabajo:Auspiciantes", titulo: qsTr("Cuánto se vio cada auspiciante"), ancho: 2 } ],
<<<<<<< HEAD
            { que: "trabajo:Cortes", titulo: qsTr("El video de cada charla"), ancho: 3 } ] }
=======
            [ { que: "trabajo:Cortes", titulo: qsTr("El video de cada charla"), ancho: 3, alto: 3 },
              { que: "trabajo:Papeles", titulo: qsTr("Credenciales y certificados"), ancho: 3, alto: 2 } ] ] }
>>>>>>> origin/claude/project-thread-ef9bw1
    ]
}

// La ventana de una charla, un panel, un webinar o un lanzamiento con público.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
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
        centro: ["Programa"], abajo: "Escenas", derecha: ["Preguntas", "Laminas"],
        titulos: { Preguntas: qsTr("Preguntas del público") },
        empezar: qsTr("Empezar el evento"), seguir: qsTr("Siguiente lámina"), principal: "lamina",
        pedido: qsTr("Avisale al orador que le quedan 5 minutos")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el evento desde una plantilla y sumá las presentaciones."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus eventos"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Presentaciones y documentos"), ancho: 1 } ] ] },
        { titulo: qsTr("Difundir"),
          ayuda: qsTr("Armá la página del evento con el programa y el enlace."),
          piezas: [
            { que: "control:PanelEventoWeb", titulo: qsTr("Página del evento"), ancho: 1 } ] },
        { titulo: qsTr("Oradores"),
          ayuda: qsTr("Pasá el enlace a los que hablan a distancia y probá cómo se ven y se escuchan."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ],
            [ { que: "tarjeta:Guests", titulo: qsTr("Enlace para oradores"), ancho: 1 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ] ] },
        { titulo: qsTr("En vivo"),
          ayuda: qsTr("Con «Siguiente» avanza el guion. Las láminas se pasan a la derecha."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Carrusel", titulo: qsTr("Láminas"), ancho: 2 } ] ] },
        { titulo: qsTr("Preguntas"),
          ayuda: qsTr("Elegí qué pregunta se responde y mostrala en pantalla."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            { que: "control:PanelPreguntas", titulo: qsTr("Preguntas del público"), ancho: 2 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelDocumentos", titulo: qsTr("Material para el público"), ancho: 2 } ] }
    ]
}

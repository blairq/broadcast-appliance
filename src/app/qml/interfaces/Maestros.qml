// La ventana del docente que da clase en el aula y a distancia.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Maestros", ancha: false, letra: "Baloo2-Bold", texto: "Nunito",
        temas: [
            { id: "recreo", nombre: qsTr("Recreo"),
              color: { fondo: "#ffffff", tinta: "#14213d", tenue: "#51607d", principal: "#1d56c9", sobrePrincipal: "#ffffff",
                       acento: "#ffc93c", sobreAcento: "#14213d", tarjeta: "#eef3fd", linea: "#d3def5" } },
            { id: "pizarron", nombre: qsTr("Pizarrón"),
              color: { fondo: "#0f221d", tinta: "#f1f7f3", tenue: "#a9c2b7", principal: "#17493d", sobrePrincipal: "#f4fbf7",
                       acento: "#ffd166", sobreAcento: "#1c1a0c", tarjeta: "#17332b", linea: "#2a5145" } },
            { id: "cuaderno", nombre: qsTr("Cuaderno"),
              color: { fondo: "#fffaf0", tinta: "#2a2320", tenue: "#6b5d55", principal: "#c8452f", sobrePrincipal: "#fff8ef",
                       acento: "#1d4e89", sobreAcento: "#ffffff", tarjeta: "#fbf0df", linea: "#ead9c0" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#0e1424", tinta: "#eef2fb", tenue: "#a6b1ca", principal: "#1d2f5e", sobrePrincipal: "#f2f5fd",
                       acento: "#ffc93c", sobreAcento: "#14213d", tarjeta: "#182138", linea: "#2c3a5e" } }
        ],
        titulo: qsTr("¿Qué clase vas a dar hoy?"), bajada: qsTr("Elegí una y arrancá. Lo demás ya está armado."),
        lema: qsTr("Los que están en el aula y los que están en casa, en la misma clase."), // la pantalla de carga
        empezar: qsTr("Empezar una clase"), guardados: qsTr("Tus clases"), enBlanco: qsTr("Clase en blanco"),
        pedido: qsTr("Armá una clase de 40 minutos sobre la célula"),
        sugeridos: [qsTr("Repetí la clase de ayer"), qsTr("Preparame un repaso")],
        plantillas: {
            "clase-hibrida": [qsTr("Clase híbrida"), qsTr("Alumnos en el aula y en su casa")],
            "clase-grabada": [qsTr("Clase grabada"), qsTr("Vos y tus láminas, sin alumnos")],
            "taller": [qsTr("Taller"), qsTr("Todos se ven y participan")],
            "webinar": [qsTr("Clase o charla online"), qsTr("Con inscriptos, preguntas y material")]
        }
    })
    trabajo: ({
        centro: ["Programa"], abajo: "Escenas", derecha: ["Remotos", "Preguntas"],
        titulos: { Remotos: qsTr("En casa") },
        empezar: qsTr("Empezar la clase"), seguir: qsTr("Siguiente lámina"), principal: "lamina",
        pedido: qsTr("Mostrá otro ejemplo con una torta")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la clase desde una plantilla o abrí una anterior, y sumá los materiales."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus clases"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Materiales"), ancho: 1 } ] ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Fijate que se vea y se escuche bien, y pasá el enlace a los alumnos que están en su casa."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 } ],
            [ { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 2 },
              { que: "tarjeta:Guests", titulo: qsTr("Alumnos a distancia"), ancho: 1 } ] ] },
        { titulo: qsTr("Asistencia"),
          ayuda: qsTr("Dejá pasar a los que esperan y marcá quién vino."),
          piezas: [
            { que: "control:PanelPadron", titulo: qsTr("Alumnos"), ancho: 2 },
            { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ] },
        { titulo: qsTr("Dar la clase"),
          ayuda: qsTr("Con «Siguiente» avanza el guion. También podés tocar una escena o pasar las páginas del PDF."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Pdf", titulo: qsTr("PDF"), ancho: 2 } ] ] },
        { titulo: qsTr("Preguntas"),
          ayuda: qsTr("Elegí qué pregunta se responde y mostrala en pantalla."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            { que: "control:PanelPreguntas", titulo: qsTr("Preguntas de los alumnos"), ancho: 2 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la grabación y dejá los materiales para el que faltó."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 2 } ] }
    ]
}

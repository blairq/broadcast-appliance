// La ventana de quien transmite una misa, un culto o una celebración.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Iglesias", ancha: false, letra: "Marcellus-Regular", texto: "SourceSans3",
        temas: [
            { id: "vitral", nombre: qsTr("Vitral"),
              color: { fondo: "#fffdfa", tinta: "#2b0d1f", tenue: "#6b4f60", principal: "#5a1537", sobrePrincipal: "#fff3e2",
                       acento: "#e8a62b", sobreAcento: "#2b0d1f", tarjeta: "#f8eef1", linea: "#e8d3db" } },
            { id: "adviento", nombre: qsTr("Adviento"),
              color: { fondo: "#fcfbfe", tinta: "#221539", tenue: "#5d5273", principal: "#41276b", sobrePrincipal: "#f7f0ff",
                       acento: "#d9ad4f", sobreAcento: "#221539", tarjeta: "#f3effa", linea: "#ddd3ec" } },
            { id: "piedra", nombre: qsTr("Piedra"),
              color: { fondo: "#faf9f5", tinta: "#23291f", tenue: "#5c6556", principal: "#55674f", sobrePrincipal: "#fbfbf4",
                       acento: "#b98a35", sobreAcento: "#1d1706", tarjeta: "#f0f0e8", linea: "#dadccf" } },
            { id: "vigilia", nombre: qsTr("Vigilia"),
              color: { fondo: "#150c12", tinta: "#f8eee6", tenue: "#c0a9b0", principal: "#331226", sobrePrincipal: "#fbeee0",
                       acento: "#f0b94a", sobreAcento: "#2b0d1f", tarjeta: "#24141d", linea: "#46283a" } }
        ],
        titulo: qsTr("¿Qué van a celebrar?"), bajada: qsTr("La música, las lecturas y las cámaras, listas en un lugar."),
        empezar: qsTr("Empezar una celebración"), guardados: qsTr("Celebraciones guardadas"), enBlanco: qsTr("Celebración en blanco"),
        pedido: qsTr("Buscá las lecturas del domingo y ponelas en orden"),
        sugeridos: [qsTr("Repetí la misa del domingo"), qsTr("Agregá un canto de entrada")],
        plantillas: {
            "misa": [qsTr("Misa"), qsTr("Lecturas, cantos y homilía")],
            "culto": [qsTr("Culto con alabanza"), qsTr("Letras en pantalla y mensaje")],
            "casamiento": [qsTr("Casamiento"), qsTr("Entrada, votos y familia lejos")],
            "ceremonia": [qsTr("Otra celebración"), qsTr("Bautismo, oración o fiesta patronal")]
        }
    })
    trabajo: ({
        izquierda: ["Momentos"], centro: ["Programa"], abajo: "Escenas", derecha: ["Laminas"],
        titulos: { Momentos: qsTr("La celebración"), Laminas: qsTr("Letras y lecturas") },
        empezar: qsTr("Empezar la celebración"), seguir: qsTr("Próxima letra"), principal: "lamina",
        pedido: qsTr("Poné el salmo en letra más grande")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la celebración desde la plantilla o abrí una anterior, y cargá las lecturas."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus celebraciones"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Lecturas y textos"), ancho: 1 } ] ] },
        { titulo: qsTr("Música"),
          ayuda: qsTr("Poné en orden las canciones y la música de la celebración."),
          piezas: [
            { que: "control:PanelPlaylist", titulo: qsTr("Canciones"), ancho: 2 },
            { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Fijate que se vean las cámaras y que la música no sature."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            [ { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] ] },
        { titulo: qsTr("Celebrar"),
          ayuda: qsTr("Con «Siguiente» pasa cada momento. Las letras y lecturas en láminas se pasan a la derecha."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Carrusel", titulo: qsTr("Láminas"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación, y compartí el enlace con las familias."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 2 } ] }
    ]
}

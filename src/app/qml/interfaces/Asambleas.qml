// La ventana de una asamblea con quórum y votación: sindicatos, clubes, cooperativas y consorcios.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Asambleas", ancha: true, letra: "BarlowCondensed-Bold", texto: "Barlow",
        temas: [
            { id: "voto", nombre: qsTr("Voto"),
              color: { fondo: "#ffffff", tinta: "#241414", tenue: "#6a5252", principal: "#c22f1d", sobrePrincipal: "#ffffff",
                       acento: "#1b2a49", sobreAcento: "#ffffff", tarjeta: "#f7f1f0", linea: "#e6d8d6" } },
            { id: "barrio", nombre: qsTr("Barrio"),
              color: { fondo: "#ffffff", tinta: "#12292c", tenue: "#4d6467", principal: "#1b6d75", sobrePrincipal: "#f1fcfd",
                       acento: "#f2a93b", sobreAcento: "#241703", tarjeta: "#eff6f6", linea: "#d0e3e4" } },
            { id: "cooperativa", nombre: qsTr("Cooperativa"),
              color: { fondo: "#fdfdf9", tinta: "#1b2a17", tenue: "#566650", principal: "#2f6b35", sobrePrincipal: "#f6fdf3",
                       acento: "#f0c43a", sobreAcento: "#1f1a04", tarjeta: "#f1f6ec", linea: "#d6e3cf" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#171212", tinta: "#f8efed", tenue: "#bcaaa7", principal: "#4d1712", sobrePrincipal: "#fff1ee",
                       acento: "#ff8a6b", sobreAcento: "#2a0b05", tarjeta: "#231b1a", linea: "#453130" } }
        ],
        titulo: qsTr("¿Qué se decide hoy?"), bajada: qsTr("Quién vino, si hay quórum y cómo salió cada voto."),
        empezar: qsTr("Convocar una asamblea"), guardados: qsTr("Asambleas guardadas"), enBlanco: qsTr("Asamblea en blanco"),
        pedido: qsTr("Cargá el padrón de socios"),
        sugeridos: [qsTr("Repetí la del año pasado"), qsTr("Escribí la convocatoria")],
        plantillas: {
            "asamblea-votacion": [qsTr("Asamblea con votación"), qsTr("Padrón, quórum y resultado")],
            "asamblea-remota": [qsTr("Asamblea a distancia"), qsTr("Votan desde su casa")],
            "consorcio": [qsTr("Consorcio o club"), qsTr("Propietarios o socios, por mayoría o porcentaje")]
        }
    })
    trabajo: ({
        izquierda: ["Quorum", "Remotos"], centro: ["Programa", "Votacion"], abajo: "Escenas", derecha: ["Orden", "Palabra"],
        titulos: { Remotos: qsTr("Van llegando") },
        empezar: qsTr("Empezar la asamblea"), seguir: qsTr("Siguiente"), principal: "avanzar",
        pedido: qsTr("¿Quiénes no votaron todavía?")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la asamblea desde una plantilla, y cargá el balance y los demás documentos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus asambleas"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Documentos"), ancho: 1 } ] ] },
        { titulo: qsTr("Convocar"),
          ayuda: qsTr("Cargá los puntos a tratar y la página con la convocatoria."),
          piezas: [
            { que: "control:PanelOrdenDelDia", titulo: qsTr("Orden del día"), ancho: 2 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Convocatoria"), ancho: 2 } ] },
        { titulo: qsTr("Acreditar"),
          ayuda: qsTr("Marcá quién llegó, en la puerta o a distancia. Con eso se cuenta el quórum."),
          piezas: [
            { que: "control:PanelPadron", titulo: qsTr("Padrón"), ancho: 2 },
            [ { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 },
              { que: "tarjeta:Guests", titulo: qsTr("Participan a distancia"), ancho: 1 } ] ] },
        { titulo: qsTr("Tratar"),
          ayuda: qsTr("Con «Siguiente» avanza el guion. La lista de oradores ordena la palabra."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Speakers", titulo: qsTr("Uso de la palabra"), ancho: 2 } ] ] },
        { titulo: qsTr("Votar"),
          ayuda: qsTr("Abrí y cerrá cada votación, con el resultado a la vista."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            { que: "control:PanelVotacion", titulo: qsTr("Votación"), ancho: 2 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la grabación y generá el informe para el acta."),
          piezas: [
            { que: "control:PanelInformes", titulo: qsTr("Informe de la asamblea"), ancho: 2 },
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 } ] }
    ]
}

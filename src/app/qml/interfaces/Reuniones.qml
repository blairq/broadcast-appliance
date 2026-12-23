// La ventana de una reunión de trabajo, con gente en la sala y a distancia.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Reuniones", ancha: false, letra: "Figtree-Bold", texto: "Figtree",
        color: { fondo: "#ffffff", tinta: "#1c2326", tenue: "#566166", principal: "#ff7657", sobrePrincipal: "#1c1210",
                 acento: "#0f5c63", sobreAcento: "#ffffff", tarjeta: "#f3f5f5", linea: "#dde3e4" },
        titulo: qsTr("¿Con quién te reunís?"), bajada: qsTr("Un enlace, una sala, y queda grabada."),
        empezar: qsTr("Empezar una reunión"), guardados: qsTr("Tus reuniones"), enBlanco: qsTr("Reunión en blanco"),
        pedido: qsTr("Armá la reunión del lunes con los temas pendientes"),
        sugeridos: [qsTr("Resumime la de ayer"), qsTr("Mandá el enlace a todos")],
        plantillas: {
            "reunion-chica": [qsTr("Reunión chica"), qsTr("Hasta diez personas")],
            "reunion-hibrida": [qsTr("Sala y remotos"), qsTr("Unos en la mesa, otros en su casa")]
        }
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la reunión desde una plantilla o abrí una anterior, y sumá los documentos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus reuniones"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Documentos"), ancho: 1 } ] ] },
        { titulo: qsTr("Invitar"),
          ayuda: qsTr("Pasá el enlace y dejá entrar a los que esperan."),
          piezas: [
            { que: "tarjeta:Guests", titulo: qsTr("Enlace para entrar"), ancho: 1 },
            { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Fijate que se vea y se escuche bien antes de empezar."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            [ { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] ] },
        { titulo: qsTr("Reunión"),
          ayuda: qsTr("Tocá una escena para cambiar lo que se ve. La lista de oradores ordena la palabra."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Pdf", titulo: qsTr("PDF"), ancho: 2 },
              { que: "tarjeta:Speakers", titulo: qsTr("Uso de la palabra"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la grabación y compartí los documentos."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 2 } ] }
    ]
}

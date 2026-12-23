// La ventana de quien transmite juegos o graba un podcast.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Creadores", ancha: true, letra: "Rubik-Bold", texto: "Rubik",
        color: { fondo: "#101218", tinta: "#f5f6fa", tenue: "#a9afc0", principal: "#1b1f2a", sobrePrincipal: "#f5f6fa",
                 acento: "#ff4d8d", sobreAcento: "#1a0410", tarjeta: "#1b1f2a", linea: "#31374a" },
        titulo: qsTr("¿Qué sale hoy?"), bajada: qsTr("Elegí, probá y salí en vivo."),
        empezar: qsTr("Salir en vivo"), guardados: qsTr("Tus programas"), enBlanco: qsTr("Programa en blanco"),
        pedido: qsTr("Armá el próximo capítulo igual que el último"),
        sugeridos: [qsTr("Buscá los mejores momentos"), qsTr("Escribí el título")],
        plantillas: {
            "streaming-juegos": [qsTr("Juego"), qsTr("Partida, cámara y chat")],
            "entrevista": [qsTr("Podcast con invitado"), qsTr("Charla con buen audio y video para redes")]
        }
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el programa desde una plantilla y conectá las cámaras, el juego y los micrófonos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus programas"), ancho: 1 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 } ] ] },
        { titulo: qsTr("Canal"),
          ayuda: qsTr("Conectá tu cuenta y poné el título del vivo. Twitch y Facebook están en «Avanzado»."),
          piezas: [
            { que: "pagina:youtube", ancho: 1 } ] },
        { titulo: qsTr("Invitados"),
          ayuda: qsTr("Pasá el enlace a tus invitados y probá cómo se escuchan."),
          piezas: [
            [ { que: "tarjeta:Guests", titulo: qsTr("Enlace para invitados"), ancho: 1 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ],
            { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("En vivo"),
          ayuda: qsTr("Tocá una escena para cambiar lo que se ve."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 2 },
              { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelPlaylist", titulo: qsTr("Música y videos"), ancho: 2 } ] }
    ]
}

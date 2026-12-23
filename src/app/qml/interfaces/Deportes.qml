// La ventana de quien transmite un partido o un torneo.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el partido desde la plantilla y conectá las cámaras."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus partidos"), ancho: 1 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 1 } ] ] },
        { titulo: qsTr("Relato"),
          ayuda: qsTr("Pasá el enlace a los relatores que están a distancia y nivelá las voces con el ambiente."),
          piezas: [
            [ { que: "tarjeta:Guests", titulo: qsTr("Relatores a distancia"), ancho: 1 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ],
            { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("Partido"),
          ayuda: qsTr("Tocá una escena para cambiar de cámara. El marcador y los goles están en el guion."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Ptz", titulo: qsTr("Cámara"), ancho: 2 } ] ] },
        { titulo: qsTr("Marcador"),
          ayuda: qsTr("Cambiá los tantos y el tiempo de juego en los textos de la escena."),
          piezas: [
            { que: "pagina:rotulos", ancho: 1 } ] },
        { titulo: qsTr("Entretiempo"),
          ayuda: qsTr("Poné la música, los videos y los patrocinadores."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            [ { que: "control:PanelPlaylist", titulo: qsTr("Música y videos"), ancho: 2 },
              { que: "tarjeta:Carrusel", titulo: qsTr("Láminas"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y la grabación."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 2 } ] }
    ]
}

// La ventana de quien transmite una misa, un culto o una celebración.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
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

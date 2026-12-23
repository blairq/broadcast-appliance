// La ventana de una charla, un panel, un webinar o un lanzamiento con público.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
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

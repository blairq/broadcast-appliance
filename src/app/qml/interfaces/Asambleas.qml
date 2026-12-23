// La ventana de una asamblea con quórum y votación: sindicatos, clubes, cooperativas y consorcios.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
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

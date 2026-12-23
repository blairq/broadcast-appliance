// La ventana de prensa y ceremonial: sesiones, comisiones, audiencias y actos de gobierno.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la sesión, la audiencia o el acto desde una plantilla, y cargá los expedientes."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Sesiones y actos"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Expedientes"), ancho: 1 } ] ] },
        { titulo: qsTr("Orden del día"),
          ayuda: qsTr("Cargá los puntos a tratar. El que está en tratamiento sale en los rótulos y en el acta."),
          piezas: [
            { que: "control:PanelOrdenDelDia", titulo: qsTr("Orden del día"), ancho: 1 } ] },
        { titulo: qsTr("Acreditar"),
          ayuda: qsTr("Marcá quién llegó y dejá pasar a quienes participan a distancia."),
          piezas: [
            { que: "control:PanelPadron", titulo: qsTr("Integrantes y oradores"), ancho: 2 },
            [ { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 },
              { que: "tarjeta:Guests", titulo: qsTr("Participan a distancia"), ancho: 1 } ] ] },
        { titulo: qsTr("Sesionar"),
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
          ayuda: qsTr("Cortá la transmisión, generá el informe y publicá los documentos."),
          piezas: [
            { que: "control:PanelInformes", titulo: qsTr("Informe de la sesión"), ancho: 1 },
            [ { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
              { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 1 } ] ] }
    ]
}

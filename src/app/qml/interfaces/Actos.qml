// La ventana de un acto con protocolo: colaciones, aniversarios y actos escolares.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el acto desde la plantilla y cargá los discursos y documentos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus actos"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Documentos"), ancho: 1 } ] ] },
        { titulo: qsTr("Nombres"),
          ayuda: qsTr("Cargá a los egresados, las autoridades y los invitados."),
          piezas: [
            { que: "control:PanelPadron", titulo: qsTr("Lista de nombres"), ancho: 2 } ] },
        { titulo: qsTr("Himno y música"),
          ayuda: qsTr("Poné en orden el himno y la música de los ingresos."),
          piezas: [
            { que: "control:PanelPlaylist", titulo: qsTr("Música"), ancho: 2 },
            { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("Pantallas"),
          ayuda: qsTr("Elegí qué se ve en cada pantalla del salón."),
          piezas: [
            { que: "control:PantallasConectadas", ancho: 1 } ] },
        { titulo: qsTr("El acto"),
          ayuda: qsTr("Con «Siguiente» avanza el protocolo."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Ptz", titulo: qsTr("Cámara"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión y compartí el enlace con las familias."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 2 } ] }
    ]
}

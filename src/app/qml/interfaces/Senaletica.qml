// La ventana de quien maneja las pantallas y los carteles de un lugar.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la señalética desde la plantilla y cargá las imágenes y los videos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus lugares"), ancho: 1 },
              { que: "control:PanelPlaylist", titulo: qsTr("Videos e imágenes"), ancho: 1 } ] ] },
        { titulo: qsTr("Pantallas"),
          ayuda: qsTr("Elegí qué se ve en cada monitor de esta máquina y en cada televisor de la red."),
          piezas: [
            { que: "pagina:pantallas", ancho: 1 } ] },
        { titulo: qsTr("Códigos QR"),
          ayuda: qsTr("Armá los códigos. Antes de imprimirlos, probalos con un celular."),
          piezas: [
            { que: "pagina:qr", ancho: 1 } ] },
        { titulo: qsTr("Carteles"),
          ayuda: qsTr("Cambiá los textos de lo que está en pantalla."),
          piezas: [
            { que: "pagina:rotulos", ancho: 1 } ] },
        { titulo: qsTr("Funcionando"),
          ayuda: qsTr("Con «Siguiente» pasa el cartel que sigue. También podés tocar una escena."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Carrusel", titulo: qsTr("Láminas"), ancho: 2 } ] ] }
    ]
}

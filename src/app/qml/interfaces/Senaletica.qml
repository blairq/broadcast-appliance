// La ventana de quien maneja las pantallas y los carteles de un lugar.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Senaletica", ancha: true, letra: "Overpass-Bold", texto: "Overpass",
        temas: [
            { id: "aeropuerto", nombre: qsTr("Aeropuerto"),
              color: { fondo: "#ffffff", tinta: "#17181a", tenue: "#56585d", principal: "#ffcb05", sobrePrincipal: "#17181a",
                       acento: "#17181a", sobreAcento: "#ffcb05", tarjeta: "#f4f4f2", linea: "#dddcd6" } },
            { id: "clinica", nombre: qsTr("Clínica"),
              color: { fondo: "#ffffff", tinta: "#0d2b2a", tenue: "#4d6665", principal: "#0f7a74", sobrePrincipal: "#f1fdfc",
                       acento: "#0d3b39", sobreAcento: "#f1fdfc", tarjeta: "#eff7f6", linea: "#cfe5e3" } },
            { id: "cafe", nombre: qsTr("Café"),
              color: { fondo: "#fdf8f1", tinta: "#2d1b11", tenue: "#6b574a", principal: "#5a3a28", sobrePrincipal: "#fff3e2",
                       acento: "#e09a45", sobreAcento: "#2d1b11", tarjeta: "#f6ecdf", linea: "#e6d5c1" } },
            { id: "pantalla", nombre: qsTr("Pantalla"),
              color: { fondo: "#111214", tinta: "#f5f5f3", tenue: "#aeb0b4", principal: "#26282d", sobrePrincipal: "#f5f5f3",
                       acento: "#ffcb05", sobreAcento: "#17181a", tarjeta: "#1b1d20", linea: "#383b41" } }
        ],
        titulo: qsTr("¿Qué muestran tus pantallas?"), bajada: qsTr("Cambiá un cartel en todos los televisores a la vez."),
        empezar: qsTr("Armar carteles"), guardados: qsTr("Tus lugares"), enBlanco: qsTr("Cartel en blanco"),
        pedido: qsTr("Poné el menú de verano desde mañana a las 8"),
        sugeridos: [qsTr("Avisá que cerramos a las 14"), qsTr("Apagá el pasillo")],
        plantillas: {
            "senaletica": [qsTr("Pantallas del lugar"), qsTr("Carteles, avisos y QR en los televisores")],
            "menu": [qsTr("Menú y precios"), qsTr("Se cambia un precio y listo")],
            "sala-espera": [qsTr("Sala de espera"), qsTr("Turnos, avisos y videos")]
        }
    })
    trabajo: ({
        centro: ["Televisores", "Programa"], abajo: "Escenas",
        empezar: qsTr("Mostrar los carteles"), seguir: qsTr("Siguiente"), principal: "avanzar",
        pedido: qsTr("Subí todos los precios un 5 por ciento")
    })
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

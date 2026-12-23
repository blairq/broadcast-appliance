// La ventana de una reunión de trabajo, con gente en la sala y a distancia.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Reuniones", ancha: false, letra: "Figtree-Bold", texto: "Figtree",
        temas: [
            { id: "coral", nombre: qsTr("Coral"),
              color: { fondo: "#ffffff", tinta: "#1c2326", tenue: "#566166", principal: "#ff7657", sobrePrincipal: "#1c1210",
                       acento: "#0f5c63", sobreAcento: "#ffffff", tarjeta: "#f3f5f5", linea: "#dde3e4" } },
            { id: "bosque", nombre: qsTr("Bosque"),
              color: { fondo: "#fbfcfa", tinta: "#17261f", tenue: "#54655c", principal: "#1f6350", sobrePrincipal: "#f3fbf7",
                       acento: "#f2b84b", sobreAcento: "#1f1705", tarjeta: "#eff5f1", linea: "#d5e3db" } },
            { id: "ciruela", nombre: qsTr("Ciruela"),
              color: { fondo: "#fdfafb", tinta: "#2b1522", tenue: "#6d5563", principal: "#6d2e55", sobrePrincipal: "#fff3f8",
                       acento: "#f4a68f", sobreAcento: "#2b1522", tarjeta: "#f7eff3", linea: "#e6d4dd" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#14191b", tinta: "#f0f4f4", tenue: "#a3b0b2", principal: "#26454a", sobrePrincipal: "#f1f8f8",
                       acento: "#ff7657", sobreAcento: "#1c1210", tarjeta: "#1d2527", linea: "#35474a" } }
        ],
        titulo: qsTr("¿Con quién te reunís?"), bajada: qsTr("Un enlace, una sala, y queda grabada."),
        empezar: qsTr("Empezar una reunión"), guardados: qsTr("Tus reuniones"), enBlanco: qsTr("Reunión en blanco"),
        pedido: qsTr("Armá la reunión del lunes con los temas pendientes"),
        sugeridos: [qsTr("Resumime la de ayer"), qsTr("Mandá el enlace a todos")],
        plantillas: {
            "reunion-chica": [qsTr("Reunión chica"), qsTr("Hasta diez personas")],
            "reunion-hibrida": [qsTr("Sala y remotos"), qsTr("Unos en la mesa, otros en su casa")],
            "directorio": [qsTr("Directorio"), qsTr("Temas, documentos y minuta")],
            "presentacion-cliente": [qsTr("Presentar a un cliente"), qsTr("Tu pantalla y tu cámara")]
        }
    })
    trabajo: ({
        centro: ["Programa"], abajo: "Escenas", derecha: ["Orden", "Remotos"],
        titulos: { Orden: qsTr("Temas") },
        empezar: qsTr("Empezar la reunión"), seguir: qsTr("Siguiente"), principal: "avanzar",
        pedido: qsTr("¿Qué quedó pendiente del lunes pasado?")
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

// La ventana de quien transmite un partido o un torneo.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick

Guiada {
    inicio: ({
        arte: "Deportes", ancha: true, letra: "SairaCondensed-Bold", texto: "Saira",
        temas: [
            { id: "cancha", nombre: qsTr("Cancha"),
              color: { fondo: "#ffffff", tinta: "#0c2416", tenue: "#48604f", principal: "#137a3e", sobrePrincipal: "#ffffff",
                       acento: "#ffe14a", sobreAcento: "#0c2416", tarjeta: "#eff7f1", linea: "#cfe3d5" } },
            { id: "ladrillo", nombre: qsTr("Polvo de ladrillo"),
              color: { fondo: "#fffcfa", tinta: "#2e160c", tenue: "#6d5347", principal: "#b5502a", sobrePrincipal: "#fff5ef",
                       acento: "#ffd84d", sobreAcento: "#2e1f02", tarjeta: "#faf0ea", linea: "#ecd6ca" } },
            { id: "azul", nombre: qsTr("Cancha azul"),
              color: { fondo: "#fbfdff", tinta: "#0c2136", tenue: "#4a6076", principal: "#0f62a8", sobrePrincipal: "#f2f9ff",
                       acento: "#ffd23f", sobreAcento: "#1f1902", tarjeta: "#edf5fc", linea: "#cbdff0" } },
            { id: "estadio", nombre: qsTr("Estadio de noche"),
              color: { fondo: "#0a1410", tinta: "#eef7f1", tenue: "#9db8a9", principal: "#14402b", sobrePrincipal: "#effaf3",
                       acento: "#c8f542", sobreAcento: "#131c02", tarjeta: "#11211a", linea: "#264536" } }
        ],
        titulo: qsTr("¿Quién juega hoy?"), bajada: qsTr("Marcador, tiempo y cámaras, a mano."),
        empezar: qsTr("Transmitir"), guardados: qsTr("Tus partidos"), enBlanco: qsTr("Partido en blanco"),
        pedido: qsTr("Cargá los equipos y los números de las camisetas"),
        sugeridos: [qsTr("Repetí el del domingo"), qsTr("Armá la tabla")],
        plantillas: {
            "deportivo": [qsTr("Partido"), qsTr("Marcador, tiempo, relato y repeticiones")],
            "torneo": [qsTr("Torneo"), qsTr("Varios partidos y tabla de posiciones")]
        }
    })
    trabajo: ({
        centro: ["Programa"], abajo: "Escenas", derecha: ["Marcador", "Momentos"],
        titulos: { Momentos: qsTr("El partido") },
        empezar: qsTr("Empezar el partido"), seguir: qsTr("Repetición"), principal: "repetir",
        pedido: qsTr("Entró el 14 por el 9 en Unión Sur")
    })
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

// La ventana de quien transmite un partido o un torneo.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick
import BA
import "trabajo"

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
    /// El torneo cargado: de acá salen el título del vivo y lo que hace el botón grande.
    readonly property TorneoDatos torneo: TorneoDatos {}
    // La imagen acompaña al partido (TorneoDatos.mostrar), lo muevan desde esta ventana, desde la planilla
    // del celular o pidiéndoselo al asistente.
    readonly property string momento: torneo.actual ? torneo.actual.id + " " + torneo.actual.tiempo : ""
    /// Recién armado, sin nada en juego: hay que anotarlo, para que el primer «Empezar» tenga con qué comparar.
    readonly property string cargado: torneo.t ? torneo.t.nombre + " " + torneo.partidos.length : ""
    onCargadoChanged: Qt.callLater(acompanar)
    property var antes: null
    onMomentoChanged: Qt.callLater(acompanar)
    Component.onCompleted: {
        // El tema de fábrica también queda elegido: el marcador y las placas se pintan con este dato, y sin él
        // salían de otro color que la ventana.
        if (!Studio.uiValor("equipo.tema")) elegirTema(temas[0].id)
        acompanar()
        prenderRepeticion()
    }
    // La repetición solo sirve si ya venía guardando cuando fue la jugada: con un torneo cargado se prende sola,
    // una vez por vez que se abre. Quien la apaga, la deja apagada.
    readonly property bool conPartidos: torneo.partidos.length > 0
    property bool repeticionVista: false
    onConPartidosChanged: prenderRepeticion()
    function prenderRepeticion() {
        if (!conPartidos || repeticionVista) return
        repeticionVista = true
        const r = Studio.emision.grabacion ? Studio.emision.grabacion.replay : null
        if (r && r.activa) return
        Studio.settings.setValue("record.replay", 15)
        Studio.settings.apply()
    }
    function acompanar() {
        const a = antes, p = torneo.actual
        antes = torneo.t ? { torneo: cargado, id: p ? p.id : "", tiempo: p ? p.tiempo : "" } : null
        // Recién abierto, o es otro torneo: nadie movió el partido.
        if (!a || !antes || a.torneo !== antes.torneo || (a.id === antes.id && a.tiempo === antes.tiempo)) return
        if (p) { if (p.tiempo) torneo.mostrar(p.tiempo === "ET" ? "entretiempo" : "cancha") }
        else if ((torneo.partido(a.id) || {}).estado === "final") torneo.mostrar("resultado")
    }
    // En el entretiempo se turnan solos: el resultado, cada cartel, y otra vez. Si alguien pone otra escena, paran.
    Timer {
        property int espera: 0
        property int cartel: 0
        readonly property string resultado: torneo.escena("entretiempo")
        interval: 8000; repeat: true
        running: torneo.carteles > 0 && torneo.acompana && torneo.mio.carteles !== false && torneo.esDescanso(torneo.tramo)
                 && resultado !== "" && [resultado, torneo.deCarteles].includes(Studio.currentScene)
        onRunningChanged: espera = 0
        onTriggered: {
            if (Studio.currentScene === resultado) {
                if (++espera < 2) return // el resultado queda el doble
                cartel = 0
            }
            espera = 0
            if (++cartel > torneo.carteles) return Studio.escenas.takeScene(resultado)
            Studio.carruseles.mostrar(torneo.deCarteles, cartel)
            if (Studio.currentScene !== torneo.deCarteles) Studio.escenas.takeScene(torneo.deCarteles)
        }
    }
    function prepararEn(n) { paso = n; preparando = true }
    transmision: ({
        // Uno para toda la jornada, o el del partido que se juega o el que sigue.
        titulo: !torneo.t ? "" : torneo.porPartido && torneo.enMarcador
                ? qsTr("%1 - %2 · %3", "título del vivo").arg(torneo.nombre(torneo.enMarcador, "local")).arg(torneo.nombre(torneo.enMarcador, "visitante")).arg(torneo.t.nombre) : torneo.t.nombre,
        privacidad: "unlisted",
        avisoPublico: qsTr("Cualquiera va a poder verlo y encontrarlo. Si juegan menores, dejalo «No listado» y pasá el enlace a las familias."),
        espera: qsTr("Ya arranca el partido"), conEspera: true, grabar: true, caras: true
    })
    trabajo: ({
        centro: ["Programa", "TorneoResultados", "TorneoLlave", "TorneoTabla"], abajo: "Escenas", derecha: ["TorneoPartido"],
        titulos: { TorneoResultados: qsTr("Resultados"), TorneoLlave: qsTr("Llave"), TorneoTabla: qsTr("Posiciones"), TorneoPartido: qsTr("El partido") },
        empezar: qsTr("Empezar el partido"), seguir: qsTr("Siguiente"),
        // Sin torneo cargado, a cargarlo; sin partidos por jugar, a pasar los resultados.
        principal: () => torneo.sigue || (torneo.t ? { texto: qsTr("Pasar los resultados"), icono: "✓", activo: true, confirmar: "", hace: () => prepararEn(pasos.length - 1) }
                                                   : { texto: qsTr("Cargar los equipos"), icono: "→", activo: true, confirmar: "", hace: () => prepararEn(0) }),
        pedido: qsTr("Pasá el partido de las 15 a las 15:30 y avisá en la página")
    })
    pasos: [
        { titulo: qsTr("Equipos"),
          ayuda: qsTr("Pegá los equipos y elegí cómo se juega. El programa arma los partidos, la tabla y la llave."),
          piezas: [ { que: "trabajo:TorneoArmar", ancho: 1 } ] },
        { titulo: qsTr("Cámaras"),
          ayuda: qsTr("Conectá las cámaras. Un celular entra con el enlace de invitado: ponelo de costado y con el cargador."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "trabajo:TorneoCelular", titulo: qsTr("Llevar el marcador desde un celular"), ancho: 2 } ],
            [ { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 2 },
              { que: "tarjeta:Guests", titulo: qsTr("Celulares a distancia"), ancho: 2 } ] ] },
        { titulo: qsTr("Si juegan menores"),
          ayuda: qsTr("Tapá las caras en la transmisión y dejá sin tapar solo la cámara que muestra la cancha entera, de lejos. Los nombres se apagan en «Equipos»."),
          piezas: [ { que: "trabajo:Rostros", titulo: qsTr("Ocultar rostros"), ancho: 1 } ] },
        { titulo: qsTr("Relato"),
          ayuda: qsTr("Pasá el enlace a quien relata. Que hable fuerte un momento, y dejá el ambiente por debajo de la voz."),
          piezas: [
            [ { que: "tarjeta:Guests", titulo: qsTr("Relatores a distancia"), ancho: 1 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 1 } ],
            { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("Entretiempo"),
          ayuda: qsTr("Dejá lista la música, los videos y los patrocinadores."),
          piezas: [
            { que: "control:PanelPlaylist", titulo: qsTr("Música y videos"), ancho: 1 },
            { que: "trabajo:TorneoCarteles", titulo: qsTr("Patrocinadores"), ancho: 1 } ] },
        { titulo: qsTr("Página"),
          ayuda: qsTr("Es la que miran las familias: el vivo, la llave, la tabla y los resultados. Copiá el enlace y pasalo por WhatsApp."),
          piezas: [ { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 1 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Terminá el vivo y la grabación, y pasá los resultados."),
          piezas: [
            [ { que: "trabajo:TorneoCierre", titulo: qsTr("Para pasar"), ancho: 3, alto: 3 },
              { que: "trabajo:TorneoVideos", titulo: qsTr("Un video por partido"), ancho: 3, alto: 2 } ],
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 2 } ] }
    ]
}

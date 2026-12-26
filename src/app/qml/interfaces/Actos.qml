// La ventana de un acto con protocolo: colaciones, aniversarios y actos escolares.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick
import BA
import "trabajo"

Guiada {
    id: actos
    readonly property var entrega: Studio.oficio.vista.privado || ({})
    /// Las láminas ocupan lugar en la pantalla de trabajo solo si el acto las tiene.
    readonly property bool hayFotos: Studio.modulos.prendidos.carruseles === true && Studio.carruseles.laminas.length > 0
    readonly property MomentoSolemne solemne: MomentoSolemne { }
    readonly property CarasDelActo caras: CarasDelActo { }
    /// El botón principal: en la entrega, el nombre que sigue; el resto del acto, el momento que sigue.
    /// La entrega va desde el primer nombre hasta el último; en una pausa entre cursos, el botón es del guion.
    function loQueSigue() {
        const e = entrega, alGuion = { texto: conGuion && !enMarcha ? qsTr("Empezar el acto") : qsTr("Siguiente momento"), icono: conGuion && !enMarcha ? "▶" : "→",
                                       activo: true, confirmar: "", peligro: false, hace: () => avanzar() }
        if (solemne.ahora) {
            if (solemne.termina) alGuion.confirmar = qsTr("Está pasando «%1». Seguí solo si ya terminó.").arg(solemne.nombre)
            return alGuion
        }
        const nombrado = !!e.actual && e.actual.seLlama === true
        // Se sacó el nombre de quien no tiene permiso y todavía está en la tarima: el guion espera a que baje.
        if (e.esperando === true && !nombrado && !(e.van > 0 && e.siguiente && !e.pausa))
            return { texto: qsTr("Ya bajó de la tarima"), icono: "✓", activo: true, confirmar: "", peligro: false, hace: () => Studio.oficio.hacer("bajo", {}) }
        if (e.pausa) return alGuion
        const anterior = nombrado || (e.van > 0 && e.siguiente) ? { texto: qsTr("Anterior"), hace: () => Studio.oficio.hacer("anterior", {}) } : null
        if (e.van > 0 && e.siguiente) {
            const n = e.siguiente.nombre, quien = e.siguiente.id
            // Nombra a quien dice el botón: si la fila cambió mientras tanto (lo marcaron desde el teléfono), no nombra a otro.
            return { texto: qsTr("Nombrar a %1").arg(n.length > 28 ? n.slice(0, 27) + "…" : n), icono: "→", activo: true, anterior: anterior,
                     hace: () => { const error = Studio.oficio.hacer("siguiente", { id: quien }); if (error) Studio.notify(error, "warn") } }
        }
        if (nombrado)
            return { texto: qsTr("Terminar la entrega"), icono: "✓", activo: true, anterior: anterior,
                     // Si quien está no tiene permiso, el guion no sigue hasta que baje: lo que viene puede ser de cerca.
                     hace: () => { const cuida = e.actual.cuidar === true || e.esperando === true; Studio.oficio.hacer("ocultar", {}); if (enMarcha && !cuida) avanzar() } }
        return alGuion
    }
    inicio: ({
        arte: "Actos", ancha: false, letra: "Lora-Bold", texto: "Mulish",
        temas: [
            { id: "patio", nombre: qsTr("Patio"),
              color: { fondo: "#ffffff", tinta: "#12304a", tenue: "#4b657b", principal: "#8accf2", sobrePrincipal: "#0d2a42",
                       acento: "#f3b61f", sobreAcento: "#12304a", tarjeta: "#eef7fd", linea: "#cfe5f4" } },
            { id: "otono", nombre: qsTr("Otoño"),
              color: { fondo: "#fffbf6", tinta: "#33200f", tenue: "#6f5a49", principal: "#e2a35c", sobrePrincipal: "#331d08",
                       acento: "#2f5d50", sobreAcento: "#f7fdfa", tarjeta: "#fbf1e4", linea: "#ebd7bd" } },
            { id: "primavera", nombre: qsTr("Primavera"),
              color: { fondo: "#fdfefb", tinta: "#1d3320", tenue: "#55694f", principal: "#a5d49a", sobrePrincipal: "#17301b",
                       acento: "#d9518a", sobreAcento: "#1f0511", tarjeta: "#f0f8ec", linea: "#d3e7ca" } },
            { id: "gala", nombre: qsTr("Gala"),
              color: { fondo: "#101a2b", tinta: "#f2f5fa", tenue: "#a9b6ca", principal: "#1e365f", sobrePrincipal: "#f4f7fc",
                       acento: "#e7c56a", sobreAcento: "#201804", tarjeta: "#18253a", linea: "#2f4263" } }
        ],
        titulo: qsTr("¿Qué acto toca?"), bajada: qsTr("El himno, la bandera y cada nombre, en su momento."),
        empezar: qsTr("Preparar un acto"), guardados: qsTr("Tus actos"), enBlanco: qsTr("Acto en blanco"),
        pedido: qsTr("Armá la colación con la lista de egresados"),
        sugeridos: [qsTr("Repetí el acto de julio"), qsTr("Escribí las palabras de cierre")],
        plantillas: {
            "acto": [qsTr("Acto patrio o aniversario"), qsTr("Himno, bandera y discursos")],
            "colacion": [qsTr("Colación de grado"), qsTr("Cada egresado, con su nombre en pantalla")]
        }
    })
    trabajo: ({
        izquierda: actos.hayFotos ? ["MomentosActo", "MusicaActo", "Laminas"] : ["MomentosActo", "MusicaActo"], centro: ["Programa"], abajo: "Escenas", derecha: ["LlamarNombres"],
        titulos: { MomentosActo: qsTr("El acto"), LlamarNombres: qsTr("La entrega"), MusicaActo: qsTr("Himno y música"), Laminas: qsTr("Fotos") },
        empezar: qsTr("Empezar el acto"), seguir: qsTr("Siguiente"), principal: () => actos.loQueSigue(),
        pedido: qsTr("Agregá a un egresado que falta en la lista")
    })
    // Por el enlace de las familias y nada más: hay menores. En Facebook no hay vivo «solo con el enlace».
    transmision: ({
        plataformas: ["youtube"], privacidad: "unlisted", conEspera: true, calla: true, caras: true, grabar: true,
        espera: qsTr("El acto empieza en un momento"),
        avisoPublico: qsTr("Cualquiera va a poder ver el acto, y hay menores. Para las familias alcanza con «No listado».")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá el acto desde la plantilla y cargá los discursos y documentos."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Tus actos"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Documentos"), ancho: 1 } ],
            { que: "trabajo:RepetirActo", titulo: qsTr("Repetir este acto"), ancho: 1 } ] },
        { titulo: qsTr("Nombres"),
          ayuda: qsTr("Pegá la lista, mirá los avisos y anotá cómo se dice cada apellido difícil."),
          piezas: [
            { que: "trabajo:ListaNombres", titulo: qsTr("Lista de nombres"), ancho: 1 } ] },
        { titulo: qsTr("Himno y música"),
          ayuda: qsTr("Cargá el himno y la música de los ingresos, ponelos en orden y escuchá cada tema entero."),
          piezas: [
            [ { que: "trabajo:CargarMusica", titulo: qsTr("Cargar"), alto: 1 },
              { que: "control:PanelPlaylist", titulo: qsTr("Música"), alto: 4 } ],
            { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 1 } ] },
        { titulo: qsTr("Pantallas"),
          ayuda: qsTr("Elegí qué se ve en cada pantalla del salón y armá la página de las familias."),
          piezas: [
            [ { que: "control:PantallasConectadas", ancho: 1, alto: 1 },
              { que: "trabajo:FilaTelefono", titulo: qsTr("La fila, en un teléfono"), ancho: 1, alto: 1 } ],
            { que: "control:PanelEventoWeb", titulo: qsTr("Página de las familias"), ancho: 1 } ] },
        { titulo: qsTr("El acto"),
          ayuda: qsTr("Mirá el orden del acto y ubicá las cámaras. El día del acto, todo se maneja desde «Volver a trabajar»."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Ptz", titulo: qsTr("Cámara"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión, dejá de grabar y armá la carpeta de cada egresado, con su video y sus fotos."),
          piezas: [
            { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 1 },
            { que: "trabajo:VideosNombres", titulo: qsTr("La carpeta de cada egresado"), ancho: 2 } ] }
    ]
}

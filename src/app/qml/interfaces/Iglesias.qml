// La ventana de quien transmite una misa, un culto o una celebración.
// Solo los pasos: la ventana es Guiada.qml.
import QtQuick
import BA
import "../controls"

Guiada {
    inicio: ({
        arte: "Iglesias", ancha: false, letra: "Marcellus-Regular", texto: "SourceSans3",
        temas: [
            { id: "vitral", nombre: qsTr("Vitral"),
              color: { fondo: "#fffdfa", tinta: "#2b0d1f", tenue: "#6b4f60", principal: "#5a1537", sobrePrincipal: "#fff3e2",
                       acento: "#e8a62b", sobreAcento: "#2b0d1f", tarjeta: "#f8eef1", linea: "#e8d3db" } },
            { id: "adviento", nombre: qsTr("Adviento"),
              color: { fondo: "#fcfbfe", tinta: "#221539", tenue: "#5d5273", principal: "#41276b", sobrePrincipal: "#f7f0ff",
                       acento: "#d9ad4f", sobreAcento: "#221539", tarjeta: "#f3effa", linea: "#ddd3ec" } },
            { id: "piedra", nombre: qsTr("Piedra"),
              color: { fondo: "#faf9f5", tinta: "#23291f", tenue: "#5c6556", principal: "#55674f", sobrePrincipal: "#fbfbf4",
                       acento: "#b98a35", sobreAcento: "#1d1706", tarjeta: "#f0f0e8", linea: "#dadccf" } },
            { id: "vigilia", nombre: qsTr("Vigilia"),
              color: { fondo: "#150c12", tinta: "#f8eee6", tenue: "#c0a9b0", principal: "#331226", sobrePrincipal: "#fbeee0",
                       acento: "#f0b94a", sobreAcento: "#2b0d1f", tarjeta: "#24141d", linea: "#46283a" } }
        ],
        titulo: qsTr("¿Qué van a celebrar?"), bajada: qsTr("La música, las lecturas y las cámaras, listas en un lugar."),
        empezar: qsTr("Empezar una celebración"), guardados: qsTr("Celebraciones guardadas"), enBlanco: qsTr("Celebración en blanco"),
        pedido: qsTr("Buscá las lecturas de esta semana y ponelas en orden"),
        sugeridos: [qsTr("Repetí la celebración anterior"), qsTr("Agregá un canto para empezar")],
        plantillas: {
            "ceremonia": [qsTr("Celebración"), qsTr("Cantos, lecturas y mensaje, en el orden de tu comunidad")],
            "culto": [qsTr("Culto con alabanza"), qsTr("Letras en pantalla y mensaje")],
            "misa": [qsTr("Misa"), qsTr("Lecturas, cantos y homilía")],
            "casamiento": [qsTr("Casamiento"), qsTr("Entrada, votos y familia lejos")]
        }
    })
    // El vivo de todas las semanas se arma solo si la persona lo dejó dicho en «El vivo».
    VivoSemanal { id: semanal; solo: true }
    CelebracionEnCurso { }
    function cambioElVivo() { semanal.leer() }
    transmision: ({
        plataformas: ["youtube", "facebook"], privacidad: "unlisted",
        // Lo de todas las semanas suele ser público y no hace falta preguntar cada domingo.
        avisoPublico: semanal.deSiempre ? "" : qsTr("Cualquiera va a poder ver la celebración. Si es un casamiento o una despedida, preguntale antes a la familia."),
        titulo: semanal.nombre, descripcion: semanal.descripcion,
        espera: qsTr("Ya empezamos"), conEspera: true, grabar: true
    })

    /// El botón grande pasa las letras de hoy y dice qué viene. Sin cantos cargados, sigue el guion.
    /// En un silencio no hace nada: lo termina a propósito quien lo empezó, con su botón.
    function pasarLetras() {
        const o = Studio.oficio, v = o && o.vista ? o.vista.privado || ({}) : ({}), viene = v.viene || null
        if (!v.orden || v.orden.length === 0) return null
        if (v.silencio === true) return { texto: qsTr("En silencio"), icono: "", activo: false }
        const volver = v.actual && v.actual.parte ? { texto: qsTr("Anterior"), hace: () => o.hacer("anterior", {}) } : null
        if (!viene || viene.que === "fin") return { texto: qsTr("No queda nada por mostrar"), icono: "", activo: false, anterior: volver }
        return { texto: viene.que === "limpiar" ? qsTr("Sacar la letra") : viene.otro ? qsTr("Sigue: %1").arg(viene.titulo) : qsTr("Sigue la letra"),
                 icono: viene.que === "limpiar" ? "" : "→", anterior: volver, hace: () => o.hacer("siguiente", {}) }
    }
    trabajo: ({
        izquierda: ["Momentos"], centro: ["Programa"], abajo: "Escenas", derecha: ["Letras"],
        titulos: { Momentos: qsTr("La celebración"), Letras: qsTr("Letras y lecturas") },
        empezar: qsTr("Empezar la celebración"), seguir: qsTr("Siguiente"), principal: pasarLetras,
        teclas: ["Space", "Right", "PgDown"], // la letra se pasa con un pasador
        pedido: qsTr("Cambiá la primera lectura por la que te pego")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Repetí la de la semana pasada con la fecha nueva, o abrí otra. Para empezar con una plantilla, volvé al inicio."),
          piezas: [
            { que: "control:PanelCelebraciones", titulo: qsTr("Tus celebraciones"), ancho: 1 } ] },
        { titulo: qsTr("Música"),
          ayuda: qsTr("Poné en orden los cantos y las lecturas de hoy. Las letras quedan guardadas para otras semanas."),
          piezas: [
            { que: "control:PanelCancionero", titulo: qsTr("Cantos y lecturas"), ancho: 1 } ] },
        { titulo: qsTr("La sala"),
          ayuda: qsTr("Elegí el proyector y cómo se ve la letra en el templo. Si no usan proyector, seguí de largo."),
          piezas: [
            { que: "control:PanelPantallaSala", titulo: qsTr("La letra en la sala"), ancho: 1 } ] },
        { titulo: qsTr("El vivo"),
          ayuda: qsTr("Dejá armado dónde se va a ver y copiá el enlace. Armarlo no transmite nada."),
          piezas: [
            { que: "control:PanelVivoSemanal", titulo: qsTr("El vivo de esta celebración"), ancho: 3 },
            { que: "control:PanelPaginaComunidad", titulo: qsTr("La página para seguirla"), ancho: 4 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Veinte minutos antes, seguí la lista de arriba abajo."),
          piezas: [
            { que: "control:PanelListaDelDia", titulo: qsTr("Antes de empezar"), ancho: 3 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 3 } ] ] },
        { titulo: qsTr("Celebrar"),
          ayuda: qsTr("Se maneja desde la pantalla de trabajo: tocá «Volver a trabajar». Acá están las cámaras y el guion, por si falta algo."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Linea", titulo: qsTr("Guion"), ancho: 2 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Seguí los pasos en orden y después compartí el video con las familias."),
          piezas: [
            { que: "control:PanelCierre", titulo: qsTr("Terminar bien"), ancho: 1 },
            { que: "control:PanelPaginaComunidad", titulo: qsTr("Página para compartir"), ancho: 1 } ] }
    ]
}

// La ventana de prensa y ceremonial: sesiones, comisiones, audiencias y actos de gobierno.
// Solo los pasos y qué hace el botón grande: la ventana es Guiada.qml; la sesión, asamblea/Sesion.
import QtQuick
import BA

Guiada {
    /// El quórum y la mayoría se ponen en «Integrantes»: PanelPadron no los repite.
    readonly property bool reglasEnIntegrantes: true
    /// Lo que toca ahora en la sesión. Nada se abre ni se proclama sin que lo haya ordenado la
    /// presidencia: el botón lo pregunta.
    function queToca() {
        return Object.assign({ peligro: false }, loQueToca())
    }
    function loQueToca() {
        const sesion = Studio.asamblea.sesion, s = sesion.estado, q = Studio.quorum.estado, v = s.votacion || null
        const hay = qsTr("Hay %1 presentes y hacen falta %2.").arg(q.presentes).arg(q.necesarios)
        if (v) return { texto: v.empate ? qsTr("Falta el desempate") : qsTr("Proclamar"), icono: "✓", activo: v.listo && !v.empate,
                        confirmar: qsTr("¿La presidencia proclamó el resultado? A favor %1, en contra %2, abstenciones %3.").arg(v.afirmativos).arg(v.negativos).arg(v.abstenciones),
                        hace: () => sesion.proclamarUi() }
        // La primera vez, sin nadie en las bancas, no hay quórum posible: primero, cargarlas.
        if (s.estado === "sin_abrir" && (s.integrantes || []).length === 0)
            return { texto: qsTr("Cargar los integrantes"), icono: "→", activo: true, confirmar: "", hace: () => irA("2") }
        if (s.estado === "sin_abrir") return { texto: qsTr("Abrir la sesión"), icono: "▶", activo: q.hay_quorum === true,
                        confirmar: qsTr("¿La presidencia abrió la sesión? %1").arg(hay), hace: () => sesion.abrirUi() }
        if (s.estado === "intermedio") return { texto: qsTr("Reanudar"), icono: "▶", activo: true,
                        confirmar: qsTr("¿La presidencia reanudó la sesión? Sale la placa y vuelve el sonido. %1").arg(hay), hace: () => sesion.reanudarUi() }
        if (s.estado === "reservada") return { texto: qsTr("Volver a pública"), icono: "▶", activo: true,
                        confirmar: qsTr("¿La sesión vuelve a ser pública? Desde ahora sale todo al aire y se graba."), hace: () => sesion.reanudarUi() }
        if (s.estado === "levantada") return { texto: qsTr("Hacer el acta"), icono: "→", activo: true, confirmar: "", hace: () => { paso = pasos.length - 1; preparando = true } }
        const p = Array.from(Studio.ordenDelDia.puntos), ahora = p.find(x => x.estado === "en_tratamiento"), sigue = p.find(x => x.estado === "pendiente")
        return { texto: sigue ? qsTr("Pasar al punto %1").arg(sigue.n) : qsTr("No quedan puntos"), icono: "→", activo: !!sigue,
                 confirmar: ahora && !ahora.resultado ? qsTr("El punto %1 no se votó: queda como tratado, sin resultado. ¿Pasar igual?").arg(ahora.n) : "",
                 hace: () => Studio.ordenDelDia.siguienteUi() }
    }
    inicio: ({
        arte: "Gobierno", ancha: true, letra: "LibreFranklin-Bold", texto: "LibreFranklin",
        temas: [
            { id: "recinto", nombre: qsTr("Recinto"),
              color: { fondo: "#f7f9fb", tinta: "#0d2238", tenue: "#4c6075", principal: "#134a7c", sobrePrincipal: "#ffffff",
                       acento: "#75c3ef", sobreAcento: "#0d2238", tarjeta: "#ffffff", linea: "#d2dde7" } },
            { id: "bandera", nombre: qsTr("Bandera"),
              color: { fondo: "#fafdff", tinta: "#0e2c44", tenue: "#4b6679", principal: "#7fc0ea", sobrePrincipal: "#0b2740",
                       acento: "#f3b61f", sobreAcento: "#12304a", tarjeta: "#eef7fd", linea: "#cbe2f1" } },
            { id: "marmol", nombre: qsTr("Mármol"),
              color: { fondo: "#f7f6f3", tinta: "#25292d", tenue: "#5f6468", principal: "#434c55", sobrePrincipal: "#faf9f6",
                       acento: "#b88c4a", sobreAcento: "#1c1509", tarjeta: "#ffffff", linea: "#dcd9d1" } },
            { id: "nocturna", nombre: qsTr("Nocturna"),
              color: { fondo: "#0b1622", tinta: "#ecf3f9", tenue: "#9db2c4", principal: "#14375a", sobrePrincipal: "#f0f6fb",
                       acento: "#75c3ef", sobreAcento: "#0d2238", tarjeta: "#13222f", linea: "#274055" } }
        ],
        titulo: qsTr("¿Qué se sesiona hoy?"), bajada: qsTr("Orden del día, bancas, votos y acta, en una sola mesa."),
        empezar: qsTr("Abrir una sesión"), guardados: qsTr("Sesiones guardadas"), enBlanco: qsTr("Sesión en blanco"),
        pedido: qsTr("Cargá el orden del día de la sesión"),
        sugeridos: [qsTr("Repetí la última sesión"), qsTr("Generá el acta de ayer")],
        plantillas: {
            "sesion-deliberativa": [qsTr("Sesión ordinaria"), qsTr("Bancas, quórum y votación nominal")],
            "comision": [qsTr("Reunión de comisión"), qsTr("Expedientes y dictámenes")],
            "audiencia-publica": [qsTr("Audiencia pública"), qsTr("Oradores inscriptos, por turno")],
            "acto": [qsTr("Acto de gobierno"), qsTr("Himno, discursos y prensa")]
        }
    })
    transmision: ({
        // La sesión es pública: sale para todos, con la placa puesta hasta que la presidencia abre.
        plataformas: ["youtube"], privacidad: "public",
        avisoPublico: qsTr("La sesión la va a poder ver cualquiera. Para un ensayo, elegí «No listado»."),
        titulo: qsTr("Sesión ordinaria"), descripcion: qsTr("Sesión pública del cuerpo. Los expedientes y cómo votó cada banca están en la página de la sesión."),
        espera: qsTr("La sesión está por comenzar"), conEspera: true, grabar: true
    })
    trabajo: ({
        izquierda: ["PuntosDelDia", "Palabra"], centro: ["SalaDeSesiones", "Programa"], abajo: "Escenas", derecha: ["MesaSesion", "Remotos"],
        titulos: { PuntosDelDia: qsTr("Orden del día"), SalaDeSesiones: qsTr("La sala"), MesaSesion: qsTr("La sesión") },
        empezar: qsTr("Abrir la sesión"), seguir: qsTr("Siguiente"), principal: () => queToca(),
        pedido: qsTr("¿Qué mayoría necesita este punto?")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la sesión, la audiencia o el acto desde una plantilla, y sumá los documentos de cada expediente."),
          piezas: [
            [ { que: "control:PanelConfiguraciones", titulo: qsTr("Sesiones y actos"), ancho: 1 },
              { que: "control:PanelDocumentos", titulo: qsTr("Expedientes"), ancho: 1 } ] ] },
        { titulo: qsTr("Integrantes"),
          ayuda: qsTr("Quién ocupa cada banca, cuántos hacen falta para sesionar y con qué mayoría se aprueba. Se carga una vez y queda."),
          piezas: [
            { que: "control:PanelIntegrantes", titulo: qsTr("Integrantes, bancas y mayorías"), ancho: 3 },
            { que: "control:PanelSubtitulosSesion", titulo: qsTr("Subtítulos"), ancho: 1 } ] },
        { titulo: qsTr("Orden del día"),
          ayuda: qsTr("Pegá los puntos a tratar. El que está en tratamiento sale en los rótulos, en la página y en el acta."),
          piezas: [
            { que: "control:PanelOrdenDelDia", titulo: qsTr("Orden del día"), ancho: 1 } ] },
        { titulo: qsTr("Acreditar"),
          ayuda: qsTr("Tocá la banca de cada uno cuando llega, y dejá pasar a quienes participan a distancia. Los oradores de una audiencia se anotan en su lista."),
          piezas: [
            { que: "trabajo:SalaDeSesiones", titulo: qsTr("Quién está"), ancho: 3 },
            [ { que: "control:PanelPadron", titulo: qsTr("Oradores inscriptos y prensa"), ancho: 3, alto: 3 },
              { que: "trabajo:Remotos", titulo: qsTr("Participan a distancia"), alto: 2 } ] ] },
        { titulo: qsTr("Sesionar"),
          ayuda: qsTr("La mesa abre, pasa a cuarto intermedio y levanta cuando lo ordena la presidencia. La lista de oradores ordena la palabra."),
          piezas: [
            [ { que: "trabajo:MesaSesion", titulo: qsTr("La sesión"), ancho: 2 },
              { que: "trabajo:Palabra", titulo: qsTr("Uso de la palabra"), ancho: 2 } ],
            { que: "trabajo:PuntosDelDia", titulo: qsTr("Orden del día"), ancho: 2 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 2 },
              { que: "escenas", titulo: qsTr("Escenas") } ] ] },
        { titulo: qsTr("Votar"),
          ayuda: qsTr("Poné el punto a votación, tocá el voto de cada banca y proclamá lo que dijo la presidencia. El resultado va al acta."),
          piezas: [
            { que: "trabajo:SalaDeSesiones", titulo: qsTr("Votan los integrantes"), ancho: 3 },
            [ { que: "trabajo:PuntosDelDia", titulo: qsTr("Orden del día"), ancho: 2 },
              { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 2 } ] ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Cortá la transmisión, hacé el acta y publicá lo decidido para que cualquiera lo encuentre."),
          piezas: [
            [ { que: "trabajo:MesaSesion", titulo: qsTr("La sesión"), ancho: 7, alto: 1 },
              { que: "trabajo:VideosPorParte", titulo: qsTr("Un video por tema"), ancho: 7, alto: 1 } ],
            [ { que: "control:PanelInformes", titulo: qsTr("Informe de la sesión"), ancho: 6 } ],
            [ { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 9 },
              { que: "control:PanelEventoWeb", titulo: qsTr("Página para compartir"), ancho: 9 } ] ] }
    ]
}

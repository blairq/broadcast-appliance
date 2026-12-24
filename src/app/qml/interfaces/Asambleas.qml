// La ventana de una asamblea con quórum y votación: sindicatos, clubes, cooperativas y consorcios.
// Solo los pasos: la ventana es Guiada.qml.
import QtQml
import QtQuick
import BA

Guiada {
    id: win
    inicio: ({
        arte: "Asambleas", ancha: true, letra: "BarlowCondensed-Bold", texto: "Barlow",
        temas: [
            { id: "voto", nombre: qsTr("Voto"),
              color: { fondo: "#ffffff", tinta: "#241414", tenue: "#6a5252", principal: "#c22f1d", sobrePrincipal: "#ffffff",
                       acento: "#1b2a49", sobreAcento: "#ffffff", tarjeta: "#f7f1f0", linea: "#e6d8d6" } },
            { id: "barrio", nombre: qsTr("Barrio"),
              color: { fondo: "#ffffff", tinta: "#12292c", tenue: "#4d6467", principal: "#1b6d75", sobrePrincipal: "#f1fcfd",
                       acento: "#f2a93b", sobreAcento: "#241703", tarjeta: "#eff6f6", linea: "#d0e3e4" } },
            { id: "cooperativa", nombre: qsTr("Cooperativa"),
              color: { fondo: "#fdfdf9", tinta: "#1b2a17", tenue: "#566650", principal: "#2f6b35", sobrePrincipal: "#f6fdf3",
                       acento: "#f0c43a", sobreAcento: "#1f1a04", tarjeta: "#f1f6ec", linea: "#d6e3cf" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#171212", tinta: "#f8efed", tenue: "#bcaaa7", principal: "#4d1712", sobrePrincipal: "#fff1ee",
                       acento: "#ff8a6b", sobreAcento: "#2a0b05", tarjeta: "#231b1a", linea: "#453130" } }
        ],
        titulo: qsTr("¿Qué se decide hoy?"), bajada: qsTr("Quién vino, si hay quórum y cómo salió cada voto."),
        empezar: qsTr("Convocar una asamblea"), guardados: qsTr("Asambleas guardadas"), enBlanco: qsTr("Asamblea en blanco"),
        pedido: qsTr("Cargá el padrón de socios"),
        sugeridos: [qsTr("Repetí la del año pasado"), qsTr("Escribí la convocatoria")],
        plantillas: {
            "asamblea-votacion": [qsTr("Asamblea con votación"), qsTr("Padrón, quórum y resultado")],
            "asamblea-remota": [qsTr("Asamblea a distancia"), qsTr("Votan desde su casa")],
            "consorcio": [qsTr("Consorcio o club"), qsTr("Propietarios o socios, por mayoría o porcentaje")]
        }
    })
    // El botón grande hace lo que toca (lo dice el modelo: oficio/Acreditacion, «siguiente»), y pregunta
    // antes de lo que no tiene vuelta delante de la gente.
    readonly property var asamblea: (Studio.oficio.vista || {}).privado || ({})
    readonly property var urna: Studio.publico.votacion || ({})
    readonly property bool votando: urna.abierta === true && urna.modo === "formal"
    // La página con la que se vota sale con los colores de esta ventana.
    readonly property string coloresDelTema: JSON.stringify(Theme.tema ? Theme.tema.color : {})
    onColoresDelTemaChanged: Studio.uiGuardar("equipo.tema.colores", coloresDelTema)
    function hacer(que, datos) { const e = Studio.oficio.hacer(que, datos || {}); if (e !== "") Studio.notify(e, "error"); return e === "" }
    // Se graba a los vecinos hablando: antes se dice en voz alta, y queda en el acta. En un ensayo, no hace falta.
    readonly property bool avisado: !!asamblea.avisoGraba || asamblea.ensayo === true || !!asamblea.cerrada
    function empezarAGrabar() {
        if (avisado) { Studio.emision.toggleRecording(); return }
        confirm({
            title: qsTr("¿Ya avisaste que se graba?"),
            text: qsTr("Decilo en voz alta, y preguntá si alguien no quiere aparecer. Queda en el acta, con la hora."),
            accept: qsTr("Sí, grabar"), reject: qsTr("Todavía no"),
            action: function() { if (win.hacer("aviso_graba", { sinDeshacer: true }) && !Studio.aire.recording) Studio.emision.toggleRecording() }
        })
    }
    // Quién está de verdad en la sala de video: si a uno que está lejos se le corta, la puerta lo dice.
    readonly property int lejos: (asamblea.miembros || []).filter(m => m.presente && m.como === "remoto").length
    readonly property int cortados: (asamblea.miembros || []).filter(m => m.titular === "" && m.corteMin >= 0).length
    onLejosChanged: revisarSala.restart()
    readonly property Instantiator enLaSala: Instantiator {
        model: Studio.conference.lugares
        delegate: QtObject { required property string nombre; required property string pid; onPidChanged: revisarSala.restart(); onNombreChanged: revisarSala.restart() }
        onObjectAdded: revisarSala.restart()
        onObjectRemoved: revisarSala.restart()
    }
    readonly property Timer revisarSala: Timer { // unos segundos: una conexión que parpadea no es alguien que se fue
        interval: 5000
        onTriggered: {
            if (win.lejos === 0) return
            const n = []
            for (let i = 0; i < win.enLaSala.count; ++i) { const x = win.enLaSala.objectAt(i); if (x && x.pid !== "") n.push(x.nombre) }
            Studio.oficio.hacer("conectados", { nombres: n, sinDeshacer: true })
        }
    }
    function loQueToca() {
        const s = asamblea.siguiente || {}, a = (asamblea.asuntos || []).find(x => x.id === s.id) || {}
        if (votando) {
            const faltan = Math.max(0, (urna.presentes || 0) - (urna.votaron || 0))
            return { texto: qsTr("Cerrar la votación"), icono: "✓", confirmar: [ faltan > 0 ? qsTr("Todavía no votaron %1. Una vez cerrada, no pueden votar más.").arg(faltan) : "",
                                  urna.secreta === true && (urna.votaron || 0) < 5 ? qsTr("Es secreta y votaron %1: con menos de cinco se dice qué salió, pero no cuántos votos tuvo cada opción, para que no se sepa quién votó qué.").arg(urna.votaron || 0) : "" ].filter(t => t !== "").join(" "),
                     hace: () => Studio.publico.cerrarVotacion() }
        }
        // Alguien trae más poderes que el máximo: no se empieza ni se vota hasta resolverlo (el motor lo dice).
        if (asamblea.bloqueo && (s.que === "constituir" || s.que === "votar"))
            return { texto: qsTr("Sobran poderes: mirá el aviso"), icono: "", activo: false, hace: () => {} }
        switch (s.que) {
        case "esperar": return { texto: qsTr("Esperando quórum"), icono: "", activo: false, hace: () => {} }
        case "segunda": return { texto: qsTr("Segunda convocatoria"), icono: "→", hace: () => win.hacer("convocatoria", { segunda: true }) }
        // Antes de hora u otro día que el convocado: se dice en la confirmación, y queda en el acta.
        case "constituir": return { texto: qsTr("Empezar la asamblea"), icono: "▶", confirmar: (asamblea.fueraDeHora ? asamblea.fueraDeHora + " " : "") + qsTr("Queda asentado en el acta que hay quórum y la hora."), hace: () => win.hacer("constituir", { confirmar: true }) }
        case "tratar": return { texto: qsTr("Pasar al asunto que sigue"), icono: "→", hace: () => win.hacer("tratar", { id: a.id }) }
        case "tratado": return { texto: qsTr("Terminar el informe"), icono: "✓", hace: () => win.hacer("asunto", { id: a.id, resultado: qsTr("Se informó") }) }
        case "votar": return { texto: qsTr("Abrir la votación"), icono: "▶", activo: ((asamblea.urna || {}).presentes || 0) > 0 && (a.opciones || []).length > 1,
                               confirmar: cortados > 0 ? qsTr("%1 que están a distancia no están conectados. Fijate en «La puerta» si se fueron: cuentan para el quórum y no van a poder votar.").arg(cortados) : "",
                               hace: () => Studio.publico.abrirVotacion(a.titulo, a.opciones, "formal", a.secreta === true, false, a.regla) }
        case "segunda_vuelta": return { texto: qsTr("Volver a votar entre los empatados"), icono: "→", confirmar: qsTr("El empate queda en el acta y se vota de nuevo, solo entre los que empataron."), hace: () => win.hacer("segunda_vuelta", { id: a.id }) }
        case "fin_ensayo": return { texto: qsTr("Terminar el ensayo"), icono: "✓", confirmar: qsTr("Todos vuelven a faltar y se borran los resultados. Quedan la lista, los poderes, las reglas y los asuntos."), hace: () => win.hacer("todos_afuera") }
        case "cerrar": return { texto: qsTr("Terminar la asamblea"), icono: "✓", confirmar: qsTr("Queda la hora de cierre en el acta."), hace: () => win.hacer("cerrar") }
        case "acta": return { texto: qsTr("Ir al acta"), icono: "→", hace: () => win.irA("7") }
        }
        return { texto: qsTr("Cargar la lista"), icono: "→", hace: () => win.irA("2") }
    }
    trabajo: ({
        izquierda: ["AsambleaCostado"], centro: ["AsambleaSala", "AsambleaPuerta", "Programa"], derecha: ["Palabra", "Remotos"],
        titulos: { AsambleaSala: qsTr("La asamblea"), AsambleaPuerta: qsTr("La puerta"), Remotos: qsTr("A distancia") },
        empezar: qsTr("Empezar la asamblea"), seguir: qsTr("Siguiente"), principal: win.loQueToca, microfonos: true,
        pedido: qsTr("¿Quiénes no votaron todavía?")
    })
    // Lo que se transmite es para los miembros: nunca público por descuido.
    transmision: ({
        plataformas: ["youtube"], privacidad: "unlisted", conEspera: true, calla: true, grabar: win.avisado, caras: true,
        faltaGrabar: win.avisado ? "" : qsTr("Antes de grabar hay que avisarlo en la sala: tocá «Grabar», arriba, y confirmalo."),
        avisoPublico: qsTr("Cualquiera va a poder ver la asamblea, con los nombres y las caras de los miembros."),
        titulo: qsTr("Asamblea"), espera: qsTr("La asamblea empieza en unos minutos")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Creá la asamblea desde una plantilla, decí cuándo y dónde es, y cargá el balance y los demás documentos."),
          piezas: [
            { que: "control:PanelConfiguraciones", titulo: qsTr("Tus asambleas"), ancho: 1 },
            [ { que: "trabajo:AsambleaCuando", titulo: qsTr("Cuándo y dónde"), ancho: 1, alto: 3 },
              { que: "control:PanelDocumentos", titulo: qsTr("Documentos"), ancho: 1, alto: 2 } ] ] },
        { titulo: qsTr("Miembros"),
          ayuda: qsTr("Pegá la lista de la planilla y marcá los poderes a medida que llegan."),
          piezas: [
            { que: "trabajo:AsambleaPlanilla", titulo: qsTr("La lista"), ancho: 2 },
            { que: "trabajo:AsambleaPuerta", titulo: "", ancho: 3 } ] },
        { titulo: qsTr("Reglas"),
          ayuda: qsTr("Lo que dice tu estatuto: el quórum, las dos convocatorias, los poderes y con qué se aprueba."),
          piezas: [
            { que: "trabajo:AsambleaEstatuto", titulo: qsTr("El estatuto"), ancho: 5 },
            { que: "trabajo:AsambleaDatos", titulo: qsTr("Para el acta"), ancho: 2 } ] },
        { titulo: qsTr("Asuntos"),
          ayuda: qsTr("Lo que se va a tratar, en orden. Tocá uno para decir con qué mayoría se aprueba y si es secreto."),
          piezas: [ { que: "trabajo:AsambleaAsuntos", titulo: "", ancho: 1 } ] },
        { titulo: qsTr("Convocar"),
          ayuda: qsTr("La hoja para imprimir y la página de la asamblea, con la fecha, los asuntos y los documentos con clave. La página no muestra ningún nombre."),
          piezas: [
            { que: "trabajo:AsambleaConvocar", titulo: qsTr("Para imprimir"), ancho: 2 },
            { que: "control:PanelEventoWeb", titulo: qsTr("La página de la asamblea"), ancho: 3 } ] },
        { titulo: qsTr("Vivo"),
          ayuda: qsTr("Solo si hay miembros que la siguen sin votar. Para votar a distancia hay que entrar a la sala."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3, alto: 3 },
              { que: "trabajo:Microfonos", titulo: qsTr("Micrófonos de la mesa"), ancho: 3, alto: 1 } ],
            [ { que: "tarjeta:Outputs", titulo: qsTr("Grabación y transmisión"), ancho: 2, alto: 3 },
              { que: "tarjeta:Lobby", titulo: qsTr("Quién espera para entrar"), ancho: 2, alto: 2 } ] ] },
        { titulo: qsTr("Acta"),
          ayuda: qsTr("Completá quién presidió y quién firma, y hacé el acta. Se abre para imprimir o en Word."),
          piezas: [
            { que: "trabajo:AsambleaActa", titulo: qsTr("El acta"), ancho: 3 },
            [ { que: "trabajo:AsambleaLista", titulo: qsTr("Cómo salió cada asunto"), ancho: 2 },
              { que: "trabajo:AsambleaRespaldo", titulo: qsTr("Por si alguien la discute"), ancho: 2 } ] ] }
    ]
}

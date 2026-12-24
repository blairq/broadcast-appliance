// La ventana del docente que da clase en el aula y a distancia: los pasos (la ventana es Guiada.qml) y dos
// cosas que un docente solo no puede acordarse de hacer, grabar y marcar presente al que entra desde su casa.
import QtQuick
import BA

Guiada {
    id: win
    /// Si «Empezar la clase» también graba. Vale para todas las clases de esta computadora.
    property bool grabarAlEmpezar: true
    function elegirGrabarAlEmpezar(si) { grabarAlEmpezar = si; Studio.uiGuardar("equipo.clase.grabar", si) }
    Component.onCompleted: grabarAlEmpezar = Studio.uiValor("equipo.clase.grabar", true) !== false
    function avanzar() {
        if (!enMarcha && yaDada) oficio.hacer("reiniciar", {}) // los minutos del video eran de la otra vez
        if (conGuion && !enMarcha && grabarAlEmpezar && !Studio.aire.recording) {
            Studio.emision.toggleRecording()
            toast(qsTr("La clase se está grabando en esta computadora"), "ok")
        }
        if (conGuion) { corridaVm.go(); return }
        if (escenas.length > 0) Studio.escenas.takeScene(escenas[(escenas.indexOf(Studio.currentScene) + 1) % escenas.length])
    }

    // --- El plan de la clase ---------------------------------------------------------------------
    // Los temas salen del guion y van a la página del curso, con el minuto del video en que se dio cada uno.
    readonly property var oficio: Studio.oficio || null
    readonly property var clase: oficio && oficio.vista ? oficio.vista : ({})
    readonly property bool yaDada: Object.values((clase.privado || {}).tiempos || {}).some(t => t.empezoMs > 0 && Date.now() - t.empezoMs > 12 * 3600000)
    property int temaActual: -1
    readonly property int bloqueAlAire: enMarcha && corridaVm.actual.bloque !== undefined ? corridaVm.actual.bloque : -1
    // Un paso suelto, metido en el medio del guion, no corta el tema.
    onBloqueAlAireChanged: if (bloqueAlAire >= 0) temaActual = bloqueAlAire
    onEnMarchaChanged: if (!enMarcha) temaActual = -1
    readonly property string plan: JSON.stringify({
        momentos: (Studio.evento.guionVm.guion.bloques || []).map((b, i) => ({ clave: b.id || String(i + 1), titulo: b.nombre, minutos: Math.round(b.duracionSeg / 60) })),
        actual: temaActual,
        documentos: Array.from(Studio.documentos.lista).filter(d => d.publico !== false).map(d => ({ id: d.id, secciones: Array.from(d.secciones || []) }))
    })
    readonly property double grabaDesde: Studio.aire.recording ? Studio.aire.grabaDesdeMs : 0
    // Lo hace la ventana, no el docente: no cuenta para «Deshacer».
    function seguirPlan() { if (oficio && plan) oficio.hacer("seguir", Object.assign(JSON.parse(plan), { sinDeshacer: true })) }
    onPlanChanged: Qt.callLater(seguirPlan)
    onGrabaDesdeChanged: Qt.callLater(seguirPlan)
    onOficioChanged: Qt.callLater(seguirPlan)
    /// Lo que se hace desde las piezas: el error, si lo hay, a la vista.
    function enLaClase(accion, datos) {
        const e = oficio.hacer(accion, datos || {})
        if (e) toast(e, "error")
        return !e
    }

    // --- Presentes desde su casa ---------------------------------------------------------------
    /// Los que entraron con un nombre que no está en la lista: se elige quién es en «Asistencia».
    property var sinReconocer: []
    /// Quién dijo el docente que es cada nombre: {nombre con el que entró: nombre en la lista}.
    property var alias: ({})
    /// Sin tildes, mayúsculas, comas ni orden: «Benítez, Tomás» es «tomas benitez».
    function mismoNombre(t) {
        return t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().split(/[^a-z0-9]+/).filter(x => x !== "").sort().join(" ")
    }
    function presenteDesdeCasa(nombre) {
        const padronVm = Studio.evento.padronVm, clave = mismoNombre(nombre)
        const son = Array.from(padronVm.padron).filter(p => p.nombre === alias[nombre] || (clave !== "" && mismoNombre(p.nombre) === clave))
        if (son.length !== 1) { // ninguno, o dos que se llaman igual: que lo diga el docente
            if (!sinReconocer.includes(nombre)) sinReconocer = sinReconocer.concat([nombre])
            return
        }
        sinReconocer = sinReconocer.filter(n => n !== nombre)
        if (son[0].estado === "llego") return
        padronVm.cambiarAsistente(son[0].id, { canal: "online" })
        padronVm.acreditar(son[0].id, "lobby")
    }
    function esAlumno(nombre, enLaLista) {
        alias = Object.assign({}, alias, { [nombre]: enLaLista })
        sinReconocer = sinReconocer.filter(n => n !== nombre)
    }
    /// La lista cambió: se vuelve a mirar quién está conectado.
    function marcarConectados() { for (let i = 0; i < conectados.count; ++i) presenteDesdeCasa(conectados.objectAt(i).name) }
    Instantiator {
        id: conectados
        model: Studio.conference.inside
        delegate: QtObject {
            required property string name
            Component.onCompleted: win.presenteDesdeCasa(name)
            onNameChanged: win.presenteDesdeCasa(name)
        }
    }

    // Hay menores: el video es para quien tenga el enlace, nunca para cualquiera sin avisar.
    transmision: ({
        plataformas: ["youtube"], privacidad: "unlisted",
        avisoPublico: qsTr("Cualquiera va a poder ver a tus alumnos, y también encontrar el video buscando."),
        titulo: qsTr("Clase de hoy"), espera: qsTr("La clase ya empieza"), conEspera: true, grabar: true, caras: true
    })
    inicio: ({
        arte: "Maestros", ancha: false, letra: "Baloo2-Bold", texto: "Nunito",
        temas: [
            { id: "recreo", nombre: qsTr("Recreo"),
              color: { fondo: "#ffffff", tinta: "#14213d", tenue: "#51607d", principal: "#1d56c9", sobrePrincipal: "#ffffff",
                       acento: "#ffc93c", sobreAcento: "#14213d", tarjeta: "#eef3fd", linea: "#d3def5" } },
            { id: "pizarron", nombre: qsTr("Pizarrón"),
              color: { fondo: "#0f221d", tinta: "#f1f7f3", tenue: "#a9c2b7", principal: "#17493d", sobrePrincipal: "#f4fbf7",
                       acento: "#ffd166", sobreAcento: "#1c1a0c", tarjeta: "#17332b", linea: "#2a5145" } },
            { id: "cuaderno", nombre: qsTr("Cuaderno"),
              color: { fondo: "#fffaf0", tinta: "#2a2320", tenue: "#6b5d55", principal: "#c8452f", sobrePrincipal: "#fff8ef",
                       acento: "#1d4e89", sobreAcento: "#ffffff", tarjeta: "#fbf0df", linea: "#ead9c0" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#0e1424", tinta: "#eef2fb", tenue: "#a6b1ca", principal: "#1d2f5e", sobrePrincipal: "#f2f5fd",
                       acento: "#ffc93c", sobreAcento: "#14213d", tarjeta: "#182138", linea: "#2c3a5e" } }
        ],
        titulo: qsTr("¿Qué clase vas a dar hoy?"), bajada: qsTr("Elegí una y arrancá. Lo demás ya está armado."),
        lema: qsTr("Los que están en el aula y los que están en casa, en la misma clase."), // la pantalla de carga
        empezar: qsTr("Empezar una clase"), guardados: qsTr("Tus clases"), enBlanco: qsTr("Clase en blanco"),
        pedido: qsTr("Armá una clase de 40 minutos sobre la célula"),
        sugeridos: [qsTr("Repetí la clase de ayer"), qsTr("Preparame un repaso")],
        plantillas: {
            "clase-hibrida": [qsTr("Clase híbrida"), qsTr("Alumnos en el aula y en su casa")],
            "clase-grabada": [qsTr("Clase grabada"), qsTr("Vos y tus láminas, sin alumnos")],
            "taller": [qsTr("Taller"), qsTr("Todos se ven y participan")],
            "webinar": [qsTr("Clase o charla online"), qsTr("Con inscriptos, preguntas y material")]
        }
    })
    trabajo: ({
        izquierda: ["Momentos", "ClaseMando"], centro: ["Programa"], abajo: "Escenas", derecha: ["ClaseEnCasa", "Preguntas"],
        titulos: { ClaseEnCasa: qsTr("En casa"), Momentos: qsTr("Temas"), ClaseMando: qsTr("Preguntale al curso") },
        empezar: qsTr("Empezar la clase"), seguir: qsTr("Siguiente lámina"), principal: "lamina",
        pedido: qsTr("Mostrá otro ejemplo con una torta")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Elegí la clase y escribí de qué es y qué hay de tarea."),
          piezas: [
            { que: "trabajo:ClaseClases", titulo: qsTr("Tus clases"), ancho: 1 },
            { que: "trabajo:ClaseTareas", titulo: qsTr("La clase y la tarea"), ancho: 1 } ] },
        { titulo: qsTr("Materiales"),
          ayuda: qsTr("Lo que sumes lo ve el curso en la página de la clase. Decí a qué tema va cada cosa; lo que es solo tuyo, dejalo privado."),
          piezas: [ { que: "control:PanelDocumentos", titulo: qsTr("Guías, láminas y lecturas"), ancho: 1 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Hablá y mirá la lista: lo que tiene ✓ ya está. Lo demás dice qué hacer."),
          piezas: [
            { que: "trabajo:ClaseListo", titulo: qsTr("¿Está todo listo?"), ancho: 2 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 2 },
              { que: "trabajo:ClaseSonido", titulo: qsTr("Sonido"), ancho: 2 } ],
            [ { que: "tarjeta:Guests", titulo: qsTr("Alumnos a distancia"), ancho: 2 },
              { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 2 } ] ] },
        { titulo: qsTr("Si transmitís"),
          ayuda: qsTr("Solo si la clase sale por YouTube. Mirá cómo se ve afuera y elegí si se tapan las caras de los chicos."),
          piezas: [ { que: "trabajo:Rostros", titulo: qsTr("Ocultar rostros"), ancho: 1 } ] },
        { titulo: qsTr("Asistencia"),
          ayuda: qsTr("Los que entran desde su casa con su nombre se marcan solos. A los del aula, con un toque."),
          piezas: [
            { que: "trabajo:ClaseAsistencia", titulo: qsTr("Alumnos"), ancho: 2 },
            { que: "trabajo:ClaseEnCasa", titulo: qsTr("En casa"), ancho: 1 } ] },
        { titulo: qsTr("Dar la clase"),
          ayuda: qsTr("Tocá una escena o pasá las páginas del PDF. Los temas se dan desde «Volver a trabajar»."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "trabajo:Momentos", titulo: qsTr("Temas"), ancho: 2 },
              { que: "tarjeta:Pdf", titulo: qsTr("PDF"), ancho: 2 } ] ] },
        { titulo: qsTr("Preguntas"),
          ayuda: qsTr("Elegí qué pregunta se responde y mostrala en pantalla."),
          piezas: [
            { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 3 },
            { que: "control:PanelPreguntas", titulo: qsTr("Preguntas de los alumnos"), ancho: 2 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Dejá de grabar y mandá lo que haga falta. Lo demás ya quedó guardado."),
          piezas: [
            { que: "trabajo:ClaseCierre", titulo: qsTr("Para cerrar"), ancho: 1 },
            { que: "trabajo:ClaseTareas", titulo: qsTr("La clase y la tarea"), ancho: 1 } ] }
    ]
}

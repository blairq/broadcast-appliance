// La ventana del docente que da clase en el aula y a distancia: los pasos (la ventana es Guiada.qml) y dos
// cosas que un docente solo no puede acordarse de hacer, grabar y marcar presente al que entra desde su casa.
import QtQuick
import BA
import "../controls"
import "trabajo"

Guiada {
    id: win
    /// Si «Empezar la clase» también graba. Vale para todas las clases de esta computadora.
    property bool grabarAlEmpezar: true
    function elegirGrabarAlEmpezar(si) { grabarAlEmpezar = si; Studio.uiGuardar("equipo.clase.grabar", si) }
    Component.onCompleted: { grabarAlEmpezar = Studio.uiValor("equipo.clase.grabar", true) !== false; pedirEntrada(); asegurarPagina() }

    // --- La marcha de la clase ------------------------------------------------------------------
    readonly property var bloques: Array.from(Studio.evento.guionVm.guion.bloques || [])
    readonly property bool quedanTemas: temaActual < bloques.length - 1
    property double ultimoToque: 0
    /// Un toque, un tema. El primero empieza la clase (y graba); dos toques seguidos cuentan como uno.
    function avanzar() {
        if (Date.now() - ultimoToque < 900) return
        ultimoToque = Date.now()
        if (enMarcha) { if (quedanTemas) corridaVm.irA(temaActual + 1, 0); return }
        if (asistenciaVieja) {
            confirm({ title: qsTr("La asistencia es del %1").arg(diaDe(diaAsistencia)),
                text: qsTr("Para esta clase hay que tomarla de nuevo: la lista queda igual y nadie figura presente. Si todavía no la pasaste a preceptoría, cancelá y copiala desde «Asistencia»."),
                accept: qsTr("Empezar con la asistencia en cero"), reject: qsTr("Cancelar"), action: () => { tomarDeNuevo(); empezar() } })
            return
        }
        empezar()
    }
    function empezar() {
        const vm = Studio.evento.guionVm
        if (yaDada) oficio.hacer("reiniciar", { conLista: true }) // los minutos del video eran de la otra vez
        if (conGuion && bloques.length === 0) { // una clase en blanco también empieza
            vm.agregarBloque(qsTr("La clase"))
            vm.agregarCue(0, "nota")
            vm.guardar()
        }
        if (grabarAlEmpezar && !Studio.aire.recording) {
            Studio.emision.toggleRecording()
            if (!win.faltaParaGrabar) toast(qsTr("La clase se está grabando en esta computadora"), "ok")
        }
        if (conGuion) corridaVm.go()
    }
    /// Tocó el timbre: se deja de grabar y la página dice que la clase terminó. El vivo se corta aparte.
    function terminarClase() {
        if (Studio.publico.votacion && Studio.publico.votacion.abierta === true) Studio.publico.cerrarVotacion()
        if (clase.consigna) enLaClase("cerrar_consigna")
        if (Studio.aire.recording) Studio.emision.toggleRecording()
        if (enMarcha) corridaVm.parar()
        enInicio = false; preparando = true
        paso = pasos.length - 1
        if (Studio.aire.transmitiendo) { toast(qsTr("La clase sigue saliendo en vivo: terminala acá."), "warn"); openStreamDialog() }
    }
    /// «Grabar», desde cualquier pantalla: un toque sin querer no corta el video.
    function pedirGrabar() {
        if (!Studio.aire.recording) { Studio.emision.toggleRecording(); return }
        confirm({ title: qsTr("¿Dejar de grabar?"), text: enMarcha ? qsTr("La clase todavía no terminó. Si después volvés a grabar, queda en otro video.") : qsTr("Si después volvés a grabar, queda en otro video."),
                  accept: qsTr("Dejar de grabar"), reject: qsTr("Seguir grabando"), action: () => { if (Studio.aire.recording) Studio.emision.toggleRecording() } })
    }
    /// Se pasó la hora y se sigue grabando: lo que más cuesta es acordarse de cortar.
    readonly property int minutosDeMas: {
        const p = clase.privado || {}, empezo = Object.values(p.tiempos || {}).map(t => t.empezoMs).filter(t => t > 0)
        if (!enMarcha || !Studio.aire.recording || !(p.minutos > 0) || empezo.length === 0) return 0
        return Math.floor((Reloj.ahora - Math.min(...empezo)) / 60000) - p.minutos
    }
    readonly property bool sePaso: minutosDeMas >= 5
    onSePasoChanged: if (sePaso) toast(qsTr("Se pasó la hora de la clase y se sigue grabando."), "warn")

    // --- Tapar -----------------------------------------------------------------------------------
    // Sin preguntar: cuando hace falta, hace falta ya. Y volver es lo mismo.
    readonly property bool tapada: !!Studio.salidas.placa.ftb
    function tapar() { Studio.salidas.ftbUi(!tapada, 200, "bajar") }
    Shortcut { sequences: ["Ctrl+T", "F9"]; context: Qt.ApplicationShortcut; enabled: !win.enInicio; onActivated: win.tapar() }
    // En «Trabajo» el botón está en su pieza; en los pasos, al costado mientras algo salga o se grabe.
    BotonTapar {
        visible: !win.enInicio && win.preparando && (win.tapada || Studio.aire.recording || Studio.aire.transmitiendo)
        parent: win.contentItem
        z: 41
        x: 16; width: 220
        y: win.height - height - 262
    }

    /// Al proyector va solo lo que se ve, nunca esta ventana.
    function alProyector(monitor) { Studio.pantallasConectadas.asignar(monitor, ["programa"], true) }

    // --- Los enlaces -------------------------------------------------------------------------------
    // Uno solo para el curso: la página de la clase, con su clave. Desde ahí entran, contestan y ven la tarea.
    readonly property bool internet: !!Studio.enlaces && Studio.enlaces.hayTunel
    /// Para entrar a la clase desde afuera, con el PIN adentro. Vacío mientras no ande desde afuera.
    property string enlaceEntrar: ""
    readonly property string enlaceCurso: {
        const w = internet ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") : null
        const u = w ? String(w.remoto || "") : ""
        return u.indexOf("#k=") > 0 ? u : ""
    }
    function pedirEntrada() { if (internet) Studio.conference.requestQr("remote", true); else enlaceEntrar = "" }
    function copiarEnlaceCurso() {
        Studio.copiar(enlaceCurso)
        toast(qsTr("Enlace de la clase copiado. Pegalo en el grupo del curso: con ese entran, contestan y ven la tarea."), "ok")
    }
    function copiarEnlaceEntrar() {
        Studio.copiar(enlaceEntrar)
        toast(qsTr("Enlace para entrar con cámara copiado. Mandáselo al que se le cortó o no encuentra el botón."), "ok")
    }
    onInternetChanged: pedirEntrada()
    Connections {
        target: Studio.conference
        function onQrReady(t, url) { if (t === "remote" && url.indexOf("pin=") >= 0) win.enlaceEntrar = url }
        function onSalaChanged() { win.enlaceEntrar = ""; win.pedirEntrada() }
    }
    // La página se arma sola: una clase nueva todavía no la tiene.
    Connections {
        target: Studio.evento.webVm
        function onWebChanged() { Qt.callLater(win.asegurarPagina) }
    }
    function asegurarPagina() {
        const e = Studio.evento
        if (e.guionVm.abierto !== "" && e.webVm.web.hay === false) e.webVm.generarWeb(false)
    }
    /// «Entrar a la clase», en la página: solo mientras la clase no terminó.
    readonly property string entradaEnLaPagina: corridaVm.estado === "terminado" ? "" : enlaceEntrar
    onEntradaEnLaPaginaChanged: Qt.callLater(ponerEntrada)
    function ponerEntrada() { if (oficio && (clase.entrada || "") !== entradaEnLaPagina) oficio.hacer("entrada", { enlace: entradaEnLaPagina, sinDeshacer: true }) }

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
    onOficioChanged: { Qt.callLater(seguirPlan); Qt.callLater(ponerEntrada) }
    /// Lo que se hace desde las piezas: el error, si lo hay, a la vista.
    function enLaClase(accion, datos) {
        const e = oficio.hacer(accion, datos || {})
        if (e) toast(e, "error")
        return !e
    }

    // --- La asistencia -----------------------------------------------------------------------------
    /// Los alumnos de verdad: los «‹Alumno 1›» de una plantilla no lo son.
    readonly property var alumnos: Array.from(Studio.evento.padronVm.padron).filter(p => !/^[‹<]/.test(p.nombre))
    /// Cuándo se tomó: la llegada más vieja de los que figuran presentes (0: todavía no se tomó).
    readonly property double diaAsistencia: alumnos.filter(p => p.estado === "llego" && p.llegoMs > 0).reduce((m, p) => m === 0 ? p.llegoMs : Math.min(m, p.llegoMs), 0)
    function mismoDia(a, b) { return Qt.formatDate(new Date(a), "yyyy-MM-dd") === Qt.formatDate(new Date(b), "yyyy-MM-dd") }
    readonly property bool asistenciaVieja: diaAsistencia > 0 && !mismoDia(diaAsistencia, Date.now())
    function diaDe(ms) { return new Date(ms).toLocaleDateString(Qt.locale(), "dddd d/M") }
    /// Los mismos alumnos, sin la llegada de la otra clase (la hora solo se borra anotándolos de nuevo).
    function tomarDeNuevo() {
        const padronVm = Studio.evento.padronVm, antes = alumnos
        for (const p of antes) {
            padronVm.quitarAsistente(p.id)
            padronVm.anotar({ nombre: p.nombre, papel: p.papel, contacto: p.contacto, nota: p.nota, canal: "sin_definir" })
        }
        marcarConectados()
    }

    // --- Presentes desde su casa ---------------------------------------------------------------
    /// Los que están adentro con un nombre que no está en la lista: se elige quién es en «Asistencia».
    property var sinReconocer: []
    /// Quién dijo el docente que es cada nombre: {nombre con el que entró: nombre en la lista, o "" si no es
    /// un alumno}. Queda guardado con la clase.
    readonly property var alias: (clase.privado || {}).alias || ({})
    /// Los que no se muestran nunca: «Dar la palabra» les pasa solo la voz.
    readonly property var soloVoz: (clase.privado || {}).soloVoz || []
    /// Sin tildes, mayúsculas, comas ni orden: «Benítez, Tomás» es «tomas benitez».
    function mismoNombre(t) {
        return t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().split(/[^a-z0-9]+/).filter(x => x !== "").sort().join(" ")
    }
    /// El alumno de la lista con ese nombre de entrada, o null: ninguno, o dos que se llaman igual.
    function alumnoDe(nombre) {
        const clave = mismoNombre(nombre)
        const son = alumnos.filter(p => p.nombre === alias[nombre] || (clave !== "" && mismoNombre(p.nombre) === clave))
        return son.length === 1 ? son[0] : null
    }
    /// Entró con un nombre que no está en la lista («iPhone de Ana») y nadie dijo quién es: mientras se transmite o se
    /// graba no se lo muestra, porque puede ser uno de los que no se muestran.
    function esperaNombre(nombre) {
        return (Studio.aire.transmitiendo || Studio.aire.recording) && alumnos.length > 0 && alias[nombre] !== "" && alumnoDe(nombre) === null
    }
    function noSeMuestra(nombre) { const a = alumnoDe(nombre); return a !== null ? soloVoz.includes(a.nombre) : esperaNombre(nombre) }
    function presenteDesdeCasa(nombre) {
        if (asistenciaVieja || alias[nombre] === "") return
        const padronVm = Studio.evento.padronVm, a = alumnoDe(nombre)
        if (a === null) { // que lo diga el docente
            if (!sinReconocer.includes(nombre)) sinReconocer = sinReconocer.concat([nombre])
            return
        }
        sinReconocer = sinReconocer.filter(n => n !== nombre)
        if (a.estado === "llego") return
        padronVm.cambiarAsistente(a.id, { canal: "online" })
        padronVm.acreditar(a.id, "lobby")
    }
    /// `enLaLista` vacío: es la prueba del docente, un padre, el ayudante.
    function esAlumno(nombre, enLaLista) {
        enLaClase("quien_es", { nombre: nombre, alumno: enLaLista, sinDeshacer: true })
        sinReconocer = sinReconocer.filter(n => n !== nombre)
    }
    function apagarCamara(uid) { Studio.conference.request(uid, "mute-cam") }
    /// Dar la palabra. Al que no se puede mostrar, recién cuando su cámara está apagada: sale solo la voz.
    function darLaPalabra(uid, nombre, conCamara) {
        if (noSeMuestra(nombre)) {
            if (conCamara) { apagarCamara(uid); toast(esperaNombre(nombre) ? qsTr("%1 no está en la lista. Decí quién es en «Asistencia», o tocá de nuevo cuando apague la cámara: sale solo la voz.").arg(nombre) : qsTr("%1 no se muestra. Le pedimos que apague la cámara: tocá de nuevo cuando esté apagada.").arg(nombre), "warn"); return }
            toast(qsTr("Sale solo la voz de %1").arg(nombre), "ok")
        }
        Studio.conference.speakerOnAir(uid, true)
        Studio.conference.request(uid, "lower-hand")
    }
    function seFue(nombre) { sinReconocer = sinReconocer.filter(n => n !== nombre) }
    /// La lista cambió: se vuelve a mirar quién está conectado.
    function marcarConectados() { for (let i = 0; i < conectados.count; ++i) presenteDesdeCasa(conectados.objectAt(i).name) }
    Instantiator {
        id: conectados
        model: Studio.conference.inside
        delegate: QtObject {
            required property string uid
            required property string name
            required property bool cam
            /// Al que no se puede mostrar se le apaga la cámara apenas la prende: así no aparece en ninguna escena.
            readonly property bool sobra: cam && win.noSeMuestra(name)
            onSobraChanged: if (sobra) win.apagarCamara(uid)
            Component.onCompleted: win.presenteDesdeCasa(name)
            Component.onDestruction: win.seFue(name)
            onNameChanged: win.presenteDesdeCasa(name)
        }
    }

    // --- La pantalla del aula ----------------------------------------------------------------------
    // Lo que se le pregunta al curso, en la escena que va al proyector (gráfico «pantalla-aula»): la pregunta con
    // cuántos contestaron, los resultados, la consigna con lo que queda y la pregunta escrita que se responde.
    // Nada lleva nombres. Es lo mismo que sale en la página: no se carga dos veces.
    readonly property var preguntaElegida: Array.from(Studio.publico.preguntas || []).find(p => p.estado === "al_aire") || null
    /// El resultado que ya se miró: se guarda con la clase para que no vuelva a aparecer.
    readonly property bool resultadoVisto: { const v = Studio.publico.votacion; return !!v && v.hubo === true && (clase.privado || {}).visto === claveDe(v) }
    function claveDe(v) { return String(v.desdeMs || v.pregunta || "") }
    function cuantoQueda(hastaMs) {
        const s = Math.ceil((hastaMs - Reloj.ahora) / 1000)
        // En la imagen no corre el segundero: minutos y, al final, de a diez segundos.
        return s <= 0 ? qsTr("¡Tiempo!") : s > 60 ? qsTr("Quedan %n min", "", Math.ceil(s / 60)) : qsTr("Quedan %1 segundos").arg(Math.ceil(s / 10) * 10)
    }
    readonly property string paraElAula: {
        const v = Studio.publico.votacion, c = clase.consigna
        const d = { tema: Theme.tema ? Theme.tema.id : "recreo", titulo: clase.tema || Studio.evento.guionVm.guion.nombre || "", rotulo: "", texto: "", detalle: "", opciones: [], pie: qsTr("Apuntá con la cámara del celular") }
        if (v && v.hubo === true && v.abierta === true)
            Object.assign(d, { rotulo: qsTr("Contestá con el celular"), texto: v.pregunta, detalle: qsTr("Contestaron %1").arg(v.votaron), opciones: (v.opciones || []).map(o => ({ texto: o, votos: -1 })) })
        else if (preguntaElegida) Object.assign(d, { rotulo: qsTr("Preguntan"), texto: preguntaElegida.texto })
        else if (c) Object.assign(d, { rotulo: qsTr("Ahora"), texto: c.titulo, detalle: c.hastaMs > 0 ? cuantoQueda(c.hastaMs) : c.detalle || "" })
        else if (v && v.hubo === true && !resultadoVisto)
            Object.assign(d, { rotulo: qsTr("Lo que contestaron"), texto: v.pregunta, opciones: (v.resultado || []).map(r => ({ texto: r.opcion, votos: r.votos })) })
        return JSON.stringify(d)
    }
    readonly property bool hayAlgoParaElAula: !!clase.consigna || preguntaElegida !== null || (!!Studio.publico.votacion && Studio.publico.votacion.hubo === true && !resultadoVisto)
    readonly property var fuentesDelAula: Studio.rotulador ? Array.from(Studio.rotulador.fuentes).filter(f => f.grafico === "pantalla-aula") : []
    readonly property string escenaDelAula: fuentesDelAula.length > 0 ? fuentesDelAula[0].escena : ""
    readonly property bool seVeEnElAula: fuentesDelAula.some(f => f.escenaAlAire)
    onParaElAulaChanged: Qt.callLater(escribirEnElAula)
    onFuentesDelAulaChanged: Qt.callLater(escribirEnElAula)
    function escribirEnElAula() {
        for (const f of fuentesDelAula) {
            if ((f.valores || {}).datos === paraElAula) continue
            Studio.rotulador.setValor(f.id, "datos", paraElAula)
            Studio.rotulador.disparar(f.id, false)
        }
    }
    property string antesDelAula: ""
    /// Pone la pregunta en la imagen, o vuelve a lo que se veía.
    function verEnElAula() {
        if (escenaDelAula === "") { Studio.escenas.crearConGrafico(qsTr("Pantalla del aula"), "pantalla-aula"); toast(qsTr("Se agregó la escena «Pantalla del aula». Tocá de nuevo para mostrarla."), "ok"); return }
        if (seVeEnElAula) { Studio.escenas.takeScene(escenas.includes(antesDelAula) ? antesDelAula : escenas[0]); return }
        antesDelAula = Studio.currentScene
        Studio.escenas.takeScene(escenaDelAula)
    }
    Suscripcion { objetivo: Studio.publico; activa: win.enMarcha }

    // --- Las caras de los chicos -------------------------------------------------------------------
    // En OurClass la transmisión nace con las caras tapadas. Una sola vez por clase: después vale lo que se elija.
    readonly property var filaPrincipal: Array.from(Studio.salidas.filasLista || []).find(s => s.porOmision) || null
    readonly property bool taparDeFabrica: !!filaPrincipal && !!filaPrincipal.cuidado && !!oficio && !!clase.privado && clase.privado.carasVistas === false
    onTaparDeFabricaChanged: Qt.callLater(ponerCaras)
    function ponerCaras() {
        if (!taparDeFabrica || Studio.aire.transmitiendo) return
        if ((filaPrincipal.cuidado.modo || "apagado") === "apagado") Studio.salidas.cuidar(filaPrincipal.id, { modo: "tapar" })
        oficio.hacer("caras_vistas", { sinDeshacer: true })
    }
    // Si el video quedó con las caras tapadas se anota mientras se graba: después la salida puede haber cambiado.
    readonly property var cuidado: (filaPrincipal || {}).cuidado || ({})
    readonly property bool grabaTapado: cuidado.modo === "tapar" && cuidado.grabacion === true && (cuidado.quienes || "todos") === "todos"
                                        && Array.from(cuidado.ver || []).length === 0 && Array.from(cuidado.personas || []).length === 0
    readonly property bool grabando: Studio.aire.recording === true
    onGrabandoChanged: if (grabando && oficio) oficio.hacer("video_tapado", { si: grabaTapado, empieza: true, sinDeshacer: true })
    onGrabaTapadoChanged: if (grabando && !grabaTapado && oficio) oficio.hacer("video_tapado", { si: false, sinDeshacer: true })
    readonly property bool conPermiso: (clase.privado || {}).permiso === true
    /// Quien autorizó que salga en vivo ya sabe que se graba.
    readonly property bool seGraba: conPermiso || (clase.privado || {}).permisoGrabar === true

    // Hay menores: el video es para quien tenga el enlace, nunca para cualquiera sin avisar.
    transmision: ({
        plataformas: ["youtube"], privacidad: "unlisted",
        avisoPublico: qsTr("Cualquiera va a poder ver a tus alumnos, y también encontrar el video buscando."),
        titulo: qsTr("Clase de hoy"), espera: qsTr("La clase ya empieza"), conEspera: true, grabar: true, caras: true,
        calla: true, // la placa de espera tampoco deja oír el aula
        falta: conPermiso ? "" : qsTr("Falta confirmar en «Si transmitís» que las familias autorizaron que la clase salga en vivo."),
        faltaGrabar: seGraba ? "" : qsTr("Falta confirmar en «Si transmitís» que las familias saben que la clase se graba.")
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
    /// El PDF, si se está viendo: pasar páginas de uno que no está en la imagen no sirve.
    readonly property var lamina: Studio.pdfEscena ? Array.from(Studio.pdfEscena.fuentes).find(f => f.paginas > 0 && Array.from(f.escenas || []).includes(Studio.currentScene)) || null : null
    /// El botón grande: empezar, pasar la lámina, pasar de tema y, cuando no queda ninguno, terminar.
    function botonGrande() {
        const atras = lamina && lamina.pagina > 1 ? { texto: qsTr("Lámina anterior"), hace: () => Studio.pdfEscena.paso(lamina.nombre, -1) } : null
        if (!enMarcha) return { texto: qsTr("Empezar la clase"), icono: "▶", hace: () => avanzar(), activo: conGuion }
        if (lamina && lamina.pagina < lamina.paginas) return { texto: qsTr("Siguiente lámina"), icono: "→", hace: () => Studio.pdfEscena.paso(lamina.nombre, 1), anterior: atras }
        if (quedanTemas) return { texto: qsTr("Siguiente tema"), icono: "→", hace: () => avanzar(), anterior: atras }
        return { texto: qsTr("Terminar la clase"), icono: "■", anterior: atras, peligro: false, teclas: [], hace: () => terminarClase(),
                 confirmar: qsTr("Se deja de grabar y la página del curso dice que la clase terminó.") }
    }
    trabajo: ({
        izquierda: ["ClaseMando", "Momentos"], centro: ["Programa"], abajo: "Escenas", derecha: ["ClaseEnCasa", "ClasePreguntas"],
        titulos: { ClaseEnCasa: qsTr("En casa"), Momentos: qsTr("Temas"), ClaseMando: qsTr("Preguntale al curso"), ClasePreguntas: qsTr("Preguntas") },
        empezar: qsTr("Empezar la clase"), seguir: qsTr("Siguiente lámina"), principal: botonGrande,
        teclas: ["Space", "Right", "PgDown"], // con un pasador; terminar la clase, no
        pedido: qsTr("Mostrá otro ejemplo con una torta")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Elegí la clase, escribí los temas y qué hay de tarea."),
          piezas: [
            { que: "trabajo:ClaseClases", titulo: qsTr("Tus clases"), ancho: 1 },
            { que: "trabajo:ClaseTemas", titulo: qsTr("Los temas"), ancho: 1 },
            { que: "trabajo:ClaseTareas", titulo: qsTr("La clase y la tarea"), ancho: 1 } ] },
        { titulo: qsTr("Materiales"),
          ayuda: qsTr("Lo que sumes lo ve el curso en la página de la clase. Decí a qué tema va cada cosa; lo que es solo tuyo, dejalo privado."),
          piezas: [ { que: "trabajo:ClaseMateriales", titulo: qsTr("Guías, láminas y lecturas"), ancho: 1 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Hablá y mirá la lista: lo que tiene ✓ ya está. Lo demás dice qué hacer."),
          piezas: [
            { que: "trabajo:ClaseListo", titulo: qsTr("¿Está todo listo?"), ancho: 3 },
            [ { que: "programa", titulo: qsTr("Lo que se ve"), ancho: 2, alto: 3 },
              { que: "trabajo:ClaseCamara", titulo: qsTr("La cámara y el proyector"), ancho: 2, alto: 2 } ],
            { que: "trabajo:Sonido", titulo: qsTr("Sonido"), ancho: 2 } ] },
        { titulo: qsTr("Si transmitís"),
          ayuda: qsTr("Si la clase se graba o sale por YouTube. Confirmá los permisos, mirá cómo se ve afuera y elegí si se tapan las caras de los chicos."),
          piezas: [
            { que: "trabajo:Rostros", titulo: qsTr("Ocultar rostros"), ancho: 2 },
            { que: "trabajo:ClasePermiso", titulo: qsTr("Los permisos"), ancho: 1 } ] },
        { titulo: qsTr("Asistencia"),
          ayuda: qsTr("Los que entran desde su casa con su nombre se marcan solos. A los del aula, con un toque."),
          piezas: [
            { que: "trabajo:ClaseAsistencia", titulo: qsTr("Alumnos"), ancho: 2 },
            { que: "trabajo:ClaseEnCasa", titulo: qsTr("En casa"), ancho: 1 } ] },
        { titulo: qsTr("Terminar"),
          ayuda: qsTr("Terminá la clase y mandá lo que haga falta. Lo demás ya quedó guardado."),
          piezas: [
            { que: "trabajo:ClaseCierre", titulo: qsTr("Para cerrar"), ancho: 1 },
            { que: "trabajo:ClaseTareas", titulo: qsTr("La clase y la tarea"), ancho: 1 } ] }
    ]
}

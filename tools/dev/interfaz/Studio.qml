// El Studio de mentira de tools/dev/ver-interfaz.py: datos de ejemplo y funciones que no hacen nada.
// Lo que no está acá, en la ventana sale vacío. `datos` (--datos archivo.json) pisa cualquier propiedad:
// {"oficio.vista": {…}, "aire.recording": true}.
import QtQuick

QtObject {
    id: studio
    signal notify(string message, string level)
    signal quitRequested()
    signal abrirPanel(string pagina, string panel)
    signal mostrarQr(string texto, string descripcion, string mensaje, string color)
    property bool modoTest: false
    property string currentScene: "General"
    property string streamServer: ""
    property bool streamKeyAvailable: false
    property bool streamKeySaved: false
    property string tema: ""
    function uiValor(clave, otro) { return clave === "equipo.tema" ? tema : otro !== undefined ? otro : "" }
    function uiGuardar(clave, valor) {}
    function copiar(texto) {}
    property var hecho: [] ///< lo que pidió la ventana, para mirarlo desde una prueba
    function anotar(que) { hecho = hecho.concat([que]); return "" }

    property var modulos: ({ prendidos: { asistente: true, publico: true, carruseles: true, asamblea: true, youtube: true, twitch: true, facebook: true, pantallas_red: true, microfonos: true } })
    property QtObject aire: QtObject {
        property bool recording: false
        property bool streaming: false
        property bool transmitiendo: false
        property bool reconnecting: false
        property real grabaDesdeMs: 0
        property real transmiteDesdeMs: 0
        property real enVivoDesdeMs: 0
    }
    property QtObject app: QtObject {
        property bool eventoElegido: false
        property bool modoVivo: false
        property var caidaReciente: ({})
        property var impactoDeCerrar: ({ hay: false, aviso: "" })
        property var reinicio: ({ aviso: "", segundos: 0 })
    }
    property QtObject oficio: QtObject {
        signal cambio()
        signal cambioDatos(string accion)
        property string tipo: ""
        property var vista: ({ privado: {} })
        property bool puedeDeshacer: false
        property string aviso: ""
        /// Una prueba que necesita que la vista cambie como en el programa: (accion, datos) => error o "".
        property var alHacer: null
        function hacer(accion, datos) { const e = studio.anotar("oficio:" + accion + ":" + JSON.stringify(datos || {})); return alHacer ? alHacer(accion, datos || {}) || e : e }
        function deshacer() { return studio.anotar("oficio:deshacer") }
        function guardarArchivo(cual) { studio.anotar("oficio:archivo:" + cual); return "/Eventos/Hoy/" + cual + ".txt" }
        function elegir(tipo) {}
    }
    property QtObject cortador: QtObject {
        property var trabajos: ({})
        property bool ocupado: false
        function cortar(id, archivo, desde, hasta, titulo, carpeta) { return studio.anotar("cortar:" + id) || "" }
        function recordar(partes) { studio.anotar("cortar:recordar:" + partes.length) }
        function carpetaDe(id) { return "/Videos/Para la familia" }
        function cancelar() { studio.anotar("cortar:cancelar") }
    }
    property QtObject control: QtObject {
        signal paginaEmparejada(var r)
        function emparejarPaginaUi(pagina, nombre, mirar) {
            studio.anotar("emparejar:" + pagina)
            paginaEmparejada({ pagina: pagina, url: "https://192.0.2.10/control/" + pagina + "/#p=ejemplo", vence_ms: Date.now() + 300000, huella: "", aviso: "", error: "" })
        }
    }
    property QtObject controlWeb: QtObject {
        property var aparatos: []
        property var solicitudes: []
        property var salidas: []
        function aprobarUi(id, si, perfil) { studio.anotar("celular:" + id + ":" + si) }
        function quitarUi(id) { return true }
    }
    property QtObject emision: QtObject {
        signal pedirConfirmarGrabacion(real horas)
        signal pedirCambioDestino(string actual, string nuevoServer, string nuevoKey)
        property var destinos: []
        property var grabacion: ({ replay: { activa: false, segundos: 15 }, archivo: "" })
        property var remux: ({})
        property var apurosDisco: ({})
        property var disco: ({ horas: 12 })
        function toggleRecording() { studio.anotar("grabar") }
        function startStreaming(s, c) { studio.anotar("transmitir") }
        function stopStreaming() {}
        function iniciarDestinoUi(d) {}
        function borrarDestinoUi(d) {}
    }
    property QtObject escenas: QtObject {
        property var nombres: ["General", "Primer plano", "Láminas", "Placa"]
        function takeScene(n) { studio.anotar("escena:" + n); studio.currentScene = n }
        property string escenaRepeticion: "Repetición"
        function crearConGrafico(n, g) { studio.anotar("escena+grafico:" + n + ":" + g) }
        function repetirUi() { studio.anotar("repetir") }
        function repetirAlAireUi() { studio.anotar("repetir"); studio.currentScene = "Repetición" }
    }
    property QtObject evento: QtObject {
        property QtObject guionVm: QtObject {
            property string abierto: ""
            property var guion: ({ bloques: [] })
        }
        property QtObject corridaVm: QtObject {
            property string estado: "parado"
            property var actual: ({ bloque: -1 })
            property var siguiente: ({ texto: "" })
            function go() { studio.anotar("go") }
        }
        property QtObject padronVm: QtObject {
            property var padron: [{ id: "a1", nombre: "Rubén Ojeda", datos: { organizacion: "Vecinos de Alem" } }, { id: "a2", nombre: "Marina Funes", datos: ({}) }]
            property var resumenPadron: ({ total: 0, presentes: 0, enSala: 0, remotos: 0 })
        }
        property QtObject webVm: QtObject {
            property var web: ({ hay: false })
            function generarWeb(si) { studio.anotar("web:generar"); return ({}) }
            function setWebSitio(c) { studio.anotar("web:sitio:" + JSON.stringify(c)) }
            function setAvisoWeb(t) { studio.anotar("web:aviso:" + t) }
            signal webExportada(var r)
            signal imagenWebLista(var imagen)
            function exportarWeb(destino) { webExportada({ carpeta: "/Páginas/ejemplo", error: "", reservado: true, sinVideo: true, bytes: 1, grandes: ["Láminas"] }) }
            function subirImagenWeb(archivo, nombre, lado) { imagenWebLista({ nombre: nombre, archivo: nombre + "-prueba.png", error: "" }) }
        }
    }
    property QtObject publico: QtObject {
        property var preguntas: [
            { id: "p1", texto: "¿Se puede ver después la grabación?", nombre: "Marta", votos: 5, estado: "nueva" },
            { id: "p2", texto: "¿Dónde bajo el material?", nombre: "", votos: 2, estado: "nueva" }]
        property var votacion: ({ hubo: false, abierta: false })
        property var recuento: ({})
        property var enlace: ({ ok: true, url: "https://evento.ejemplo.ar/publico/#k=demo" })
        function pedirEnlace(remoto) {}
        function abrirVotacion(pregunta, opciones, modo, secreta, enVivo, regla) { studio.anotar("abrirVotacion") }
        function usar(v, si, que) {}
        function moderar(accion, id) { studio.anotar("moderar:" + accion + ":" + id) }
        function cerrarVotacion() { studio.anotar("cerrarVotacion") }
    }
    property QtObject rotulador: QtObject {
        signal cambio()
        property var fuentes: [{ id: 1, grafico: "tablero-votacion", fuente: "Votación", escena: "Placa", escenaAlAire: false, titulo: "Tablero de la votación", campos: [], valores: {}, acciones: [] }]
        function setValor(f, c, v) { studio.anotar("valor:" + c + "=" + v) }
        function disparar(f, r) { studio.anotar("disparar:" + f); return "" }
        function ocultar(f) { studio.anotar("ocultar:" + f); return "" }
    }
    property QtObject plugins: QtObject {
        signal cambio()
        signal valoresCambio(string id)
        signal respuesta(string id, string control, string texto, bool ok)
        property var lista: []
        property var valores: ({})
        property var respuestas: ({}) ///< «id/control»: los valores con los que contesta
        function copiarEjemplo(ejemplo, id) { lista = lista.concat([{ id: id, estado: "apagado" }]); cambio(); return true }
        function prender(id, si) { lista = lista.map(x => x.id === id ? Object.assign({}, x, { estado: si ? "corriendo" : "apagado" }) : x); cambio() }
        function controlUi(id, control, args) {
            studio.anotar("plugin:" + id + ":" + control + ":" + args)
            const v = respuestas[id + "/" + control]
            if (!v) return
            valores = Object.assign({}, valores, { [id]: v })
            valoresCambio(id)
        }
    }
    property QtObject carruseles: QtObject {
        property var laminas: []
        property int posicion: 0
        property string enEscena: ""
        property string actual: ""
        property var carruseles: []
        signal enEscenaCambio()
        function existe(n) { return carruseles.some(c => c.nombre === n) }
        function crear(n) { studio.anotar("carrusel:" + n); return true }
        function agregar(a) { studio.anotar("cartel:" + a); return true }
        function fuenteDe(n) { return "" }
        function aplicarAEscena(n, e) { studio.anotar("carrusel:" + n + ":" + e); return true }
        function mostrar(n, i) { studio.anotar("cartel:" + n + ":" + i) }
        function quitar(i) { return true }
        function ir(i) { studio.anotar("lamina:" + i); posicion = i; return true }
    }
    property QtObject documentos: QtObject {
        signal cambio()
        property var lista: []
        function usar(v, si, que) {}
        function agregarUi(archivos) { studio.anotar("documento:" + archivos) }
        function editarUi(id, datos) { studio.anotar("documento:" + id + ":" + JSON.stringify(datos)) }
        function abrirUi(id) { studio.anotar("documento:abrir:" + id) }
        function quitarUi(id) { studio.anotar("documento:quitar:" + id) }
    }
    property QtObject pdfEscena: QtObject {
        property var fuentes: []
        property var documentos: []
        function paso(f, d) { studio.anotar("pdf:" + d) }
        function elegir(f, documento, pagina) { studio.anotar("pdf:" + documento + ":" + pagina) }
    }
    property QtObject agent: QtObject {
        signal mostrarseAlReanudar()
        signal pideVerse()
        property bool porElegir: false
        function encargar(t) { studio.anotar("asistente:" + t) }
        function send(t) {}
    }
    property QtObject informes: QtObject {
        signal cambio()
        property var plantillas: [{ id: "acta", nombre: "Acta de la sesión" }, { id: "votaciones", nombre: "Votaciones" }]
        property var vistas: ({ acta: "# Acta de la sesión\n\n**Presentes:** 9 de 11. Quórum: 6.\n\n## 2. Presupuesto de obras del segundo semestre\n\nAprobado: 6 a favor, 2 en contra, 1 abstención.",
                                votaciones: "# Votaciones" })
        property var campos: [{ campo: "{{cuerpo}}", que: "El nombre del cuerpo" }]
        function pedirVista(id) {}
        function textoUi(id) { return vistas[id] }
        function generarUi(id) { return { archivo: "/Eventos/Hoy/informes/acta.pdf" } }
    }
    property var configuraciones: ({ lista: [{ nombre: "Ejemplo de hoy", carpeta: "a", activa: true }, { nombre: "El de la semana pasada", carpeta: "b", activa: false }],
        plantillas: ["sesion-deliberativa", "comision", "audiencia-publica", "acto"].map(e => ({ escenario: e, nombre: e, descripcion: "", carpeta: e })), papelera: [], copia: {} })
    property var salidas: ({ claveProgramaActiva: "", placa: { placa: "", ftb: false }, textosPlaca: [], placaDelOficioUi: (si, texto) => studio.anotar("placa:" + si + ":" + (texto || "")), filasLista: [{ id: "principal", porOmision: true, cuidado: {} }],
                             cuidar: (id, c) => studio.anotar("caras:" + JSON.stringify(c)), ftbUi: (si, ms, audio) => studio.anotar("ftb:" + si) })
    property var inputs: ({ videoInputs: [] })
    property var cuentas: ({ vivos: { porSalida: {}, revisarUi: () => {} } })
    property QtObject linea: QtObject {
        property var escaleta: []
        function usar(v, si, que) {}
    }
    property var alarmas: ({ activas: [], hayCritica: false, criticasSilenciadas: false,
                             quietoAProposito: (porque, si) => studio.anotar("alarmas:quieto:" + porque + ":" + si) })
    property string room: "sala"
    property bool gatewayAlive: true
    property QtObject conference: QtObject {
        // Listas de verdad, como las del programa: con count y un rol por dato.
        property var guests: ListModel {}
        property var inside: ListModel {} ///< {uid, name, hand, connected, speaker, cam}: se llena con --ejecutar
        function request(uid, que) { studio.anotar("pedir:" + uid + ":" + que) }
        function speakerOnAir(uid, si) { studio.anotar("palabra:" + uid + ":" + si) }
        function kick(uid) { studio.anotar("sacar:" + uid) }
        property var waiting: ListModel {
            ListElement { uid: "w1"; name: "Lucía"; connected: true }
        }
        property var shares: ListModel {}
        property int maxGuests: 8
        property int slotsFree: 7
        property string room: "sala"
        property var lugares: ListModel {
            ListElement { nombre: "Andrés"; pid: "p1"; info: ""; sinRetorno: false; semaforo: "ok" }
        }
        property bool online: true
        property string guestUrl: "https://sala.ejemplo/abc"
        signal salaChanged()
        signal qrReady(string target, string url, var modules, string message)
        function requestQr(donde, conPin) { qrReady(donde, guestUrl + "#room=sala" + (conPin ? "&pin=1234" : ""), [], "") }
        function usar(v, si, que) {}
    }
    property QtObject enlaces: QtObject {
        property var servicios: [{ id: "web", remoto: "https://ejemplo.a.pinggy.link/#k=abc123", local: "http://192.168.0.10:8080/evento/" }]
        property bool hayTunel: true
        property bool provisorio: false
        property string avisoTunel: ""
        function activar(id, si) { studio.anotar("enlaces:" + id); return "" }
    }
    property var sinSenal: []
    property ListModel mixer: ListModel { ///< {name, muted, peakDb, volumeDb}
        function setMuted(n, si) { studio.anotar("callar:" + n + ":" + si) }
        function setVolumeDb(n, db) { studio.anotar("volumen:" + n + ":" + db) }
    }
    property ListModel properties: ListModel {
        property string sourceName: ""
        function setValue(campo, valor) { studio.anotar("propiedad:" + campo + "=" + valor) }
    }
    property real programPeakL: -60
    property real programPeakR: -60
    property QtObject niveles: QtObject { function usar(v, si, que) {} }
    property var direcciones: ({ porId: ({}) })
    property var historico: ({ enCurso: "hoy", abrirCarpeta: (c, s) => studio.anotar("carpeta:" + s) })
    property var messages: ({ count: 0 })
    property var riel: ({ paginaPorId: ({}), idPorPagina: ({}), tituloPorPagina: ({}), paginasApagadas: [] })
    property var catalogo: ({ porId: ({}), item: (id) => ({ itemId: id }) })
    property var descargas: ({ activas: 0, lista: [] })
    property var modelos: ({ descargando: false, catalogo: [] })
    property var acciones: ({ atajos: [] })
    // Un cuerpo de once en plena sesión. `asamblea.sesion.situacion`, `.votos` (id: voto), `.metodo` y
    // `asamblea.sesion.votando` cambian lo que se ve.
    property QtObject asamblea: QtObject {
        property bool decisionesPublicadas: false
        function publicarDecisionesUi(si) { decisionesPublicadas = si; return true }
        property QtObject recinto: QtObject {
            property bool hayEsperando: true
            // Como la del programa: una lista con un dato `datos` por banca.
            property ListModel bancas: ListModel { dynamicRoles: true }
            onListaChanged: { bancas.clear(); lista.forEach(l => bancas.append({ datos: l })) }
            Component.onCompleted: listaChanged()
            readonly property var lista: studio.cuerpo.recinto.bancas.map(l => Object.assign({}, l, studio.asamblea.sesion.estado.integrantes.find(x => x.banca === l.banca)))
            readonly property var porLugar: lista.reduce((o, l) => { o[l.fila + "," + l.columna] = l; return o }, {})
        }
        property QtObject sesion: QtObject {
            property string situacion: "abierta"
            property bool votando: false
            property bool ensayo: false
            property bool destapada: false
            property bool faltaMotivo: false
            property string tapada: ""
            property string metodo: "nominal"
            property var ausentes: ["m8", "m11"]
            property var votos: ({ m1: "afirmativo", m2: "afirmativo", m3: "negativo", m4: "afirmativo", m5: "abstencion", m6: "negativo", m7: "afirmativo" })
            readonly property var estado: {
                const todos = Array.from(studio.cuerpo.integrantes).map(x => Object.assign({}, x, { presente: !ausentes.includes(x.id), voto: votando ? votos[x.id] || "" : "" }))
                const sala = todos.filter(x => x.presente), cuantos = v => sala.filter(x => x.voto === v).length, faltan = sala.filter(x => !x.voto).map(x => x.nombre)
                return { estado: situacion, ensayo: ensayo, destapada: destapada, falta_motivo: faltaMotivo, tapada: tapada, abrio_ms: situacion === "sin_abrir" ? 0 : Date.now() - 4000000, vuelve_ms: situacion === "intermedio" ? Date.now() + 900000 : 0,
                         integrantes: todos, presentes: sala.length,
                         votacion: !votando ? null : { asunto: (studio.ordenDelDia.actual || {}).titulo || "", punto: 3, metodo: metodo, afirmativos: cuantos("afirmativo"), negativos: cuantos("negativo"),
                             abstenciones: cuantos("abstencion"), no_participan: 0, mayoria: "absoluta_miembros", necesarios: 6, alcanza: cuantos("afirmativo") >= 6, hay_quorum: sala.length >= 6, presentes: sala.length, faltan: faltan, listo: faltan.length === 0, empate: faltan.length === 0 && cuantos("afirmativo") === cuantos("negativo"),
                             motivo: faltan.length ? "Faltan " + faltan.length + " votos." : "" } }
            }
            function votarUi(id, voto) { votos = Object.assign({}, votos, { [id]: voto }); return true }
            function presenteUi(id, si) { ausentes = si ? ausentes.filter(x => x !== id) : ausentes.concat([id]); return true }
            function votacionAbrirUi(v) { votando = true; return true }
            function votacionAnularUi(motivo) { votando = false; return true }
            function contarUi(c) { return true }
            function proclamarUi(desempate, sinQuorum) { votando = false; return true }
            function abrirUi(motivo) { situacion = "abierta"; return true }
            function intermedioUi(minutos) { situacion = "intermedio"; return true }
            function reservarUi(motivo) { situacion = "reservada"; faltaMotivo = !motivo; return true }
            function motivoReservaUi(motivo) { faltaMotivo = false; return true }
            function reabrirUi() { situacion = "abierta"; return true }
            function destaparUi() { tapada = ""; return true }
            function ponerEnsayoUi(si) { ensayo = si; return true }
            function notaUi(nota) { studio.anotar("nota:" + nota.texto); return true }
            function nuevaUi(conPendientes) { situacion = "sin_abrir"; ensayo = false; return true }
            function reanudarUi() { situacion = "abierta"; return true }
            function levantarUi() { situacion = "levantada"; return true }
        }
    }
    property QtObject cuerpo: QtObject {
        signal fotoLista(string id, bool bien, string mensaje)
        property string nombre: "Concejo Deliberante"
        property bool ejemplo: false
        function vaciar() { integrantes = []; ejemplo = false }
        // Una forma estándar acomoda a todos; una posición mueve a una sola.
        function editarRecinto(c) {
            const b = recinto.bancas
            const en = { hemiciclo: i => [-Math.cos(Math.PI * (i % 6 + 0.5) / 6) * (2.6 + 1.45 * Math.floor(i / 6)), -Math.sin(Math.PI * (i % 6 + 0.5) / 6) * (2.6 + 1.45 * Math.floor(i / 6))],
                         enfrentadas: i => [(i % 2 ? 1 : -1) * (1.6 + 1.45 * (Math.floor(i / 2) % 2)), -1.4 - 1.2 * Math.floor(i / 4)] }[c.forma]
            if (c.forma) recinto = Object.assign({}, recinto, { forma: c.forma, distribucion: "hemiciclo", bancas: b.map((l, i) => { const p = (en || (i => [(i % 4 - 1.5) * 1.45, -1.4 - 1.2 * Math.floor(i / 4)]))(i); return Object.assign({}, l, { x: p[0], y: p[1], px: p[0], py: p[1] }) }) })
            else if (c.posicion) recinto = Object.assign({}, recinto, { forma: "a_mano", bancas: b.map(l => l.banca === c.posicion.banca ? Object.assign({}, l, { x: c.posicion.x, y: c.posicion.y, px: c.posicion.x, py: c.posicion.y }) : l) })
            return ""
        }
        property int fotosPendientes: 0
        property var integrantes: ["Rosa Medina", "Julián Ferreyra", "Silvina Gauna", "Pablo Ríos", "Nora Ibáñez", "Tomás Quiroga", "Elena Suárez", "Darío Luna", "Marta Olivera", "Hugo Paz", "Ana Escobar"]
            .map((n, i) => ({ id: "m" + (i + 1), nombre: n, bloque: ["Vecinal", "Unión", "Frente"][i % 3], color: ["#2f7fbf", "#c2782e", "#3c8f5a"][i % 3], banca: String(i + 1), cargo: i ? "" : "Presidenta", titular: true, foto: "" }))
        property var recinto: ({ filas: 2, columnas: 6, distribucion: "hemiciclo", forma: "hemiciclo", bancas: integrantes.map((x, i) => {
            const r = 2.6 + 1.45 * Math.floor(i / 6), a = Math.PI * (i % 6 + 0.5) / 6, p = [-Math.cos(a) * r, -Math.sin(a) * r]
            return { banca: x.banca, fila: Math.floor(i / 6), columna: i % 6, integrante: x, x: p[0], y: p[1], px: p[0], py: p[1] } }) })
    }
    property QtObject quorum: QtObject {
        property var oficiales: [{ id: 1, asunto: "Presupuesto de obras del segundo semestre", afirmativos: 6, negativos: 2, abstenciones: 1, aprobado: true }]
        readonly property var estado: ({ configurado: true, presentes: studio.asamblea.sesion.estado.presentes, necesarios: 6, miembros: 11, hay_quorum: studio.asamblea.sesion.estado.presentes >= 6, mayoria: "simple", minimo: "mitad_mas_uno" })
        function setReglaUi(regla) { return true }
        function anularUi(id, motivo) { return true }
    }
    property QtObject ordenDelDia: QtObject {
        property var puntos: [
            { n: 1, titulo: "Lectura y aprobación del acta anterior", inicio_ms: 1, expediente: "", estado: "tratado", resultado: "" },
            { n: 2, titulo: "Presupuesto de obras del segundo semestre", inicio_ms: 1, expediente: "118/26", estado: "votado", resultado: "Aprobado: 6 a favor, 2 en contra, 1 abstención" },
            { n: 3, titulo: "Bicisenda en la avenida San Martín, entre Belgrano y la costanera", inicio_ms: 1, expediente: "123/26", estado: "en_tratamiento", resultado: "", mayoria: "absoluta_miembros" },
            { n: 4, titulo: "Emergencia hídrica en los barrios del oeste", expediente: "131/26", estado: "pendiente", resultado: "" },
            { n: 5, titulo: "Convenio con la universidad", expediente: "97/26", estado: "pendiente", resultado: "" }]
        property var actual: puntos[2]
        function puntoUi(n, estado, resultado) { return true }
        function siguienteUi() { return true }
        function editarUi(n, datos) { return true }
        function revelarUi(n) { studio.anotar("revelar:" + n); return true }
    }
    property QtObject bancas: QtObject {
        property var estado: ({ al_aire: { nombre: "Julián Ferreyra" }, asignado_fabrica_s: 180, cola: [{ id: "m3", nombre: "Silvina Gauna", banca: "3" }, { id: "persona:rosa medina", nombre: "Rosa Medina", cargo: "Club Vecinal", banca: "" }] })
        property var reloj: ({ texto: "2:14", estado: "bien" })
        function terminar() {}
        function siguiente(cual) {}
        function alAire(clave, modo) { studio.anotar("palabra:da:" + clave + ":" + modo) }
        function subir(clave) { studio.anotar("palabra:sube:" + clave) }
        function agregar(clave) { studio.anotar("palabra:" + clave) }
        function agregarPersona(nombre, cargo) { studio.anotar("palabra:" + nombre + ":" + cargo); return true }
        function quitar(clave) { studio.anotar("palabra:quitar:" + clave) }
        function setAsignado(s) { studio.anotar("palabra:turno:" + s); estado = Object.assign({}, estado, { asignado_fabrica_s: s }) }
        function sumarTiempo(s) { studio.anotar("palabra:sumar:" + s) }
    }
    property QtObject sesionRemota: QtObject {
        property var participantes: [{ id: "x", nombre: "Ana Escobar", estado: "esperando" }]
        property int conectados: 1
        property int presentes: 0
        function habilitarUi(id, si) { return true }
    }
    property var pantallas: ({ pantallas: [], pedirSuperficies: () => {} })
    property QtObject pantallasConectadas: QtObject {
        property var activos: []
        property ListModel presentes: ListModel {
            ListElement { monitorId: "a"; nombre: "Pantalla de la notebook"; titulo: ""; principal: true }
            ListElement { monitorId: "b"; nombre: "EPSON Proyector"; titulo: "Para la sala"; principal: false }
        }
        function asignar(id, cosas, completa) { studio.anotar("monitor:" + id + ":" + cosas); return true }
        function quitar(id) { studio.anotar("monitor:" + id + ":") }
        function monitor(id) { return { cosas: [] } }
    }
    property var ventanas: []
    /// Los micrófonos de mesa, sin equipo. Para verlos conectados: --datos '{"microfonos.estado": {…}, "microfonos.enUso": true}'.
    property QtObject microfonos: QtObject {
        property bool enUso: false
        property var estado: ({ equipo: { estado: "sin_equipo", ejemplo: false, escucha: true, como: "cable", donde: "", motivo: "" }, bancas: false, asientos: [], sueltos: [], personas: [],
            camaras: [], hace: { modo: "mano", rotulo: true, camara: true }, propuesta: null, abiertos: [], freno: "", prueba: false, ultimo: null, esperando: null, siempre: null, buscando: false, puertos: [] })
        function conectarUi(c) { studio.anotar("microfonos:conectar:" + JSON.stringify(c)); return true }
        function desconectarUi() { studio.anotar("microfonos:desconectar"); return true }
        function manejarUi(si) { studio.anotar("microfonos:manejar:" + si); return true }
        function asignarUi(a) { studio.anotar("microfonos:asignar:" + JSON.stringify(a)); return true }
        function esperarUi(a) { studio.anotar("microfonos:esperar:" + JSON.stringify(a)); return true }
        function elegirUi(unidad) { studio.anotar("microfonos:elegir:" + unidad); return true }
        function camaraUi(banca, camara, posicion) { studio.anotar("microfonos:camara:" + [banca, camara, posicion].join(":")); return true }
        function ajustarUi(c) { studio.anotar("microfonos:configurar:" + JSON.stringify(c)); return true }
        function probarUi(si) { studio.anotar("microfonos:probar:" + si); return true }
        function apretarUi(unidad) { studio.anotar("microfonos:apretar:" + unidad); return true }
        function darPalabraUi(banca) { studio.anotar("microfonos:palabra:" + banca); return true }
        function descartarUi() { studio.anotar("microfonos:descartar") }
        function terminarUi() { studio.anotar("microfonos:terminar") }
        function buscarCablesUi() { studio.anotar("microfonos:buscar") }
    }
    property QtObject escritorio: QtObject {
        signal identificarPedido(var ids)
        property var distribuciones: ({ lienzos: [] })
    }
}

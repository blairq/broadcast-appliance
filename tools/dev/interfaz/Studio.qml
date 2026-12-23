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

    property var modulos: ({ prendidos: { asistente: true, publico: true, carruseles: true, asamblea: true, youtube: true, twitch: true, facebook: true, pantallas_red: true } })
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
        property string tipo: ""
        property var vista: ({ privado: {} })
        property bool puedeDeshacer: false
        property string aviso: ""
        function hacer(accion, datos) { return studio.anotar("oficio:" + accion + ":" + JSON.stringify(datos || {})) }
        function deshacer() { return studio.anotar("oficio:deshacer") }
        function guardarArchivo(cual) { studio.anotar("oficio:archivo:" + cual); return "/Eventos/Hoy/" + cual + ".txt" }
        function elegir(tipo) {}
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
        property var grabacion: ({ replay: { activa: true, segundos: 15 } })
        property var apurosDisco: ({})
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
            property var siguiente: ({ texto: "" })
            function go() { studio.anotar("go") }
        }
        property QtObject padronVm: QtObject {
            property var padron: []
            property var resumenPadron: ({ total: 0, presentes: 0, enSala: 0, remotos: 0 })
        }
        property QtObject webVm: QtObject {
            signal imagenWebLista(var imagen)
            function subirImagenWeb(archivo, nombre) { studio.anotar("imagen:" + nombre); imagenWebLista({ nombre: nombre, archivo: nombre + "-1.png", error: "" }) }
            property var web: ({ hay: false })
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
        function usar(v, si, que) {}
        function moderar(accion, id) { studio.anotar("moderar:" + accion + ":" + id) }
        function cerrarVotacion() { studio.anotar("cerrarVotacion") }
    }
    property QtObject rotulador: QtObject {
        signal cambio()
        property var fuentes: []
        function setValor(f, c, v) { studio.anotar("valor:" + c + "=" + v) }
        function disparar(f, r) { studio.anotar("disparar:" + f); return "" }
        function ocultar(f) { studio.anotar("ocultar:" + f); return "" }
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
    property QtObject pdfEscena: QtObject {
        property var fuentes: []
        property var documentos: []
        function paso(f, d) { studio.anotar("pdf:" + d) }
    }
    property QtObject agent: QtObject {
        signal mostrarseAlReanudar()
        signal pideVerse()
        property bool porElegir: false
        function encargar(t) { studio.anotar("asistente:" + t) }
        function send(t) {}
    }
    property var configuraciones: ({ lista: [{ nombre: "Ejemplo de hoy", carpeta: "a", activa: true }, { nombre: "El de la semana pasada", carpeta: "b", activa: false }],
        plantillas: [], papelera: [], copia: {} })
    property var salidas: ({ claveProgramaActiva: "", placa: { placa: "" }, textosPlaca: [] })
    property var cuentas: ({ vivos: { porSalida: {}, revisarUi: () => {} } })
    property QtObject linea: QtObject {
        property var escaleta: []
        function usar(v, si, que) {}
    }
    property var alarmas: ({ activas: [], hayCritica: false, criticasSilenciadas: false })
    property string room: "sala"
    property bool gatewayAlive: true
    property QtObject conference: QtObject {
        // Listas de verdad, como las del programa: con count y un rol por dato.
        property var guests: ListModel {}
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
        function usar(v, si, que) {}
    }
    property QtObject enlaces: QtObject {
        property var servicios: [{ id: "web", remoto: "https://ejemplo.a.pinggy.link/#k=abc123", local: "http://192.168.0.10:8080/evento/" }]
        property bool hayTunel: true
        function activar(id, si) { studio.anotar("enlaces:" + id); return "" }
    }
    property var messages: ({ count: 0 })
    property var riel: ({ paginaPorId: ({}), idPorPagina: ({}), tituloPorPagina: ({}), paginasApagadas: [] })
    property var catalogo: ({ porId: ({}) })
    property var descargas: ({ activas: 0, lista: [] })
    property var modelos: ({ descargando: false })
    property var acciones: ({ atajos: [] })
    property var pantallas: ({ pantallas: [], pedirSuperficies: () => {} })
    property var pantallasConectadas: ({ activos: [] })
    property var quorum: ({ estado: {} })
    property var ventanas: []
    property QtObject escritorio: QtObject {
        signal identificarPedido(var ids)
        property var distribuciones: ({ lienzos: [] })
    }
}

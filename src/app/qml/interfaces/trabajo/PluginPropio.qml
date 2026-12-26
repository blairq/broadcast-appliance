// Un plugin que trae el programa, manejado desde una pantalla de trabajo: no corre hasta que se lo usa. El primer
// pedido lo copia al proyecto y lo prende para este evento (al abrir el programa de nuevo está apagado); lo que se
// pidió sale cuando termina de arrancar. En vivo, el programa solo deja arrancar lo aprobado: acá se pregunta en el
// momento, sin mandar a nadie a otra página.
import QtQuick
import QtQuick.Controls
import BA

Item {
    id: raiz
    required property string plugin
    /// Cómo se llama para quien lo usa («El pizarrón»): con eso se pregunta en vivo.
    property string nombre: ""
    /// false: lo que hace es pesado y en vivo ni se ofrece.
    property bool enVivo: true
    readonly property bool sinModulo: Studio.modulos.prendidos.plugins === false || !Studio.plugins
    readonly property var vm: sinModulo ? null : Studio.plugins
    readonly property var ficha: vm ? Array.from(vm.lista).find(p => p.id === plugin) || null : null
    readonly property bool disponible: !!ficha || (!!vm && Array.from(vm.ejemplos).some(e => e.ejemplo === plugin))
    readonly property bool corriendo: !!ficha && ficha.estado === "corriendo"
    readonly property var valores: vm && vm.valores[plugin] ? vm.valores[plugin] : ({})
    readonly property bool ocupado: cola.length > 0 || espera !== ""
    /// Por qué no se puede usar, o "": para mostrarlo ahí mismo.
    readonly property string problema: sinModulo ? qsTr("En esta computadora los agregados están apagados: se prenden en «Configuración», «Módulos».")
                                     : !disponible ? qsTr("Esta instalación no lo trae: actualizá el programa.")
                                     : ficha && ficha.estado === "bloqueado" ? qsTr("Está sin prender porque se está en vivo.")
                                     : ficha && ficha.estado === "caido" ? qsTr("No arrancó. %1").arg(ficha.error || "") : ""
    property var cola: []
    property string espera: ""
    property bool preguntando: false
    signal contesto(string control, string texto, bool ok)
    visible: false

    /// false si no se pudo ni empezar (`problema` dice por qué).
    function pedir(control, datos) {
        if (!disponible || ocupado) return false
        if (!ficha && !vm.copiarEjemplo(plugin, plugin)) return false
        cola = [{ control: control, datos: datos || {} }]
        if (corriendo) mandar()
        else vm.prenderPorHoy(plugin)
        return true
    }
    /// Para lo que se hace una vez y no queda en pantalla: no deja el proceso andando.
    function apagar() { if (corriendo) vm.prender(plugin, false) }
    function mandar() {
        if (cola.length === 0) return
        const p = cola[0]
        espera = p.control
        cola = []
        vm.controlUi(plugin, p.control, JSON.stringify(p.datos))
    }
    function preguntar() {
        const v = ApplicationWindow.window
        if (preguntando || cola.length === 0) return
        if (!enVivo || !v || !v.confirm) { cola = []; return }
        preguntando = true
        v.confirm({ title: qsTr("¿Prenderlo en vivo?"),
                    text: qsTr("%1 todavía no se usó en una transmisión. Corre aparte: si falla, lo que está saliendo sigue igual.").arg(nombre !== "" ? nombre : plugin),
                    accept: qsTr("Prenderlo"), reject: qsTr("Ahora no"),
                    action: () => { preguntando = false; vm.aprobarUi(plugin); vm.prenderPorHoy(plugin) },
                    cancelar: () => { preguntando = false; cola = [] } })
    }
    onFichaChanged: {
        if (!ficha) return
        if (ficha.estado === "corriendo") mandar() // `corriendo` se entera después
        else if (ficha.estado === "bloqueado") { espera = ""; if (cola.length > 0) Qt.callLater(preguntar) }
        else if (ficha.estado === "caido") { cola = []; espera = "" }
    }
    Connections {
        target: raiz.vm
        ignoreUnknownSignals: true
        function onRespuesta(id, control, texto, ok) {
            if (id !== raiz.plugin || control !== raiz.espera) return
            raiz.espera = ""
            raiz.contesto(control, texto, ok)
        }
    }
}

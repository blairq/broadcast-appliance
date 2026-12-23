// Un plugin que trae la versión (versiones/<id>/plugins/): no corre hasta que se lo usa. El primer
// pedido lo copia al proyecto y lo prende; lo que se pidió sale cuando termina de arrancar.
import QtQuick
import BA

Item {
    id: raiz
    required property string plugin
    readonly property var vm: Studio.modulos.prendidos.plugins ? Studio.plugins : null
    readonly property var ficha: vm ? Array.from(vm.lista).find(p => p.id === plugin) || null : null
    readonly property bool disponible: !!ficha || (!!vm && Array.from(vm.ejemplos).some(e => e.ejemplo === plugin))
    readonly property bool corriendo: !!ficha && ficha.estado === "corriendo"
    readonly property var valores: vm && vm.valores[plugin] ? vm.valores[plugin] : ({})
    readonly property bool ocupado: cola.length > 0 || espera !== ""
    property var cola: []
    property string espera: ""
    signal contesto(string control, string texto, bool ok)
    visible: false

    /// false si no se pudo ni empezar.
    function pedir(control, datos) {
        if (!disponible || ocupado) return false
        if (!ficha && !vm.copiarEjemplo(plugin, plugin)) return false
        cola = [{ control: control, datos: datos }]
        if (corriendo) mandar()
        else vm.prender(plugin, true)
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
    onFichaChanged: {
        if (ficha && ficha.estado === "corriendo") mandar() // `corriendo` se entera después
        else if (ficha && (ficha.estado === "caido" || ficha.estado === "bloqueado")) { cola = []; espera = "" } // el programa ya avisó por qué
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

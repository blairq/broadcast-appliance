// Un plugin que trae el programa, manejado desde una pantalla de trabajo: se instala solo la primera vez que
// se prende, y mientras no se usa no corre nada.
import QtQuick
import BA

QtObject {
    id: raiz
    required property string plugin
    readonly property var ficha: Array.from(Studio.plugins.lista || []).find(p => p.id === plugin) || null
    readonly property bool andando: !!ficha && ficha.estado === "corriendo"
    readonly property bool prendido: !!ficha && ficha.estado !== "apagado"
    readonly property string error: ficha && ficha.error ? ficha.error : ""
    /// Lo que muestra en su panel.
    readonly property var dice: (Studio.plugins.valores || {})[plugin] || ({})
    function prender(si) {
        if (si && !ficha && !Studio.plugins.copiarEjemplo(plugin, plugin)) return
        Studio.plugins.prender(plugin, si)
    }
    function pedir(control, args) { Studio.plugins.controlUi(plugin, control, JSON.stringify(args || {})) }
}

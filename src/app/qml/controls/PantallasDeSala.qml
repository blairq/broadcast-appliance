// Los monitores y proyectores que muestran la letra, el orden de hoy o la hoja del coro, y con qué
// escena. Sin nada que se vea: lo usan PanelPantallaSala, PanelListaDelDia y trabajo/Proyector.
import QtQuick
import QtQml.Models
import BA

Item {
    id: pd
    visible: false
    readonly property var graficos: ["letra-sala", "orden-celebracion", "letra-coro"]
    /// {grafico: nombre de la escena que lo lleva}
    property var escenas: ({})
    /// Los monitores donde no se trabaja: [{id, nombre, titulo, grafico}], con lo que muestra cada uno.
    property var monitores: []
    /// Los que ve la gente: ahí se cambia entre la letra y el orden.
    readonly property var deLaGente: monitores.filter(m => m.grafico === "letra-sala" || m.grafico === "orden-celebracion")
    /// Lo que se eligió para cada monitor vale para todas las celebraciones de esta computadora.
    readonly property string clave: "equipo.iglesias.monitores"

    function buscar() {
        const e = {}
        for (const f of Array.from(Studio.rotulador.fuentes || []))
            if (graficos.includes(f.grafico) && !e[f.grafico]) e[f.grafico] = f.escena
        escenas = e
    }
    function mirar() {
        const l = []
        for (let i = 0; i < filas.count; ++i) {
            const m = filas.objectAt(i)
            // La principal es donde se trabaja: taparla dejaría a la persona sin los botones.
            if (m && !m.principal) l.push({ id: m.monitorId, nombre: m.nombre, titulo: m.titulo,
                                            grafico: graficos.find(g => !!escenas[g] && escenas[g] === m.titulo) || "" })
        }
        monitores = l
    }
    function guardados() {
        try { return JSON.parse(String(Studio.uiValor(clave, "{}"))) || {} } catch (e) { return {} }
    }
    function mostrarEn(monitor, grafico) {
        const cosa = Studio.catalogo.item("escena:" + escenas[grafico])
        Studio.pantallasConectadas.asignar(monitor, [cosa.itemId || "escena:" + escenas[grafico]], true)
        Studio.uiGuardar(clave, JSON.stringify(Object.assign(guardados(), { [monitor]: grafico })))
    }
    function sacarDe(monitor) {
        Studio.pantallasConectadas.quitar(monitor)
        const g = guardados()
        delete g[monitor]
        Studio.uiGuardar(clave, JSON.stringify(g))
    }
    /// Cambia lo que ve la gente en todos sus monitores.
    function mostrarALaGente(grafico) {
        if (escenas[grafico]) for (const m of deLaGente) if (m.grafico !== grafico) mostrarEn(m.id, grafico)
    }
    /// Una celebración nueva, con el mismo proyector: el que no muestra nada toma lo de siempre. Una
    /// vez por monitor, para no volver a poner lo que la persona sacó.
    property var repuestos: ({})
    function reponer() {
        const g = guardados()
        for (const m of monitores) {
            if (repuestos[m.id] || !g[m.id] || !escenas[g[m.id]]) continue
            repuestos[m.id] = true
            if (m.titulo === "") mostrarEn(m.id, g[m.id])
        }
    }
    onEscenasChanged: mirar()
    Instantiator {
        id: filas
        model: Studio.pantallasConectadas.presentes
        delegate: QtObject {
            required property string monitorId
            required property string nombre
            required property string titulo
            required property bool principal
            onTituloChanged: Qt.callLater(pd.mirar)
        }
        onObjectAdded: Qt.callLater(pd.mirar)
        onObjectRemoved: Qt.callLater(pd.mirar)
    }
    Connections { target: Studio.rotulador; function onCambio() { pd.buscar() } }
    Component.onCompleted: buscar()
}

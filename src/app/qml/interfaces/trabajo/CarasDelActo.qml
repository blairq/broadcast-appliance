// Mientras pasa quien no tiene permiso de imagen, y hasta que baja, las caras salen tapadas en lo que se transmite; después
// se destapan solas. Usa «Ocultar rostros» (docs/funciones/OCULTAR-ROSTROS.md), que tapa a todos y no reconoce a nadie.
// Lo que prendió una persona no se toca. Prender el detector en vivo corta la transmisión: por eso queda «listo» antes.
import QtQuick
import BA

QtObject {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property bool pide: (v.opciones || {}).taparCaras === true
    readonly property bool toca: pide && ((!!v.actual && v.actual.seLlama === true && v.actual.cuidar === true) || v.esperando === true)
    readonly property var salidas: Array.from(Studio.salidas.filasLista || []).map(s => ({ id: s.id, modo: (s.cuidado || {}).modo || "apagado", soloChicos: (s.cuidado || {}).quienes === "chicos", vivo: s.transmitiendo === true }))
    /// El modo es uno para todas las salidas: prenderlo o apagarlo en una que no transmite cortaría la que sí.
    readonly property bool enVivo: salidas.some(s => s.vivo)
    /// Salió en vivo sin esto: tapar ahora cortaría la transmisión.
    readonly property bool tarde: pide && salidas.some(s => s.vivo && s.modo === "apagado")
    readonly property bool tapando: salidas.some(s => s.vivo && s.modo === "tapar")
    /// Las que tapó esto, y no una persona: son las únicas que destapa.
    property var mias: []
    readonly property string cambio: JSON.stringify([pide, toca, salidas])
    onCambioChanged: aplicar()
    Component.onCompleted: aplicar()
    function aplicar() {
        // «Solo a los chicos» calcula la edad y puede dejar ver a quien no tiene permiso: con esto elegido, van todos.
        const floja = pide ? salidas.find(s => s.soloChicos) : null
        if (floja) Studio.salidas.cuidar(floja.id, { quienes: "todos" })
        for (const s of salidas) {
            const mia = mias.includes(s.id)
            if (toca && s.modo === "listo" && !mia) { mias = mias.concat([s.id]); Studio.salidas.cuidar(s.id, { modo: "tapar" }) }
            else if (!toca && mia) { mias = mias.filter(x => x !== s.id); Studio.salidas.cuidar(s.id, { modo: "listo" }) }
            else if (pide && !enVivo && s.modo === "apagado") Studio.salidas.cuidar(s.id, { modo: "listo" })
        }
    }
    onPideChanged: if (!pide && !enVivo) for (const s of salidas) if (s.modo === "listo") Studio.salidas.cuidar(s.id, { modo: "apagado" })
}

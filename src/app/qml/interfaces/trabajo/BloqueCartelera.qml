// Lo que comparten las piezas de los carteles (Precios, Turnos, Avisos, Teles): la cartelera del
// proyecto (oficio/Cartelera.cpp) y cómo se la cambia. Un error se muestra y no cambia nada.
import QtQuick
import QtQuick.Controls
import BA

Bloque {
    id: base
    readonly property var oficio: Studio.oficio || null
    /// La cartelera calculada, con `privado`; null mientras no haya proyecto.
    readonly property var v: oficio && oficio.vista && oficio.vista.privado ? oficio.vista : null
    readonly property var ventana: ApplicationWindow.window

    /// Hace algo. "" o el error, que ya se avisó.
    function hacer(accion, datos) {
        const e = oficio ? oficio.hacer(accion, datos || {}) : qsTr("Abrí un lugar primero.")
        if (e) Studio.notify(e, "error")
        return e
    }
    /// «19:30» si es hoy; si no, con el día.
    function cuando(ms) {
        const f = new Date(ms), hoy = new Date()
        return f.toLocaleString(Qt.locale(), f.toDateString() === hoy.toDateString() ? "HH:mm" : "ddd d, HH:mm")
    }
    /// Un final a la medianoche es el del día anterior: así lo piensa la gente.
    function hasta(ms) {
        const f = new Date(ms)
        if (f.getHours() + f.getMinutes() > 0) return cuando(ms)
        const d = new Date(ms - 1)
        return d.toDateString() === new Date().toDateString() ? qsTr("al terminar el día") : d.toLocaleDateString(Qt.locale(), "dddd d")
    }
    function dia(f) { return Qt.formatDate(f, "yyyy-MM-dd") }
    function horario(h) {
        if (!h) return ""
        const dias = [qsTr("lun"), qsTr("mar"), qsTr("mié"), qsTr("jue"), qsTr("vie"), qsTr("sáb"), qsTr("dom")]
        const d = Array.from(h.dias || []).map(n => dias[n - 1]).join(", ")
        const horas = h.desde ? qsTr("%1 a %2").arg(h.desde).arg(h.hasta) : ""
        return [d, horas].filter(x => x !== "").join(" · ")
    }
}

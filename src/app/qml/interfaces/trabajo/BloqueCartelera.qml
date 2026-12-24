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
    /// La clave de la página (enlaces → web): con ella la tele recibe los precios programados. Nunca va en un QR.
    readonly property string claveDeTele: {
        const w = Studio.enlaces ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") : null
        const k = w && w.conClaveLocal ? /[#&]k=([0-9a-f]+)/i.exec(w.conClaveLocal) : null
        return k ? k[1] : ""
    }
    /// «hoy a las 20:14», «ayer a las 20:14» o con el día.
    function cuandoFue(ms) {
        const f = new Date(ms), hora = Qt.formatTime(f, "HH:mm"), ayer = new Date(Date.now() - 864e5)
        if (f.toDateString() === new Date().toDateString()) return qsTr("las %1").arg(hora)
        return f.toDateString() === ayer.toDateString() ? qsTr("ayer a las %1").arg(hora) : f.toLocaleString(Qt.locale(), "dddd d, HH:mm")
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

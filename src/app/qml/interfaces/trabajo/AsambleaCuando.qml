// Qué se convoca, cuándo y dónde: la fecha, las dos horas y el lugar. Con eso sale la convocatoria
// (AsambleaConvocar) y la página.
import QtQuick
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var m: p.mesa || ({})
    property string error: ""
    readonly property bool mesPrimero: /^M/.test(Qt.locale().dateFormat(Locale.ShortFormat))
    spacing: 12
    function mesa(d) { error = Studio.oficio.hacer("mesa", d) }
    function escrita(iso) { const x = (iso || "").split("-"); return x.length === 3 ? (mesPrimero ? [x[1], x[2], x[0]] : [x[2], x[1], x[0]]).map(Number).join("/") : "" }
    function dia(t) {
        if (t.trim() === "") { mesa({ fecha: "" }); return }
        const x = t.trim().split(/[\/.\- ]+/).map(Number), hoy = new Date()
        const d = mesPrimero ? x[1] : x[0], mes = mesPrimero ? x[0] : x[1]
        let a = x.length > 2 ? (x[2] < 100 ? 2000 + x[2] : x[2]) : hoy.getFullYear()
        if (x.length === 2 && new Date(a, mes - 1, d, 23, 59) < hoy) ++a // «5/2» dicho en diciembre es del año que viene
        const f = new Date(a, mes - 1, d)
        if (isNaN(f) || f.getDate() !== d || f.getMonth() !== mes - 1) { error = qsTr("Esa fecha no se entiende. Escribila así: %1.").arg(mesPrimero ? "11/26/2026" : "26/11/2026"); return }
        mesa({ fecha: a + "-" + String(mes).padStart(2, "0") + "-" + String(d).padStart(2, "0") })
    }
    function hora(k, t) {
        const s = t.trim().replace(/[.hH]/g, ":").replace(/^(\d{1,2})$/, "$1:00").replace(/^(\d):/, "0$1:")
        if (s !== "" && !/^([01]\d|2[0-3]):[0-5]\d$/.test(s)) { error = qsTr("La hora va así: 19:30."); return }
        error = Studio.oficio.hacer("reglas", { [k]: { hora: s } })
    }
    AsambleaCampo { nombre: qsTr("Consorcio, cooperativa o club"); ejemplo: qsTr("Consorcio Los Tilos 450"); valor: raiz.m.entidad || ""; onGuardado: (t) => raiz.mesa({ entidad: t }) }
    GridLayout {
        Layout.fillWidth: true
        columns: raiz.width > 420 ? 3 : 1; columnSpacing: 14; rowSpacing: 12
        AsambleaCampo { nombre: qsTr("Día"); ejemplo: qsTr("día/mes/año"); valor: raiz.escrita(raiz.m.fecha); onGuardado: (t) => raiz.dia(t) }
        AsambleaCampo { nombre: qsTr("Primera convocatoria"); ejemplo: "19:00"; valor: (raiz.p.primera || {}).hora || ""; onGuardado: (t) => raiz.hora("primera", t) }
        AsambleaCampo { nombre: qsTr("Segunda (vacía: no hay)"); ejemplo: "19:30"; valor: (raiz.p.segunda || {}).hora || ""; onGuardado: (t) => raiz.hora("segunda", t) }
    }
    AsambleaCampo { nombre: qsTr("Lugar"); ejemplo: qsTr("Salón del primer piso"); valor: raiz.m.lugar || ""; onGuardado: (t) => raiz.mesa({ lugar: t }) }
    AsambleaAvisos { error: raiz.error }
}

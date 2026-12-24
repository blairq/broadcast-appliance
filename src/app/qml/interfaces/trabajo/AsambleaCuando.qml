// Qué se convoca, cuándo y dónde: la fecha, las dos horas y el lugar. Con eso sale la convocatoria
// (AsambleaConvocar) y la página.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var m: p.mesa || ({})
    property string error: ""
    readonly property bool paso: !!p.cerrada && !p.ensayo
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
    Rectangle { // la que se abrió ya pasó: la de este año sale de ésta
        visible: raiz.paso
        Layout.fillWidth: true
        implicitHeight: otra.implicitHeight + 28; radius: Theme.redondeo(14); color: Theme.velo(0.06)
        ColumnLayout {
            id: otra
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            spacing: 8
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Esta asamblea ya terminó. ¿Convocás otra con la misma lista?")
                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Quedan la lista, las reglas, los asuntos y los documentos. Cada uno recibe un código nuevo; las deudas y los poderes se cargan otra vez. Ésta no se toca.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            AsambleaCampo { id: nuevoNombre; nombre: qsTr("Cómo se llama la nueva"); ejemplo: qsTr("Asamblea ordinaria %1").arg(new Date().getFullYear() + 1) }
            GlassButton {
                implicitHeight: 44; text: qsTr("Convocar otra"); active: enabled; enabled: nuevoNombre.texto.trim() !== ""
                onClicked: ApplicationWindow.window.confirm({
                    title: qsTr("¿Abrir la asamblea nueva?"), accept: qsTr("Convocar otra"), reject: qsTr("Cancelar"),
                    text: qsTr("El programa se reinicia con ella: se corta lo que esté andando (transmisión, grabación, sala)."),
                    action: function() { if (!Studio.configuraciones.repetirUi(nuevoNombre.texto.trim(), "actual", true, true)) raiz.error = qsTr("No se pudo repetir. Probá con otro nombre.") } })
            }
        }
    }
    AsambleaCampo { visible: !raiz.paso; nombre: qsTr("Consorcio, cooperativa o club"); ejemplo: qsTr("Consorcio Los Tilos 450"); valor: raiz.m.entidad || ""; onGuardado: (t) => raiz.mesa({ entidad: t }) }
    GridLayout {
        visible: !raiz.paso
        Layout.fillWidth: true
        columns: raiz.width > 420 ? 3 : 1; columnSpacing: 14; rowSpacing: 12
        AsambleaCampo { nombre: qsTr("Día"); ejemplo: qsTr("día/mes/año"); valor: raiz.escrita(raiz.m.fecha); onGuardado: (t) => raiz.dia(t) }
        AsambleaCampo { nombre: qsTr("Primera convocatoria"); ejemplo: "19:00"; valor: (raiz.p.primera || {}).hora || ""; onGuardado: (t) => raiz.hora("primera", t) }
        AsambleaCampo { nombre: qsTr("Segunda (vacía: no hay)"); ejemplo: "19:30"; valor: (raiz.p.segunda || {}).hora || ""; onGuardado: (t) => raiz.hora("segunda", t) }
    }
    AsambleaCampo { visible: !raiz.paso; nombre: qsTr("Lugar"); ejemplo: qsTr("Salón del primer piso"); valor: raiz.m.lugar || ""; onGuardado: (t) => raiz.mesa({ lugar: t }) }
    AsambleaAvisos { error: raiz.error }
    Item { Layout.fillHeight: true } // lo que sobra de alto, abajo
}

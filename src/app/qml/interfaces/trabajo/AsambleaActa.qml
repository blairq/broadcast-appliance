// El cierre: lo que le falta al acta, quién la firma y los tres archivos.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var m: p.mesa || ({})
    /// «antes»: los datos de la reunión; «despues»: observaciones y archivos.
    property bool antes: false
    property string error: ""
    property string hecho: ""
    function mesa(d) { error = Studio.oficio.hacer("mesa", d) }
    function guardar(cual) { const r = Studio.oficio.guardarArchivo(cual); error = r ? "" : qsTr("No se pudo guardar."); hecho = r ? qsTr("Quedó en la carpeta de la asamblea: %1").arg(r) : "" }
    readonly property var falta: [ !m.preside ? qsTr("quién presidió") : "", !m.secretaria ? qsTr("quién hizo de secretaria o secretario") : "", !p.cerrada ? qsTr("terminar la asamblea") : "",
                                   (p.asuntos || []).some(a => a.estado === "pendiente" || a.estado === "actual") ? qsTr("asuntos sin tratar") : "" ].filter(t => t !== "")
    spacing: 14

    GridLayout {
        Layout.fillWidth: true
        columns: raiz.width > 560 ? 2 : 1; columnSpacing: 16; rowSpacing: 12
        AsambleaCampo { nombre: qsTr("Consorcio, cooperativa o club"); ejemplo: qsTr("Consorcio Los Tilos 450"); valor: raiz.m.entidad || ""; onGuardado: (t) => raiz.mesa({ entidad: t }) }
        AsambleaCampo { nombre: qsTr("Tipo de asamblea"); ejemplo: qsTr("ordinaria"); valor: raiz.m.tipo || ""; onGuardado: (t) => raiz.mesa({ tipo: t }) }
        AsambleaCampo { nombre: qsTr("Preside"); valor: raiz.m.preside || ""; onGuardado: (t) => raiz.mesa({ preside: t }) }
        AsambleaCampo { nombre: qsTr("Secretaria o secretario"); valor: raiz.m.secretaria || ""; onGuardado: (t) => raiz.mesa({ secretaria: t }) }
        AsambleaCampo { nombre: qsTr("Lugar"); valor: raiz.m.lugar || ""; onGuardado: (t) => raiz.mesa({ lugar: t }) }
        AsambleaCampo { nombre: qsTr("Cómo y cuándo se convocó"); ejemplo: qsTr("por correo, el 3 de octubre"); valor: raiz.m.convocatoria || ""; onGuardado: (t) => raiz.mesa({ convocatoria: t }) }
    }
    AsambleaCampo { visible: !raiz.antes; nombre: qsTr("Observaciones"); ejemplo: qsTr("Quien se opone pide que conste…"); valor: raiz.m.observaciones || ""; onGuardado: (t) => raiz.mesa({ observaciones: t }) }
    AsambleaAvisos { error: raiz.error; avisos: raiz.antes || raiz.falta.length === 0 ? [] : [ { que: "falta", texto: qsTr("Al acta le falta: %1.").arg(raiz.falta.join(", ")) } ] }
    Flow {
        visible: !raiz.antes
        Layout.fillWidth: true
        spacing: 8
        GlassButton { implicitHeight: 48; radius: Theme.redondeo(14); letra: 16; active: true; text: qsTr("Hacer el acta"); onClicked: raiz.guardar("acta") }
        GlassButton { implicitHeight: 48; radius: Theme.redondeo(14); letra: 15; text: qsTr("Resumen para mandar"); onClicked: raiz.guardar("resumen") }
        GlassButton { implicitHeight: 48; radius: Theme.redondeo(14); letra: 15; text: qsTr("Registro de asistencia"); onClicked: raiz.guardar("asistencia") }
    }
    Text { visible: !raiz.antes; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; text: raiz.hecho || qsTr("El acta se abre en el navegador para imprimirla y firmarla, o en Word para corregirla.")
           color: raiz.hecho ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    Item { Layout.fillHeight: true } // lo que sobra de alto, abajo
}

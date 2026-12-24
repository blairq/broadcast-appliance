// La minuta, ya escrita con lo que se anotó: se copia, se guarda o se manda. Cada persona puede recibir solo
// lo suyo. Avisa antes de mandarla si a una tarea le falta quién o para cuándo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property bool hay: datos.decisiones.length + datos.tareas.length + datos.abiertos.length > 0
    readonly property string minuta: datos.privado.minuta || ""
    readonly property string asunto: minuta.split("\n")[0]
    readonly property var personas: datos.privado.porPersona || []
    readonly property var correos: Array.from(Studio.evento.padronVm.padron).map(a => datos.correoDe(a.nombre)).filter(c => c !== "")

    Vacio { visible: !raiz.hay; texto: qsTr("Todavía no se anotó nada. Las decisiones y las tareas se anotan en la pantalla de la reunión, y la minuta se escribe sola.") }

    // Lo que falta, para completarlo acá mismo: es lo que después nadie hace.
    Rectangle {
        visible: datos.incompletas.length > 0
        Layout.fillWidth: true
        implicitHeight: faltan.implicitHeight + 24
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.warn }
        ColumnLayout {
            id: faltan
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
            spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Antes de mandarla, completá quién lo hace y para cuándo:")
                color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            }
            Repeater {
                // La cantidad y no la lista: completar una no rearma las filas mientras se escribe.
                model: datos.incompletas.length
                delegate: RowLayout {
                    id: falta
                    required property int index
                    readonly property var t: datos.incompletas[index] || ({})
                    Layout.fillWidth: true
                    spacing: 8
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: falta.t.texto || ""; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    TextField {
                        id: quienFalta
                        visible: !falta.t.quien
                        Layout.preferredWidth: 130
                        placeholderText: qsTr("Quién"); Accessible.name: qsTr("Quién hace «%1»").arg(falta.t.texto || "")
                        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: quienFalta.activeFocus ? 2 : 0; color: Theme.text } }
                        onEditingFinished: if (text.trim() !== "") { const n = text.trim(); clear(); datos.hacer("tarea", { id: falta.t.id, quien: n }) }
                    }
                    TextField {
                        id: diaFalta
                        visible: !falta.t.vence
                        Layout.preferredWidth: 90
                        placeholderText: qsTr("día/mes"); Accessible.name: qsTr("Para cuándo es «%1»").arg(falta.t.texto || "")
                        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: diaFalta.activeFocus ? 2 : 0; color: Theme.text } }
                        onEditingFinished: {
                            if (text.trim() === "") return
                            const f = datos.leerDia(text)
                            if (f === "") { Studio.notify(qsTr("Esa fecha no se entiende. Escribila así: 26/12."), "error"); return }
                            clear(); datos.hacer("tarea", { id: falta.t.id, vence: f })
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        visible: raiz.hay
        Layout.fillWidth: true
        implicitHeight: hoja.implicitHeight + 32
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.glassBorder }
        TextEdit {
            id: hoja
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            readOnly: true; selectByMouse: true
            wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText
            text: raiz.minuta
            color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.sobre(Theme.accent)
            font { family: Theme.font; pixelSize: 15 }
        }
    }
    Flow {
        visible: raiz.hay
        Layout.fillWidth: true
        spacing: 8
        GlassButton { active: true; text: qsTr("Copiar la minuta"); onClicked: { Studio.copiar(raiz.minuta); Studio.notify(qsTr("Minuta copiada: pegala en un correo o en un chat."), "ok") } }
        GlassButton { text: raiz.correos.length > 0 ? qsTr("Escribir el correo a %1").arg(raiz.correos.length) : qsTr("Escribir el correo")
                      onClicked: datos.escribirCorreo(raiz.correos, raiz.asunto, raiz.minuta) }
        GlassButton { text: qsTr("Guardarla en la reunión")
                      onClicked: { const r = Studio.oficio.guardarArchivo("minuta"); if (r) Studio.notify(qsTr("Guardada en %1").arg(r), "ok") } }
    }

    // --- A cada uno, lo suyo ---------------------------------------------------------------------------
    Text {
        visible: raiz.personas.length > 0
        Layout.fillWidth: true; Layout.topMargin: 10
        text: qsTr("A cada uno, lo suyo")
        color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold }
    }
    Repeater {
        model: raiz.personas
        delegate: RowLayout {
            id: persona
            required property var modelData
            readonly property string correo: datos.correoDe(modelData.quien)
            Layout.fillWidth: true
            spacing: 8
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                   text: persona.modelData.tareas === 1 ? qsTr("%1, una tarea").arg(persona.modelData.quien) : qsTr("%1, %2 tareas").arg(persona.modelData.quien).arg(persona.modelData.tareas)
                   color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
            GlassButton { compact: true; text: qsTr("Copiar"); Accessible.name: qsTr("Copiar lo de %1").arg(persona.modelData.quien)
                          onClicked: { Studio.copiar(persona.modelData.texto); Studio.notify(qsTr("Copiado lo de %1").arg(persona.modelData.quien), "ok") } }
            GlassButton { compact: true; visible: persona.correo !== ""; text: qsTr("Correo"); Accessible.name: qsTr("Escribirle a %1").arg(persona.modelData.quien)
                          onClicked: datos.escribirCorreo([persona.correo], raiz.asunto, persona.modelData.texto) }
        }
    }

    // --- La próxima --------------------------------------------------------------------------------------
    Rectangle { visible: proxima.visible; Layout.fillWidth: true; Layout.topMargin: 10; implicitHeight: 1; color: Theme.glassBorder }
    RowLayout {
        id: proxima
        visible: raiz.hay || datos.temas.some(t => t.estado !== "pendiente")
        Layout.fillWidth: true
        spacing: 12
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("La próxima arranca con las tareas sin hacer. Lo que quedó sin resolver vuelve como tema.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        GlassButton {
            text: qsTr("Preparar la próxima")
            onClicked: ApplicationWindow.window.confirm({
                title: qsTr("¿Cerrar esta reunión y preparar la próxima?"),
                text: qsTr("Se guarda la minuta de esta y la hoja queda lista para la que viene."),
                accept: qsTr("Preparar la próxima"), reject: qsTr("Todavía no"),
                action: function() {
                    // Sin la minuta guardada no se empieza de nuevo: es lo único que queda de esta reunión.
                    if (raiz.hay && !Studio.oficio.guardarArchivo("minuta")) { Studio.notify(qsTr("No se pudo guardar la minuta. Copiala antes de seguir."), "error"); return }
                    datos.hacer("nueva")
                }
            })
        }
    }
    Item { Layout.fillHeight: true }
}

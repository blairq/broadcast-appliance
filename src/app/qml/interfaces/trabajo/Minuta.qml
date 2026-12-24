// La minuta, ya escrita con lo que se anotó: se copia, se guarda o se manda. Cada persona puede recibir solo
// lo suyo. Avisa antes de mandarla si a una tarea le falta quién o para cuándo. Lo marcado «Solo para nosotros» no va
// en la minuta: se lee aparte, acá.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property bool hay: datos.decisiones.length + datos.tareas.length + datos.abiertos.length + datos.notas.length > 0
    readonly property string minuta: datos.privado.minuta || ""
    readonly property string reservado: datos.privado.reservado || ""
    readonly property string asunto: minuta.split("\n")[0]
    readonly property var personas: datos.privado.porPersona || []
    readonly property var presentes: Array.from(datos.privado.presentes || [])
    readonly property var anteriores: Array.from(datos.privado.reuniones || [])
    /// Cuál de las anteriores está abierta para leerla.
    property int abierta: -1
    /// A quiénes de la lista no les llega el correo.
    readonly property var sinCorreo: Array.from(Studio.evento.padronVm.padron).map(a => a.nombre).filter(n => !String(n).startsWith("‹") && datos.correoDe(n) === "")
    function estuvo(nombre, si) {
        datos.hacer("presentes", { nombres: (si ? presentes.concat([nombre]) : presentes.filter(n => n !== nombre)).join("\n") })
    }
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
                            if (f === "") { Studio.notify(datos.fechaMal, "error"); return }
                            clear(); datos.hacer("tarea", { id: falta.t.id, vence: f })
                        }
                    }
                }
            }
        }
    }

    // --- Quiénes estuvieron: los que entraron con el enlace se anotan solos; los de la sala se tocan ----------
    Text {
        visible: raiz.hay && quienes.count > 0
        Layout.fillWidth: true
        text: qsTr("Quiénes estuvieron")
        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
    }
    Flow {
        visible: raiz.hay && quienes.count > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            id: quienes
            model: raiz.presentes.concat(datos.gente.filter(n => !raiz.presentes.some(p => p.toLowerCase() === n.toLowerCase()))).slice(0, 30)
            delegate: GlassButton {
                required property string modelData
                readonly property bool esta: raiz.presentes.includes(modelData)
                compact: true; active: esta
                text: esta ? "✓ " + modelData : modelData
                Accessible.role: Accessible.CheckBox; Accessible.checked: esta; Accessible.name: qsTr("Estuvo %1").arg(modelData)
                onClicked: raiz.estuvo(modelData, !esta)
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
    Rectangle {
        visible: raiz.hay && raiz.reservado !== ""
        Layout.fillWidth: true
        implicitHeight: aparte.implicitHeight + 28
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.warn }
        TextEdit {
            id: aparte
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            readOnly: true; selectByMouse: true
            wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText
            text: raiz.reservado
            color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.sobre(Theme.accent)
            font { family: Theme.font; pixelSize: 14 }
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

    Text {
        visible: raiz.hay && raiz.correos.length > 0 && raiz.sinCorreo.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: qsTr("No les llega, porque no tienen correo cargado: %1.").arg(raiz.sinCorreo.join(", "))
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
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

    // --- Las anteriores ----------------------------------------------------------------------------------
    Text {
        visible: raiz.anteriores.length > 0
        Layout.fillWidth: true; Layout.topMargin: 10
        text: raiz.anteriores.length > 1 ? qsTr("Reuniones anteriores (%1)").arg(raiz.anteriores.length) : qsTr("Reuniones anteriores")
        color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold }
    }
    Text {
        visible: raiz.anteriores.length >= (datos.privado.guardadas || 60)
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Se guardan las últimas %1: al cerrar la próxima, la más vieja se borra. Su archivo queda en la carpeta de la reunión.").arg(datos.privado.guardadas || 60)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Repeater {
        model: raiz.anteriores
        delegate: ColumnLayout {
            id: vieja
            required property var modelData
            required property int index
            Layout.fillWidth: true
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                       text: [vieja.modelData.titulo || qsTr("Reunión"), datos.dia(vieja.modelData.dia)].filter(x => x !== "").join(", "); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                GlassButton { compact: true; text: raiz.abierta === vieja.index ? qsTr("Cerrar") : qsTr("Leer"); onClicked: raiz.abierta = raiz.abierta === vieja.index ? -1 : vieja.index }
                GlassButton { compact: true; text: qsTr("Copiar"); Accessible.name: qsTr("Copiar la minuta de «%1»").arg(vieja.modelData.titulo || "")
                              onClicked: { Studio.copiar(vieja.modelData.minuta); Studio.notify(qsTr("Minuta copiada: pegala en un correo o en un chat."), "ok") } }
            }
            TextEdit {
                visible: raiz.abierta === vieja.index
                Layout.fillWidth: true; Layout.leftMargin: 12
                readOnly: true; selectByMouse: true
                wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText
                text: [vieja.modelData.minuta || "", vieja.modelData.reservado || ""].filter(x => x !== "").join("\n\n")
                color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.sobre(Theme.accent); font { family: Theme.font; pixelSize: 14 }
            }
        }
    }

    // --- La próxima --------------------------------------------------------------------------------------
    Rectangle { visible: proxima.visible; Layout.fillWidth: true; Layout.topMargin: 10; implicitHeight: 1; color: Theme.glassBorder }
    readonly property var guionVm: Studio.evento.guionVm
    /// La próxima con su día y su hora, o sin ninguno: nunca con los de esta, que ya pasaron.
    function prepararProxima() {
        const f = diaProxima.text.trim() === "" ? "" : datos.leerDia(diaProxima.text)
        if (f === "" && diaProxima.text.trim() !== "") { Studio.notify(datos.fechaMal, "error"); diaProxima.forceActiveFocus(); return }
        const m = /^\s*(\d{1,2})(?:[:.](\d{2}))?\s*$/.exec(horaProxima.text)
        if (horaProxima.text.trim() !== "" && (!m || +m[1] > 23 || +(m[2] || 0) > 59)) { Studio.notify(qsTr("Esa hora no se entiende. Escribila así: 10:30."), "error"); horaProxima.forceActiveFocus(); return }
        const h = m ? m[1].padStart(2, "0") + ":" + (m[2] || "00") : ""
        ApplicationWindow.window.confirm({
            title: qsTr("¿Cerrar esta reunión y preparar la próxima?"),
            text: [qsTr("Se guarda la minuta de esta y la hoja queda lista para la que viene."),
                   datos.temas.some(t => t.estado === "actual") ? qsTr("El tema que quedó a medias pasa a la próxima.") : "",
                   f !== "" ? qsTr("La próxima es el %1.").arg(datos.diaEntero(f) + (h !== "" ? ", " + h : ""))
                            : qsTr("La próxima queda sin día: cargalo en «Invitar» antes de mandar la invitación.")]
                  .concat(ApplicationWindow.window.avisosAlCerrar ? ApplicationWindow.window.avisosAlCerrar(true) : []).filter(x => x !== "").join("\n\n"),
            accept: qsTr("Preparar la próxima"), reject: qsTr("Todavía no"),
            action: function() {
                // Sin la minuta guardada no se empieza de nuevo: es lo único que queda de esta reunión.
                if (raiz.hay && !Studio.oficio.guardarArchivo("minuta")) { Studio.notify(qsTr("No se pudo guardar la minuta. Copiala antes de seguir."), "error"); return }
                if (!datos.hacer("nueva")) return
                raiz.guionVm.setFecha(f); raiz.guionVm.setInicio(h); raiz.guionVm.guardar()
                diaProxima.clear(); horaProxima.clear()
                // Lo demás (grabación, los de afuera, lo que se dice) lo cierra la ventana al ver la reunión nueva.
            }
        })
    }
    ColumnLayout {
        id: proxima
        visible: raiz.hay || datos.temas.some(t => t.estado !== "pendiente")
        Layout.fillWidth: true
        spacing: 8
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("La próxima arranca con las tareas sin hacer y el tema que quedó a medias. Lo que quedó sin resolver vuelve como tema.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: diaProxima
                Layout.preferredWidth: 110
                placeholderText: qsTr("día/mes"); Accessible.name: qsTr("Día de la próxima")
                color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: diaProxima.activeFocus ? 2 : 0; color: Theme.text } }
            }
            TextField {
                id: horaProxima
                Layout.preferredWidth: 80
                placeholderText: raiz.guionVm.guion && raiz.guionVm.guion.inicio ? raiz.guionVm.guion.inicio : "10:00"; Accessible.name: qsTr("Hora de la próxima")
                color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: horaProxima.activeFocus ? 2 : 0; color: Theme.text } }
                onAccepted: raiz.prepararProxima()
            }
            Item { Layout.fillWidth: true }
            GlassButton { objectName: "minuta:proxima"; text: qsTr("Preparar la próxima"); onClicked: raiz.prepararProxima() }
        }
    }
    Item { Layout.fillHeight: true }
}

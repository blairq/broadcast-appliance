// Los temas de la clase, con sus minutos: son los momentos del guion, los mismos de la página del curso y del
// video por temas. Se escriben uno por uno o se pega la lista. Un toque del botón grande pasa de uno al otro.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var guionVm: Studio.evento.guionVm
    readonly property var ventana: Window.window
    readonly property var temas: Array.from(guionVm.guion.bloques || [])
    readonly property bool hayClase: guionVm.abierto !== ""
    readonly property int enCurso: ventana && ventana.enMarcha ? ventana.temaActual : -1
    readonly property int total: temas.reduce((s, b) => s + minutosDe(b), 0)

    function minutosDe(b) { return Math.round((b.duracionSeg || 0) / 60) }
    // Lo que cambia la lista se hace desde acá y no desde la fila: la fila se destruye en el medio y lo
    // que sigue (guardar) ya no se encuentra.
    function cambiar(hacer) { hacer(); guionVm.guardar() }
    function quitarTema(i) {
        quitado = { nombre: temas[i].nombre, minutos: minutosDe(temas[i]) }
        guionVm.quitarBloque(i)
        guionVm.guardar()
    }
    /// Los minutos de un tema van en uno de sus pasos: el resto queda sin duración, para que sumen eso.
    function ponerMinutos(i, minutos) {
        const pasos = Array.from(temas[i].cues || [])
        if (pasos.length === 0) { guionVm.agregarCue(i, "nota"); guionVm.editarCue(i, 0, { texto: String(temas[i].nombre || ""), duracionSeg: minutos * 60 }); return }
        const cual = Math.max(0, pasos.findIndex(c => c.duracionSeg > 0))
        pasos.forEach((c, j) => { if (j === cual || c.duracionSeg > 0) guionVm.editarCue(i, j, { duracionSeg: j === cual ? minutos * 60 : 0 }) })
    }
    /// «La célula; 15», «La célula - 15 min», «La célula 15'»: el título y los minutos (0 si no dice). Un número del
    /// título no son minutos: «Segunda Guerra Mundial 1939-45», «Ejercicios 1 - 12», «2-metilpropano», «1810-1816».
    function leer(renglon) {
        const r = renglon.trim()
        const m = /^(.*?)(\s*[;,(\t]\s*|\s+[-–—]\s+|\s+)(\d{1,3})\s*(min(?:utos?|s)?\.?|m|['’′])?\)?$/i.exec(r)
        // La numeración de la lista («1. Repaso», «2) Tema», «3 - Cierre», «- Tema»), no un guion pegado al título.
        const limpio = (t) => t.replace(/^\s*(?:\d+\s*[.)]\s*|\d+\s+[-–—]\s+|[-•*]\s+)/, "").trim()
        const separa = m && (/[;,(\t]/.test(m[2]) || !!m[4] || (/[-–—]/.test(m[2]) && !/\d$/.test(m[1])))
        return separa && limpio(m[1]) !== "" ? { titulo: limpio(m[1]), minutos: +m[3] } : { titulo: limpio(r), minutos: 0 }
    }
    function sumar(texto) {
        const nuevos = texto.split(/\r?\n/).map(leer).filter(t => t.titulo !== "")
        let i = temas.length
        for (const t of nuevos) {
            guionVm.agregarBloque(t.titulo)
            guionVm.agregarCue(i, "nota")
            // Una nota sin texto es un problema grave para el guion: la clase no arrancaría. Lleva el título del tema.
            guionVm.editarCue(i, 0, { texto: t.titulo, duracionSeg: t.minutos * 60 })
            ++i
        }
        if (nuevos.length > 0) guionVm.guardar()
        return nuevos.length > 0
    }

    component Campo: TextField {
        implicitHeight: 38; leftPadding: 10; rightPadding: 10
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 14 }
        background: Rectangle { radius: Theme.redondeo(10); color: Theme.hueco(0.3); border.color: parent.activeFocus ? Theme.accent : Theme.glassBorder }
    }

    Campo {
        Layout.fillWidth: true
        objectName: "clase:nombre"
        enabled: raiz.hayClase
        text: String(raiz.guionVm.guion.nombre || "").replace(/[‹›]/g, "")
        placeholderText: qsTr("Biología 3.º B: la célula")
        Accessible.name: qsTr("El nombre de la clase, como lo lee el curso")
        onEditingFinished: if (text.trim() !== "" && text.trim() !== raiz.guionVm.guion.nombre) { raiz.guionVm.setNombre(text.trim()); raiz.guionVm.guardar() }
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 150
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: lista.contentHeight > lista.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        // La cantidad y no la lista: escribir en un tema no rearma los renglones.
        model: raiz.temas.length
        delegate: Rectangle {
            id: tema
            required property int index
            readonly property var b: raiz.temas[index] || ({})
            readonly property bool ahora: index === raiz.enCurso
            /// Lo que ya se dio, o se está dando, se puede corregir pero no mover ni quitar.
            readonly property bool fijo: index <= raiz.enCurso
            width: ListView.view.width
            height: 52
            radius: Theme.redondeo(12)
            color: ahora ? Qt.alpha(Theme.accent, 0.18) : Theme.velo(0.05)
            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 6 }
                spacing: 5
                Campo {
                    Layout.fillWidth: true
                    text: String(tema.b.nombre || "").replace(/[‹›]/g, "")
                    Accessible.name: qsTr("Tema %1").arg(tema.index + 1)
                    onEditingFinished: if (text.trim() !== "" && text.trim() !== tema.b.nombre) { raiz.guionVm.renombrarBloque(tema.index, text.trim()); raiz.guionVm.guardar() }
                }
                Campo {
                    Layout.preferredWidth: 44
                    horizontalAlignment: Text.AlignHCenter
                    text: raiz.minutosDe(tema.b) > 0 ? String(raiz.minutosDe(tema.b)) : ""
                    placeholderText: "–"
                    validator: IntValidator { bottom: 0; top: 600 }
                    Accessible.name: qsTr("Minutos de «%1»").arg(tema.b.nombre || "")
                    onEditingFinished: if (+text !== raiz.minutosDe(tema.b)) raiz.cambiar(() => raiz.ponerMinutos(tema.index, +text))
                }
                Text { text: qsTr("min"); color: Theme.textDim; font { family: Theme.font; pixelSize: 12 } }
                GlassButton { implicitWidth: 28; compact: true; text: "↑"; enabled: !tema.fijo && tema.index - 1 > raiz.enCurso; Accessible.name: qsTr("Subir «%1»").arg(tema.b.nombre || "")
                              onClicked: { const i = tema.index; raiz.cambiar(() => raiz.guionVm.moverBloque(i, i - 1)) } }
                GlassButton { implicitWidth: 28; compact: true; text: "✕"; enabled: !tema.fijo; Accessible.name: qsTr("Quitar «%1»").arg(tema.b.nombre || "")
                              onClicked: raiz.quitarTema(tema.index) }
            }
        }
    }
    /// El último que se quitó, por si fue sin querer.
    property var quitado: null
    RowLayout {
        visible: raiz.quitado !== null
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: raiz.quitado ? qsTr("Quitado: %1").arg(raiz.quitado.nombre) : ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        GlassButton { compact: true; text: qsTr("Volver a ponerlo"); onClicked: { raiz.sumar(raiz.quitado.nombre + "; " + raiz.quitado.minutos); raiz.quitado = null } }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: !raiz.hayClase ? qsTr("Abrí o empezá una clase para escribir sus temas.")
            : raiz.temas.length === 0 ? qsTr("Escribí los temas, uno por renglón. Si querés, con los minutos: «La célula; 15».")
            : raiz.total > 0 ? qsTr("Son %n minuto en total.", "", raiz.total) : qsTr("Con los minutos, el programa te avisa si te pasás de hora.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(110, Math.max(40, nuevos.contentHeight + 18))
        TextArea {
            id: nuevos
            objectName: "clase:temasNuevos"
            enabled: raiz.hayClase
            wrapMode: TextEdit.Wrap
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("Otro tema; 15")
            font { family: Theme.font; pixelSize: 14 }
            background: Rectangle { radius: Theme.redondeo(10); color: Theme.hueco(0.3); border.color: nuevos.activeFocus ? Theme.accent : Theme.glassBorder }
            Accessible.name: qsTr("Temas nuevos, uno por renglón")
            // Enter suma; con Mayúsculas, otro renglón.
            Keys.onReturnPressed: (e) => { if (e.modifiers & Qt.ShiftModifier) e.accepted = false; else if (raiz.sumar(text)) clear() }
        }
    }
    GlassButton { Layout.fillWidth: true; active: true; enabled: raiz.hayClase && nuevos.text.trim() !== ""; text: qsTr("Sumar a los temas"); onClicked: if (raiz.sumar(nuevos.text)) nuevos.clear() }
}

// El programa antes del evento: se pega de una planilla o se suma de a una, y se corrige tocándola.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    spacing: 10
    readonly property var charlas: (Studio.oficio.vista.privado || {}).charlas || []
    property string abierta: ""  ///< la que se está corrigiendo; "+" = una nueva
    property bool pegando: false
    /// El programa llegó por otro lado (el asistente, una plantilla): el cuadro vacío no queda tapando las charlas.
    onCharlasChanged: if (pegando && pegado.text.trim() === "") pegando = false
    /// Lo que cambió en la ficha abierta y todavía no se guardó.
    property var borrador: ({})
    readonly property var ficha: charlas.find(c => c.id === abierta) || ({ tipo: "charla", minutos: 30, preguntasMin: 0, laminas: "falta" })

    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
        else if (Studio.oficio.vista.privado.nota) Studio.notify(Studio.oficio.vista.privado.nota, "ok")
        return !e
    }
    /// Reemplazar el programa: las que siguen (mismo título y quién habla) conservan lo hecho. Si hay charlas
    /// hechas, se pregunta antes, porque las que no siguen pierden su grabación, sus permisos y sus contactos.
    function reemplazar() {
        const hechas = charlas.filter(c => c.estado === "hecho").length
        const listo = () => { if (hacer("cargar", { texto: pegado.text, reemplazar: true, seguro: true })) { pegado.clear(); raiz.pegando = false } }
        if (hechas === 0) return listo()
        ApplicationWindow.window.confirm({ title: qsTr("¿Reemplazar el programa?"),
            text: qsTr("Ya se hicieron %n charla(s). Las que siguen en el programa nuevo, con el mismo título y quién habla, conservan lo hecho; las otras pierden su grabación, sus permisos y sus contactos. Si te equivocás, queda «Deshacer».", "", hechas),
            accept: qsTr("Reemplazar el programa"), reject: qsTr("Cancelar"), peligro: true, action: listo })
    }
    function abrir(id) {
        borrador = {}
        abierta = id
        // La ficha se abre arriba de la lista: se sube hasta ella.
        let hoja = parent
        while (hoja && hoja.contentY === undefined) hoja = hoja.parent
        if (hoja && id !== "") hoja.contentY = 0
    }
    function valor(k) { return borrador[k] !== undefined ? borrador[k] : ficha[k] }
    function poner(k, v) { const b = Object.assign({}, borrador); b[k] = v; borrador = b }
    function guardar() {
        const nueva = abierta === "+"
        if (hacer(nueva ? "agregar" : "cambiar", nueva ? borrador : Object.assign({ id: abierta }, borrador))) abrir("")
    }
    function diaLargo(dia) {
        const d = Date.fromLocaleString(Qt.locale(), dia, "yyyy-MM-dd")
        if (isNaN(d)) return dia
        // Solo la primera en mayúscula: «Jueves, 24 de diciembre de 2026», no «De Diciembre De».
        const t = d.toLocaleDateString(Qt.locale(), Locale.LongFormat)
        return t.charAt(0).toUpperCase() + t.slice(1)
    }

    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Agregar una charla"); active: raiz.charlas.length > 0 && raiz.abierta === ""; onClicked: { raiz.pegando = false; raiz.abrir("+") } }
        GlassButton { text: qsTr("Pegar el programa"); active: raiz.charlas.length === 0 && !raiz.pegando; onClicked: { raiz.abrir(""); raiz.pegando = !raiz.pegando } }
        BotonDeshacer { visible: enabled }
    }

    ColumnLayout {
        visible: raiz.pegando
        Layout.fillHeight: false
        Layout.fillWidth: true
        spacing: 8
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Copialo de tu planilla: hora, minutos, quién habla, título, cargo y sala. La fecha va sola en su línea, arriba de cada día. Con una línea de encabezados las columnas van en cualquier orden, y también se leen preguntas, idioma, a distancia, fija, contacto, resumen y qué es. El café, el almuerzo y los recesos quedan como pausas.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 170
            TextArea {
                id: pegado
                wrapMode: TextArea.NoWrap
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.mono; pixelSize: 13 }
                placeholderText: "2027-05-14\n09:00; 30; Marta Ruiz; " + qsTr("Energía en el barrio") + "; Cooperativa Sur; Auditorio\n09:30; 20; ; " + qsTr("Café")
                background: Rectangle { radius: Theme.redondeo(10); color: Theme.field; border.color: pegado.activeFocus ? Theme.text : Theme.glassBorder }
                Accessible.name: qsTr("Pegar el programa")
            }
        }
        RowLayout {
            spacing: 8
            GlassButton { text: raiz.charlas.length > 0 ? qsTr("Sumar al programa") : qsTr("Cargar"); active: true; enabled: pegado.text.trim() !== ""
                          onClicked: if (raiz.hacer("cargar", { texto: pegado.text })) { pegado.clear(); raiz.pegando = false } }
            GlassButton { visible: raiz.charlas.length > 0; text: qsTr("Reemplazar el programa"); enabled: pegado.text.trim() !== ""
                          onClicked: raiz.reemplazar() }
        }
    }

    // La ficha de una charla.
    Rectangle {
        visible: raiz.abierta !== ""
        Layout.fillWidth: true
        implicitHeight: campos.implicitHeight + 28
        radius: Theme.redondeo(14)
        color: Theme.velo(0.05)
        border.color: Theme.glassBorder
        GridLayout {
            id: campos
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            columns: 2
            columnSpacing: 14
            rowSpacing: 10
            Repeater {
                model: [
                    { name: "titulo", label: qsTr("Título"), kind: "text" },
                    { name: "quien", label: qsTr("Quién habla"), kind: "text" },
                    { name: "cargo", label: qsTr("Cargo y organización"), kind: "text" },
                    { name: "tipo", label: qsTr("Qué es"), kind: "list", options: [
                        { value: "charla", label: qsTr("Charla") }, { value: "panel", label: qsTr("Panel") }, { value: "pausa", label: qsTr("Pausa") },
                        { value: "apertura", label: qsTr("Apertura") }, { value: "cierre", label: qsTr("Cierre") }] },
                    { name: "dia", label: qsTr("Día"), kind: "text", placeholder: "2027-05-14" },
                    { name: "hora", label: qsTr("Hora"), kind: "text", placeholder: "09:30" },
                    { name: "minutos", label: qsTr("Minutos en total"), kind: "number" },
                    { name: "preguntasMin", label: qsTr("De esos, para preguntas"), kind: "number" },
                    { name: "minimo", label: qsTr("Si es una pausa, lo menos que dura"), kind: "number" },
                    { name: "idioma", label: qsTr("Idioma"), kind: "text" },
                    { name: "sala", label: qsTr("Sala"), kind: "text" },
                    { name: "contacto", label: qsTr("Contacto (no se publica)"), kind: "text" },
                    { name: "fija", label: qsTr("No se puede correr de hora"), kind: "bool" },
                    { name: "distancia", label: qsTr("Habla a distancia"), kind: "bool" },
                    { name: "documento", label: qsTr("Presentación"), kind: "list", options: [{ value: "", label: qsTr("Ninguna") }]
                        .concat(Array.from(Studio.documentos ? Studio.documentos.lista : []).map(d => ({ value: d.id, label: d.titulo }))) },
                    { name: "publicarDocumento", label: qsTr("Dio permiso para publicarla"), kind: "bool" },
                    { name: "publicarVideo", label: qsTr("Dio permiso para publicar su video"), kind: "bool" },
                    { name: "resumen", label: qsTr("De qué trata"), kind: "textarea" },
                    { name: "nota", label: qsTr("Nota (no se publica)"), kind: "textarea" },
                    { name: "video", label: raiz.valor("publicarVideo") ? qsTr("Enlace a su video") : qsTr("Enlace a su video. No sale en la página: falta su permiso"), kind: "text" }
                ]
                delegate: CampoFormulario {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    alEscribir: true
                    tamano: 13
                    c: Object.assign({}, modelData, { value: raiz.ficha[modelData.name] })
                    onCambio: (v) => raiz.poner(modelData.name, modelData.kind === "number" ? Number(v) : v)
                }
            }
            RowLayout {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                spacing: 8
                GlassButton { text: qsTr("Guardar"); active: true; enabled: Object.keys(raiz.borrador).length > 0; onClicked: raiz.guardar() }
                GlassButton { text: qsTr("Cancelar"); onClicked: raiz.abrir("") }
                Item { Layout.fillWidth: true }
                GlassButton { visible: raiz.abierta !== "+" && raiz.ficha.estado === "pendiente"; text: qsTr("No se hace"); onClicked: if (raiz.hacer("cancelar", { id: raiz.abierta })) raiz.abrir("") }
                GlassButton { visible: raiz.ficha.estado === "cancelada"; text: qsTr("Sí se hace"); onClicked: if (raiz.hacer("volver", { id: raiz.abierta })) raiz.abrir("") }
                GlassButton { visible: raiz.abierta !== "+"; text: qsTr("Quitar"); onClicked: if (raiz.hacer("quitar", { id: raiz.abierta })) raiz.abrir("") }
            }
        }
    }

    Repeater {
        model: raiz.charlas
        delegate: ColumnLayout {
            id: una
            required property var modelData
            required property int index
            readonly property bool abreDia: index === 0 || raiz.charlas[index - 1].dia !== modelData.dia
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 6
            Text {
                visible: una.abreDia
                Layout.topMargin: una.index > 0 ? 10 : 0
                text: raiz.diaLargo(una.modelData.dia)
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 52
                radius: Theme.redondeo(12)
                color: raiz.abierta === una.modelData.id ? Qt.alpha(Theme.accent, 0.22) : raton.containsMouse ? Theme.velo(0.08) : Theme.velo(0.03)
                activeFocusOnTab: true
                border { width: activeFocus ? 2 : 0; color: Theme.text }
                Accessible.role: Accessible.Button
                Accessible.name: una.modelData.hora + " " + una.modelData.titulo
                Accessible.onPressAction: raiz.abrir(una.modelData.id)
                Keys.onReturnPressed: raiz.abrir(una.modelData.id)
                MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { raiz.pegando = false; raiz.abrir(una.modelData.id) } }
                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                    spacing: 12
                    Text { Layout.preferredWidth: 48; text: una.modelData.hora; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: una.modelData.titulo; textFormat: Text.PlainText
                               color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold; strikeout: una.modelData.estado === "cancelada" } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                               text: [una.modelData.quien, qsTr("%n min", "", una.modelData.minutos), una.modelData.tipo === "pausa" ? qsTr("Pausa") : "", una.modelData.sala].filter(x => x).join(", ")
                               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    }
                    GlassButton { compact: true; icon: "↑"; Accessible.name: qsTr("Antes"); onClicked: raiz.hacer("mover", { id: una.modelData.id, pasos: -1 }) }
                    GlassButton { compact: true; icon: "↓"; Accessible.name: qsTr("Después"); onClicked: raiz.hacer("mover", { id: una.modelData.id, pasos: 1 }) }
                }
            }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

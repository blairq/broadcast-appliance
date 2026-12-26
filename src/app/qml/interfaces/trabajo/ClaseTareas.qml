// De qué es la clase y qué hay de tarea: lo que lee el curso (y la familia) en la página.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: Window.window
    readonly property var clase: ventana && ventana.clase || ({})
    readonly property var tareas: clase.tareas || []
    enabled: !!(ventana && ventana.oficio)

    /// Los próximos días, para elegir la entrega sin escribir una fecha: {iso, texto}.
    readonly property var dias: [{ iso: "", texto: qsTr("Sin fecha") }].concat(Array.from({ length: 120 }, (_, i) => {
        const d = new Date(); d.setHours(12); d.setDate(d.getDate() + i + 1)
        return { iso: Qt.formatDate(d, "yyyy-MM-dd"), texto: d.toLocaleDateString(Qt.locale(), "dddd d MMM") }
    }))
    function fecha(iso) {
        const p = iso.split("-")
        return p.length === 3 ? new Date(+p[0], +p[1] - 1, +p[2], 12).toLocaleDateString(Qt.locale(), "dddd d MMMM") : iso
    }
    function agregar() {
        if (titulo.text.trim() === "") { titulo.forceActiveFocus(); return }
        const datos = { titulo: titulo.text, detalle: detalle.text, entrega: vieja !== "" && entrega.currentIndex < 0 ? vieja : dias[Math.max(0, entrega.currentIndex)].iso }
        if (!ventana.enLaClase("tarea", corrigiendo !== "" ? Object.assign({ id: corrigiendo }, datos) : datos)) return
        soltar()
        titulo.forceActiveFocus()
    }

    /// La tarea que se está corrigiendo (su id): se escribe en los mismos campos.
    property string corrigiendo: ""
    property string vieja: "" ///< su fecha, si ya pasó y no está en la lista de días
    function corregir(t) {
        corrigiendo = t.id; vieja = t.entrega || ""
        titulo.text = t.titulo; detalle.text = t.detalle || ""
        entrega.currentIndex = vieja === "" ? 0 : dias.findIndex(d => d.iso === vieja)
        titulo.forceActiveFocus()
    }
    function soltar() { corrigiendo = ""; vieja = ""; titulo.clear(); detalle.clear(); entrega.currentIndex = 0 }

    /// La última que se quitó, por si fue sin querer: {titulo, detalle, entrega}.
    property var quitada: null
    function quitar(t) { if (ventana.enLaClase("quitar", { id: t.id })) quitada = { titulo: t.titulo, detalle: t.detalle || "", entrega: t.entrega || "" } }

    component Campo: TextField {
        Layout.fillWidth: true
        implicitHeight: 38
        leftPadding: 12; rightPadding: 12
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 14 }
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: parent.activeFocus ? Theme.accent : Theme.glassBorder }
        Accessible.name: placeholderText
    }
    // Lo que se está escribiendo no se pisa si llega un dato nuevo.
    component Guardado: Campo {
        property string valor: ""
        property string clave: ""
        text: valor
        onValorChanged: if (!activeFocus) text = valor
        onEditingFinished: if (text !== valor) raiz.ventana.enLaClase("clase", { [clave]: text })
    }

    Guardado { clave: "tema"; valor: raiz.clase.tema || ""; placeholderText: qsTr("Tema: la célula") }
    Guardado { clave: "objetivo"; valor: raiz.clase.objetivo || ""; placeholderText: qsTr("Qué van a saber al terminar") }

    Text { Layout.fillWidth: true; Layout.topMargin: 6; text: qsTr("Tarea"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 60
        clip: true
        contentHeight: lista.height
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: lista
            width: parent.width
            spacing: 6
            Text { visible: raiz.tareas.length === 0; width: parent.width; wrapMode: Text.WordWrap; text: qsTr("No hay tarea. Lo que agregues lo ve el curso en la página de la clase.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            Repeater {
                model: raiz.tareas
                delegate: Rectangle {
                    id: tarea
                    required property var modelData
                    width: lista.width
                    height: cuerpo.implicitHeight + 16
                    radius: Theme.redondeo(12)
                    color: Theme.velo(0.05)
                    RowLayout {
                        id: cuerpo
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                        spacing: 8
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: tarea.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                            Text { Layout.fillWidth: true; visible: text !== ""; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: tarea.modelData.detalle || ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: !!tarea.modelData.entrega; text: qsTr("Para el %1").arg(raiz.fecha(tarea.modelData.entrega || "")); color: Theme.textDim; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                        }
                        GlassButton { compact: true; text: qsTr("Corregir"); onClicked: raiz.corregir(tarea.modelData) }
                        GlassButton { compact: true; text: qsTr("Quitar"); onClicked: { if (raiz.corrigiendo === tarea.modelData.id) raiz.soltar(); raiz.quitar(tarea.modelData) } }
                    }
                }
            }
        }
    }
    RowLayout {
        visible: raiz.quitada !== null
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: raiz.quitada ? qsTr("Quitada: %1").arg(raiz.quitada.titulo) : ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        GlassButton { compact: true; text: qsTr("Volver a ponerla"); onClicked: if (raiz.ventana.enLaClase("tarea", raiz.quitada)) raiz.quitada = null }
    }
    Campo { id: titulo; objectName: "tareaTitulo"; placeholderText: qsTr("Dibujar una célula y poner los nombres"); onAccepted: raiz.agregar() }
    Campo { id: detalle; placeholderText: qsTr("Qué hay que llevar, páginas… (si hace falta)"); onAccepted: raiz.agregar() }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Text { text: qsTr("Para el"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        ComboBox { id: entrega; Layout.fillWidth: true; displayText: currentIndex >= 0 ? currentText : raiz.fecha(raiz.vieja); model: raiz.dias.map(d => d.texto); font { family: Theme.font; pixelSize: 14 } Accessible.name: qsTr("Fecha de entrega") }
        GlassButton { active: true; text: raiz.corrigiendo !== "" ? qsTr("Guardar") : qsTr("Agregar"); enabled: titulo.text.trim() !== ""; onClicked: raiz.agregar() }
        GlassButton { visible: raiz.corrigiendo !== ""; text: qsTr("Cancelar"); onClicked: raiz.soltar() }
    }
}

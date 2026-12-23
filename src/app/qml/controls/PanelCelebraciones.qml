// Las celebraciones guardadas y, primero, lo de todas las semanas: repetir la última con la fecha que
// viene. Lo demás (renombrar, borrar, la papelera) sigue en PanelConfiguraciones, que se abre de acá.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Flickable {
    id: pc
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property var cf: Studio.configuraciones
    /// La última primero: es la que casi siempre se busca.
    readonly property var guardadas: Array.from(cf ? cf.lista : []).sort((a, b) => (b.creada_ms || 0) - (a.creada_ms || 0))
    readonly property string activa: cf ? cf.activa : ""
    readonly property var copia: cf && cf.copia ? cf.copia : ({})
    readonly property bool copiando: !!copia.nombre
    readonly property bool saleAlgo: Studio.aire.transmitiendo || Studio.aire.recording || Studio.aire.reconnecting
    property string desde: ""
    readonly property string origen: desde || activa
    property string error: ""

    VivoSemanal { id: vivo; Component.onCompleted: pc.proponer() }
    /// La fecha que sigue: la del horario de siempre o, sin horario, dentro de una semana.
    property date cuando: new Date()
    function proponer() {
        const base = vivo.tipo === "semana" && vivo.nombre !== "" ? vivo.proxima() : null
        const d = base || new Date(Date.now() + 7 * 86400000)
        cuando = d
        const n = (vivo.tipo === "semana" ? vivo.nombre.trim() : "") || origen.replace(/\s+\d{1,2}-\d{1,2}(-\d{4})?(\s*\(\d+\))?$/, "") || qsTr("Celebración")
        const usados = guardadas.map(x => x.nombre), con = n + " " + Qt.formatDate(d, "dd-MM")
        let libre = con
        for (let i = 2; usados.includes(libre); ++i) libre = con + " (" + i + ")"
        nombre.text = libre
    }
    function dos(n) { return String(n).padStart(2, "0") }
    function repetir() {
        const n = nombre.text.trim()
        error = ""
        const nota = { proyecto: n, nombre: n, fecha: Qt.formatDate(cuando, "yyyy-MM-dd"),
                       inicio: vivo.tipo === "semana" && vivo.nombre !== "" ? dos(vivo.hora) + ":" + dos(vivo.minuto) : "" }
        const de = desde === "" || desde === activa ? "actual" : desde
        Studio.uiGuardar("equipo.iglesias.repetida", JSON.stringify(nota))
        // `repetirUi` no se lleva las grabaciones de la anterior; donde no está, la copia es completa.
        const bien = cf.repetirUi ? cf.repetirUi(n, de) : cf.nuevoEventoUi(n, de, true)
        if (!bien) { Studio.uiGuardar("equipo.iglesias.repetida", ""); error = qsTr("No se pudo repetir. Probá con otro nombre.") }
    }

    component Dicho: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 14 } }

    ColumnLayout {
        id: hoja
        x: 14; y: 14
        width: pc.width - 28
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: repite.implicitHeight + 32; radius: Theme.redondeo(14)
            color: Theme.velo(0.06)
            ColumnLayout {
                id: repite
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                spacing: 8
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTr("Repetir para el %1").arg(pc.cuando.toLocaleDateString(Qt.locale(), qsTr("dddd d 'de' MMMM")))
                    color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
                }
                Dicho { text: qsTr("Quedan los cantos, las cámaras y el orden de «%1», desde el principio. Después cambiás las lecturas.").arg(pc.origen) }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    TextField {
                        id: nombre
                        Layout.fillWidth: true
                        font { family: Theme.font; pixelSize: 16 }
                        Accessible.name: qsTr("Nombre de la celebración")
                        placeholderText: qsTr("Nombre de la celebración")
                    }
                    GlassButton {
                        active: true; letra: 15; implicitHeight: 44
                        text: pc.copiando ? qsTr("Copiando…") : qsTr("Repetir y abrir")
                        enabled: nombre.text.trim() !== "" && !pc.saleAlgo && !pc.copiando
                        onClicked: pc.repetir()
                    }
                }
                Dicho { visible: pc.saleAlgo; color: Theme.warn; text: qsTr("Está saliendo o se está grabando: terminá eso primero, porque el programa se vuelve a abrir.") }
                Dicho { visible: pc.error !== ""; color: Theme.warn; text: pc.error }
            }
        }

        Text {
            Layout.fillWidth: true; Layout.topMargin: 8
            text: qsTr("Guardadas")
            color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
        }
        Repeater {
            model: pc.guardadas
            delegate: Rectangle {
                id: una
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 56; radius: Theme.redondeo(12)
                color: Theme.velo(modelData.activa ? 0.10 : 0.04)
                RowLayout {
                    anchors { fill: parent; leftMargin: 14; rightMargin: 10 }
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 1
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.modelData.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""
                            text: una.modelData.activa ? qsTr("La que está abierta")
                                  : una.modelData.creada_ms > 0 ? new Date(una.modelData.creada_ms).toLocaleDateString(Qt.locale(), Locale.ShortFormat) : ""
                            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                        }
                    }
                    GlassButton {
                        text: qsTr("Repetir esta"); visible: una.modelData.nombre !== pc.origen
                        onClicked: { pc.desde = una.modelData.nombre; pc.proponer(); pc.contentY = 0 }
                    }
                    GlassButton {
                        text: qsTr("Abrir"); visible: !una.modelData.activa; enabled: !pc.saleAlgo && !pc.copiando
                        onClicked: ApplicationWindow.window.confirm({
                            title: qsTr("¿Abrir «%1»?").arg(una.modelData.nombre),
                            text: qsTr("El programa se cierra y se vuelve a abrir con ella. Lo que hiciste en esta queda guardado."),
                            accept: qsTr("Abrir"), reject: qsTr("Cancelar"),
                            action: () => pc.cf.cambiarUi(una.modelData.nombre) })
                    }
                }
            }
        }
        GlassButton {
            Layout.topMargin: 6
            text: todo.active ? qsTr("Ocultar") : qsTr("Renombrar, borrar o recuperar")
            onClicked: todo.active = !todo.active
        }
        Loader { id: todo; Layout.fillWidth: true; active: false; visible: active; source: "PanelConfiguraciones.qml" }
    }
}

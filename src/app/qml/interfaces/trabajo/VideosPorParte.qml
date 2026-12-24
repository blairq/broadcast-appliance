// La grabación, separada en un video por tema (assets/plugins/videos-por-parte). El plugin se instala y se
// prende solo la primera vez que se pide, y se apaga al irse: si nadie lo usa, no corre.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property string plugin: "videos-por-parte"
    /// Los temas, si no son los del orden del día: [{titulo, expediente, desde_ms, hasta_ms}].
    property var partes: null
    /// Lo que se lee antes de separar, si las partes no son temas de una sesión.
    property string alGrabar: qsTr("Cuando dejes de grabar, acá se separa la grabación en un video por tema.")
    property string sinPartes: qsTr("Todavía no se trató ningún tema. Cada uno queda con su hora al ponerlo en tratamiento.")
    property string explicacion: qsTr("Un archivo por cada tema tratado, con su número y su título. Lo reservado y los cuartos intermedios quedan afuera, y la grabación entera no se toca.")
    readonly property var pl: Studio.plugins
    readonly property var mio: pl ? Array.from(pl.lista).find(p => p.id === plugin) || null : null
    readonly property var trabajo: (pl && pl.valores[plugin] || {}).trabajo || ({ fase: "nada", videos: [], descartadas: [] })
    readonly property bool corre: !!mio && mio.estado === "corriendo"
    readonly property bool separando: esperando || trabajo.fase === "separando"
    readonly property int temas: partes ? partes.length : Array.from(Studio.ordenDelDia ? Studio.ordenDelDia.puntos : []).filter(p => (p.inicio_ms || 0) > 0).length
    property bool esperando: false
    property string falla: ""

    function separar() {
        falla = ""
        if (!mio && !pl.copiarEjemplo(plugin, plugin)) return
        esperando = true
        tope.restart()
        if (corre) pedir(); else pl.prender(plugin, true)
    }
    function pedir() {
        const a = { idioma: Qt.locale().name.slice(0, 2), antes_s: margen.value, despues_s: margen.value }
        if (partes) a.partes = partes
        pl.controlUi(plugin, "cortar", JSON.stringify(a))
    }
    function porQue(v) {
        return v.motivo === "reservada" ? qsTr("Se trató en reserva: no lleva video")
             : v.motivo === "sin_grabacion" ? qsTr("En ese momento no se estaba grabando")
             : qsTr("No se pudo separar")
    }
    function porQueNo(d) {
        return d.motivo === "grabando" ? qsTr("Una grabación todavía no terminó.")
             : d.motivo === "no_esta" ? qsTr("Una grabación ya no está en su carpeta.")
             : qsTr("Una grabación se pausó o quedó incompleta: no se puede saber qué momento es cada uno, así que no se usó.")
    }
    onCorreChanged: if (corre && esperando) pedir()
    Component.onDestruction: if (corre && !separando) pl.prender(plugin, false)
    Timer { id: tope; interval: 40000; onTriggered: if (raiz.esperando) { raiz.esperando = false; raiz.falla = qsTr("No arrancó. Probá de nuevo.") } }
    Connections {
        target: raiz.pl
        function onRespuesta(id, control, texto, ok) {
            if (id !== raiz.plugin || control !== "cortar") return
            raiz.esperando = false
            raiz.falla = ok ? "" : texto.replace(/^\w+Error: /, "")
        }
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: Studio.aire.recording ? raiz.alGrabar
            : raiz.separando ? (raiz.trabajo.texto || qsTr("Preparando…"))
            : raiz.trabajo.fase === "listo" || raiz.trabajo.fase === "cancelado" ? raiz.trabajo.texto
            : raiz.temas === 0 ? raiz.sinPartes
            : raiz.explicacion
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Text {
        visible: text !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.falla
        color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    Rectangle {
        visible: raiz.separando
        Layout.fillWidth: true
        implicitHeight: 8; radius: Theme.redondeo(4); color: Theme.velo(0.1)
        Accessible.role: Accessible.ProgressBar; Accessible.name: qsTr("Separando los videos")
        Rectangle { width: parent.width * Math.max(0.03, raiz.trabajo.avance || 0); height: parent.height; radius: parent.radius; color: Theme.accent }
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: count > 0 ? 60 : 0
        clip: true; spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.trabajo.videos || []
        delegate: RowLayout {
            id: fila
            required property var modelData
            width: ListView.view.width
            spacing: 10
            Text { Layout.alignment: Qt.AlignTop; Layout.preferredWidth: 22; text: fila.modelData.n; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                Text { visible: !fila.modelData.archivo; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.porQue(fila.modelData); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
            Text { visible: !!fila.modelData.archivo; text: Math.floor(fila.modelData.segundos / 60) + ":" + String(fila.modelData.segundos % 60).padStart(2, "0")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
    }
    Repeater {
        model: Array.from(new Set(Array.from(raiz.trabajo.descartadas || []).map(d => raiz.porQueNo(d))))
        delegate: Text {
            required property string modelData
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: modelData; color: Theme.warn; font { family: Theme.font; pixelSize: 13 }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.temas > 0 && !raiz.separando && !Studio.aire.recording
        spacing: 8
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Segundos de más al principio y al final"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        SpinBox { id: margen; from: 0; to: 30; value: 2; Accessible.name: qsTr("Segundos de más al principio y al final") }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton {
            visible: !raiz.separando
            enabled: raiz.temas > 0 && !Studio.aire.recording && !!raiz.pl
            active: enabled && raiz.trabajo.fase !== "listo"
            text: raiz.trabajo.fase === "listo" ? qsTr("Separar otra vez") : raiz.temas > 1 ? qsTr("Separar en %1 videos").arg(raiz.temas) : qsTr("Separar los videos")
            onClicked: raiz.separar()
        }
        GlassButton { visible: raiz.trabajo.fase === "separando"; text: qsTr("Cancelar"); onClicked: raiz.pl.controlUi(raiz.plugin, "cancelar", "{}") }
        GlassButton { visible: !raiz.separando && !!raiz.trabajo.carpeta; active: true; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally("file://" + (raiz.trabajo.carpeta[0] === "/" ? "" : "/") + raiz.trabajo.carpeta.replace(/\\/g, "/")) }
    }
}

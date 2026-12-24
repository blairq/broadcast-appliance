// Un momento, antes de hacer su recorte: se mira tal como quedó grabado, se le corre el principio o el
// final, y de acá sale lo que se publica (el recorte a YouTube, la mención para la marca).
//
// La grabación está en tramos de unos minutos: en cuál cae y desde qué segundo lo dice el complemento
// «recortes» (control «ubicar»), que es quien después lo corta. Un momento puede empezar en uno y
// terminar en el que sigue.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import BA
import "../../controls"

Popup {
    id: ver
    required property var ventana
    property string cual: ""
    readonly property var m: Studio.oficio.vista.privado.momentos.find(x => x.id === cual) || null
    readonly property var va: ventana.avance.mencion && ventana.avance.mencion.id === cual ? ventana.avance.mencion : ({})
    readonly property string recorte: m ? ventana.recorteDe(m) : ""
    readonly property bool falta: !!m && m.cuidado === true && m.revisado !== true
    property var partes: []
    property int parte: 0
    property string motivo: ""
    /// No se pudo mostrar acá y se abrió con el reproductor de la computadora.
    property bool afuera: false
    readonly property string pedazo: m ? m.desdeSeg + "+" + m.dura : ""

    function abrir(id) { cual = id; open() }
    function pedir() {
        reproductor.stop()
        partes = []
        motivo = ""
        afuera = false
        if (visible && m) ventana.pedirle("ubicar", { momento: m })
    }
    onPedazoChanged: Qt.callLater(pedir)
    onOpened: pedir()
    onClosed: { reproductor.stop(); partes = [] }
    onMChanged: if (!m) close()
    function correr(antes, despues) {
        const desde = Math.max(0, m.desdeSeg + antes)
        ventana.anotar("momento", { id: m.id, desdeSeg: desde, dura: m.dura + (m.desdeSeg - desde) + despues })
    }
    function mirar(n) {
        parte = n
        const u = ventana.url(partes[n].archivo)
        if (String(reproductor.source) === u) ubicarse(); else reproductor.source = u
    }
    function ubicarse() { reproductor.position = partes[parte].desde * 1000; reproductor.play() }
    Connections {
        target: ver.ventana.plugins
        ignoreUnknownSignals: true
        function onRespuesta(id, control, texto, ok) {
            if (id !== "recortes" || control !== "ubicar" || !ver.visible) return
            if (!ok) { ver.motivo = texto; return }
            const r = JSON.parse(texto)
            if (r.id !== ver.cual) return
            ver.motivo = r.motivo ? ver.ventana.porMotivo(r.motivo) : ""
            ver.partes = r.partes
            if (r.partes.length > 0) ver.mirar(0)
        }
    }
    MediaPlayer {
        id: reproductor
        videoOutput: imagen
        audioOutput: AudioOutput { volume: 0.8 }
        onMediaStatusChanged: if (mediaStatus === MediaPlayer.LoadedMedia && ver.partes.length > 0) ver.ubicarse()
        onPositionChanged: {
            const p = ver.partes[ver.parte]
            if (!p || playbackState !== MediaPlayer.PlayingState || reproductor.position < p.hasta * 1000) return
            if (ver.parte + 1 < ver.partes.length) ver.mirar(ver.parte + 1); else pause()
        }
        onErrorOccurred: (e, texto) => ver.motivo = texto
    }

    modal: true; focus: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 60 : 900, 960)
    height: Math.min(parent ? parent.height - 60 : 640, 720)
    padding: 18
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.bg; radius: Theme.redondeo(18); border.color: Theme.glassBorder }

    component Nota: Text {
        Layout.fillWidth: true; Layout.preferredWidth: 10
        wrapMode: Text.WordWrap; textFormat: Text.PlainText
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                text: ver.m ? ver.m.titulo : ""
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
            }
            Text { text: ver.m ? qsTr("%1, dura %2 s").arg(Theme.mmss(ver.m.desdeSeg)).arg(ver.m.dura) : ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { text: "✕"; Accessible.name: qsTr("Cerrar"); onClicked: ver.close() }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 120
            color: Theme.cajaDeVideo
            VideoOutput { id: imagen; anchors.fill: parent; fillMode: VideoOutput.PreserveAspectFit }
            Text {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 20 }
                visible: ver.partes.length === 0 || ver.motivo !== ""
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: ver.motivo !== "" ? qsTr("No se puede mostrar: %1.").arg(ver.motivo) : qsTr("Buscándolo en la grabación…")
                color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 16 }
            }
            MouseArea {
                anchors.fill: parent
                enabled: ver.partes.length > 0
                Accessible.role: Accessible.Button; Accessible.name: qsTr("Pausar o seguir")
                onClicked: if (reproductor.playbackState === MediaPlayer.PlayingState) reproductor.pause(); else reproductor.play()
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Desde el principio"); enabled: ver.partes.length > 0; onClicked: ver.mirar(0) }
            GlassButton { text: qsTr("Empieza 5 s antes"); enabled: !!ver.m && ver.m.desdeSeg > 0; onClicked: ver.correr(-5, 0) }
            GlassButton { text: qsTr("Empieza 5 s después"); enabled: !!ver.m && ver.m.dura > 8; onClicked: ver.correr(5, 0) }
            GlassButton { text: qsTr("Termina 5 s antes"); enabled: !!ver.m && ver.m.dura > 8; onClicked: ver.correr(0, -5) }
            GlassButton { text: qsTr("Termina 5 s después"); onClicked: ver.correr(0, 5) }
        }
        Nota {
            visible: ver.falta
            text: ver.m && ver.m.caras ? qsTr("En el vivo las caras salieron tapadas; en este pedazo se ven, y en el recorte también.") : qsTr("Cerca de acá tapaste la pantalla. Lo que se vio justo antes está en este pedazo: miralo entero antes de decir que sí.")
            color: Theme.text
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton {
                visible: ver.motivo !== "" && ver.partes.length > 0
                text: qsTr("Abrirlo con otro reproductor")
                onClicked: { ver.afuera = true; for (const p of ver.partes) Qt.openUrlExternally(ver.ventana.url(p.archivo)) }
            }
            GlassButton {
                visible: ver.falta
                active: true; activeColor: Theme.warn
                enabled: ver.partes.length > 0 && (ver.motivo === "" || ver.afuera)
                text: qsTr("Lo miré, se puede publicar")
                onClicked: ver.ventana.anotar("momento", { id: ver.cual, revisado: true })
            }
            GlassButton {
                visible: !ver.falta && ver.recorte === ""
                active: true
                enabled: !ver.ventana.recortando
                text: ver.ventana.recortando ? qsTr("Cortando…") : qsTr("Hacer los recortes verticales")
                onClicked: ver.ventana.recortar()
            }
            GlassButton {
                visible: !ver.falta && ver.recorte !== "" && !!ver.ventana.yt && !(ver.m && ver.m.subido)
                active: true
                enabled: !ver.ventana.subida
                text: !ver.ventana.subida ? qsTr("Subir a YouTube (privado)") : ver.ventana.subida.path === ver.recorte ? qsTr("Subiendo: %1%").arg(ver.ventana.subidaParte) : qsTr("Hay otra subida en curso")
                onClicked: ver.ventana.subir(ver.m)
            }
            GlassButton { visible: !!ver.m && !!ver.m.subido; active: true; text: qsTr("Verlo en YouTube"); onClicked: Qt.openUrlExternally(ver.m.subido) }
            GlassButton { visible: ver.recorte !== ""; text: qsTr("Abrir el recorte"); onClicked: Qt.openUrlExternally(ver.ventana.url(ver.recorte)) }
            // La mención entera y apaisada, tal como salió: es lo que pide la marca.
            GlassButton {
                visible: !ver.falta && !!ver.m && ver.m.mencion === true
                enabled: ver.va.estado !== "cortando" && !ver.ventana.recortando
                text: ver.va.estado === "cortando" ? qsTr("Cortando…") : ver.va.ruta ? qsTr("Abrir el de la marca") : qsTr("Para la marca")
                onClicked: if (ver.va.ruta) Qt.openUrlExternally(ver.ventana.url(ver.va.ruta)); else ver.ventana.pedirle("mencion", { momento: ver.m })
            }
        }
        Nota { visible: ver.va.estado === "error"; text: qsTr("No salió el de la marca: %1.").arg(ver.ventana.porMotivo(ver.va.motivo)) }
    }
}

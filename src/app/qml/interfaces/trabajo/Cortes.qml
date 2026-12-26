// El video de cada charla: se separa de la grabación del día donde la agenda anotó que empezó y
// terminó, se sube y se pega su enlace, que sale en la página.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cortador: Studio.cortador
    readonly property var yt: Studio.modulos.prendidos.youtube && Studio.youtube.loggedIn ? Studio.youtube : null
    readonly property bool subiendo: !!yt && yt.upload.path !== undefined
    property string quienLoVe: "unlisted"
    property var porSubir: []  ///< ids, en orden: YouTube recibe de a uno
    property string subida: "" ///< la que se está subiendo
    readonly property var subibles: charlas.filter(c => c.publicarVideo && c.video === "" && c.id !== subida
                                                        && !porSubir.includes(c.id) && trabajo(c.id).estado === "listo")
    function comoSeLlama(c) { return c.quien ? c.titulo + " - " + c.quien : c.titulo }
    function subir(ids) { porSubir = porSubir.concat(ids); seguirSubiendo() }
    function seguirSubiendo() {
        if (!yt || subiendo) return
        const c = charlas.find(x => x.id === porSubir[0])
        porSubir = porSubir.slice(1)
        subida = c ? c.id : ""
        if (c) yt.uploadRecording(trabajo(c.id).ruta, comoSeLlama(c).slice(0, 100), c.resumen, quienLoVe)
    }
    Connections {
        target: raiz.yt
        ignoreUnknownSignals: true
        function onVideoSubido(ruta, enlace) {
            const c = raiz.charlas.find(x => raiz.trabajo(x.id).ruta === ruta)
            if (c) Studio.oficio.hacer("cambiar", { id: c.id, video: enlace })
        }
        function onUploadChanged() { if (!raiz.subiendo) Qt.callLater(raiz.seguirSubiendo) }
    }
    readonly property var charlas: ((Studio.oficio.vista.privado || {}).charlas || []).filter(c => c.estado === "hecho" && c.tipo !== "pausa")
    readonly property var separables: charlas.filter(c => c.grabaArchivo !== "")
    readonly property var pendientes: separables.filter(c => !["listo", "espera", "cortando"].includes(trabajo(c.id).estado))
    // Lo que se separó otro día queda anotado en su charla: el cortador empieza vacío cada vez.
    function trabajo(id) {
        const t = cortador.trabajos[id]
        if (t && t.estado) return t
        const c = charlas.find(x => x.id === id)
        return c && c.separado ? { estado: "listo", ruta: c.separado, error: "" } : { estado: "", ruta: "", error: "" }
    }
    function anotarSeparados() {
        for (const c of charlas) {
            const t = cortador.trabajos[c.id]
            if (t && t.estado === "listo" && t.ruta !== c.separado) Studio.oficio.hacer("cambiar", { id: c.id, separado: t.ruta, sinDeshacer: true })
        }
    }
    Connections { target: raiz.cortador; ignoreUnknownSignals: true; function onCambio() { Qt.callLater(raiz.anotarSeparados) } }
    Component.onCompleted: { cortador.recordar(separables); anotarSeparados() }
    function carpetaDe(ruta) {
        const d = ruta.split("\\").join("/").split("/").slice(0, -1).join("/")
        return (d[0] === "/" ? "file://" : "file:///") + d.split("/").map(encodeURIComponent).join("/").replace("%3A", ":")
    }
    /// La de las grabaciones: ahí están la del día y, en «Charlas», las separadas.
    readonly property string carpeta: { const c = charlas.find(x => x.grabaArchivo !== ""); return c ? carpetaDe(c.grabaArchivo) : "" }
    readonly property var capitulos: Array.from((Studio.oficio.vista.privado || {}).capitulos || [])
    function diaLargo(dia) { return new Date(dia + "T12:00:00").toLocaleDateString(Qt.locale(), qsTr("dddd d 'de' MMMM")) }
    function separar(c) {
        const e = cortador.cortar(c.id, c.grabaArchivo, c.grabaDesdeSeg, c.grabaHastaSeg, comoSeLlama(c))
        if (e) Studio.notify(e, "error")
        return !e
    }

    Vacio {
        visible: raiz.charlas.length === 0
        texto: qsTr("Cuando termines una charla en la agenda, aparece acá para separar su video de la grabación.")
    }
    Text {
        visible: Studio.aire.recording && raiz.charlas.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Dejá de grabar para poder separar los videos.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    RowLayout {
        Layout.fillHeight: false
        visible: raiz.charlas.length > 0
        spacing: 8
        GlassButton { text: qsTr("Separar todas"); active: enabled; enabled: !Studio.aire.recording && raiz.pendientes.length > 0
                      onClicked: { for (const c of raiz.pendientes) if (!raiz.separar(c)) break } }
        GlassButton { visible: raiz.carpeta !== ""; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally(raiz.carpeta) }
        GlassButton { visible: raiz.cortador.ocupado; text: qsTr("Cancelar"); onClicked: raiz.cortador.cancelar() }
    }
    Flow {
        visible: !!raiz.yt && raiz.charlas.some(c => raiz.trabajo(c.id).estado === "listo")
        Layout.fillWidth: true
        spacing: 6
        GlassButton { compact: true; text: qsTr("Subir a YouTube las que tienen permiso"); active: enabled; enabled: raiz.subibles.length > 0
                      onClicked: raiz.subir(raiz.subibles.map(c => c.id)) }
        Repeater {
            model: [ { v: "private", t: qsTr("Privado") }, { v: "unlisted", t: qsTr("Solo con el enlace") }, { v: "public", t: qsTr("Público") } ]
            delegate: GlassButton { required property var modelData; compact: true; text: modelData.t
                                    active: raiz.quienLoVe === modelData.v; activeColor: Theme.destacado; onClicked: raiz.quienLoVe = modelData.v }
        }
    }
    // Los capítulos de cada video: el del vivo se cuenta desde que empezó la transmisión, y el de la grabación,
    // desde que se empezó a grabar.
    Repeater {
        model: raiz.capitulos
        delegate: RowLayout {
            id: cap
            required property var modelData
            readonly property string cual: (modelData.de === "vivo" ? qsTr("Capítulos del vivo del %1") : qsTr("Capítulos de la grabación del %1")).arg(raiz.diaLargo(modelData.dia))
                                           + (modelData.n > 1 ? " (" + modelData.n + ")" : "")
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: cap.cual; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                Text { visible: !cap.modelData.texto; Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: qsTr("Todavía no alcanzan: YouTube pide al menos tres, y hay %1.").arg(cap.modelData.marcas); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
            GlassButton { visible: !!cap.modelData.texto; compact: true; text: qsTr("Copiar"); Accessible.name: qsTr("Copiar: %1").arg(cap.cual)
                          onClicked: { Studio.copiar(cap.modelData.texto); Studio.notify(qsTr("Copiados: pegalos en la descripción de ese video."), "ok") } }
        }
    }
    Repeater {
        model: raiz.charlas
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property var t: raiz.trabajo(modelData.id)
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24
            radius: Theme.redondeo(14)
            color: Theme.velo(0.04)
            border.color: Theme.glassBorder
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: una.modelData.titulo; textFormat: Text.PlainText
                               color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: una.modelData.grabaArchivo === "" ? qsTr("No se grabó")
                                  : una.t.estado === "error" ? una.t.error
                                  : una.t.estado === "espera" ? qsTr("En la fila")
                                  : una.t.estado === "cortando" ? qsTr("Separando…")
                                  : una.modelData.id === raiz.subida && raiz.subiendo
                                    ? qsTr("Subiendo, %1 %").arg(Math.round(100 * (raiz.yt.upload.sent || 0) / Math.max(1, raiz.yt.upload.total || 1)))
                                  : raiz.porSubir.includes(una.modelData.id) ? qsTr("En la fila para subir")
                                  : una.t.estado === "listo" && !una.modelData.publicarVideo ? qsTr("Listo, sin permiso para publicarlo: %1").arg(una.t.ruta.split("/").pop())
                                  : una.t.estado === "listo" ? qsTr("Listo: %1").arg(una.t.ruta.split("/").pop())
                                  : una.modelData.grabaHastaSeg > 0 ? qsTr("De %1 a %2 de la grabación").arg(Theme.mmss(una.modelData.grabaDesdeSeg)).arg(Theme.mmss(una.modelData.grabaHastaSeg))
                                  : qsTr("Desde %1 hasta el final de la grabación").arg(Theme.mmss(una.modelData.grabaDesdeSeg))
                            color: una.t.estado === "error" ? Theme.live : una.t.estado === "listo" ? Theme.ok : Theme.textDim
                            font { family: Theme.font; pixelSize: 13 }
                        }
                    }
                    GlassButton {
                        visible: una.modelData.grabaArchivo !== "" && una.t.estado !== "listo"
                        compact: true
                        enabled: !Studio.aire.recording && una.t.estado !== "espera" && una.t.estado !== "cortando"
                        text: una.t.estado === "error" ? qsTr("Probar de nuevo") : qsTr("Separar")
                        onClicked: raiz.separar(una.modelData)
                    }
                }
                Text {
                    visible: una.modelData.partida === true
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTr("Quedó en dos grabaciones: acá se separa el primer pedazo, hasta el final de esa grabación. El resto está al principio de la grabación siguiente.")
                    color: Theme.warn; font { family: Theme.font; pixelSize: 13 }
                }
                Text {
                    // Se transmitió otra sala en el medio: ese rato está en su video.
                    visible: Array.isArray(una.modelData.otraSala) && una.modelData.otraSala.length === 2
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: visible ? qsTr("En el medio tiene lo de otra sala, de %1 a %2 de la grabación: recortalo antes de publicarlo.").arg(Theme.mmss(una.modelData.otraSala[0])).arg(Theme.mmss(una.modelData.otraSala[1])) : ""
                    color: Theme.warn; font { family: Theme.font; pixelSize: 13 }
                }
                Text {
                    visible: !una.modelData.publicarVideo
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTr("No sale en la página: no dio permiso. Si lo da, marcalo en su ficha, en «Preparar».")
                    color: Theme.warn; font { family: Theme.font; pixelSize: 13 }
                }
                TextField {
                    id: enlace
                    visible: una.modelData.publicarVideo === true
                    Layout.fillWidth: true
                    text: una.modelData.video
                    placeholderText: qsTr("Pegá acá el enlace cuando lo subas: sale en la página")
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 13 }
                    Accessible.name: qsTr("Enlace al video de %1").arg(una.modelData.titulo)
                    onEditingFinished: if (text.trim() !== una.modelData.video) { const e = Studio.oficio.hacer("cambiar", { id: una.modelData.id, video: text.trim() }); if (e) Studio.notify(e, "error") }
                }
            }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

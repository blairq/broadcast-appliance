// Terminar la clase y lo que viene después: la grabación guardada, con sus temas, y lo que hay que mandar. Cada renglón es una
// cosa para una persona: el que faltó, preceptoría, la familia.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var aire: Studio.aire
    readonly property var ventana: Window.window
    readonly property var privado: (ventana && ventana.clase || {}).privado || ({})
    readonly property var publicos: Array.from(Studio.documentos.lista).filter(d => d.publico !== false)
    readonly property bool sigue: aire.recording || (!!ventana && ventana.enMarcha)

    // El video de hoy: el del último tema que se grabó.
    readonly property string video: cortes.length > 0 ? cortes[cortes.length - 1].archivo : ""
    /// Tapado de punta a punta; ante la duda, no. Es el de la última grabación (cada corte trae el suyo).
    readonly property bool grabaTapado: cortes.length > 0 ? cortes[cortes.length - 1].tapado === true : raiz.privado.videoTapado === true
    /// Los que se grabaron desde que se abrió la clase, para el enlace del vivo.
    readonly property string vivo: {
        const v = Array.from(((Studio.evento.webVm.web || {}).sitio || {}).vivos || []).find(x => /youtu/.test(x.url || ""))
        return v ? v.url : ""
    }

    /// «0:00 Repaso», un tema por renglón: YouTube arma los capítulos con eso.
    readonly property string temas: privado.temas || ""

    // Un archivo por tema: el que faltó recibe solo el que se perdió.
    readonly property var cortador: Studio.cortador || null
    readonly property var cortes: privado.cortes || []
    function estado(c) { return cortador && cortador.trabajos[c.id] || ({ estado: "", ruta: "", error: "" }) }
    readonly property var listos: cortes.filter(c => estado(c).estado === "listo")
    readonly property var pendientes: cortes.filter(c => !["listo", "espera", "cortando"].includes(estado(c).estado))
    readonly property string fallo: cortes.map(c => estado(c).error || "").find(e => e !== "") || ""
    /// Cada video dice lo suyo: si la clase se grabó en dos partes, una puede tener las caras a la vista.
    readonly property var conCaras: cortes.filter(c => c.tapado !== true)
    function separar() {
        for (const c of pendientes) {
            const e = cortador.cortar(c.id, c.archivo, c.desdeSeg, c.hastaSeg, c.titulo, qsTr("Temas"))
            if (e) { Studio.notify(e, "error"); return }
        }
    }
    function verCarpeta(archivo) {
        const r = archivo.replace(/\\/g, "/")
        Qt.openUrlExternally((r.startsWith("/") ? "file://" : "file:///") + r.substring(0, r.lastIndexOf("/")))
    }

    component Tarea: Rectangle {
        id: tarea
        property string titulo: ""
        property string detalle: ""
        property string boton: ""
        property bool principal: false
        property bool puede: true
        signal tocado()
        Layout.fillWidth: true
        implicitHeight: cuerpo.implicitHeight + 24
        radius: Theme.redondeo(14)
        color: Theme.velo(0.05)
        ColumnLayout {
            id: cuerpo
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
            spacing: 6
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: tarea.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: tarea.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { visible: tarea.boton !== ""; enabled: tarea.puede; active: tarea.principal; text: tarea.boton; onClicked: tarea.tocado() }
        }
    }

    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 200
        clip: true
        contentHeight: todo.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: todo
            width: parent.width
            spacing: 10
            Tarea {
                visible: raiz.sigue
                titulo: raiz.aire.recording ? qsTr("La clase sigue y se está grabando: %1").arg(Theme.cronometro(raiz.aire.grabaDesdeMs, Reloj.ahora)) : qsTr("La clase sigue")
                detalle: qsTr("Al terminar se deja de grabar y la página del curso dice que la clase terminó.")
                boton: qsTr("Terminar la clase")
                principal: true
                onTocado: raiz.ventana.terminarClase()
            }
            Tarea {
                visible: !raiz.sigue
                titulo: qsTr("El video de la clase")
                detalle: raiz.video === "" ? qsTr("Esta clase no se grabó.")
                       : qsTr("Es «%1» y está en esta computadora.").arg(raiz.video.replace(/\\/g, "/").split("/").pop())
                         + (raiz.grabaTapado ? " " + qsTr("Tiene las caras tapadas.") : " " + qsTr("Tiene caras a la vista, por lo menos en una parte: es para la escuela, no para subirlo."))
                boton: raiz.video !== "" ? qsTr("Abrir la carpeta") : ""
                principal: true
                onTocado: raiz.verCarpeta(raiz.video)
            }
            Tarea {
                titulo: qsTr("Para el que faltó")
                detalle: raiz.ventana.enlaceCurso !== "" ? qsTr("La página tiene los temas, la tarea y %n material. Funciona mientras esta computadora esté prendida y conectada.", "", raiz.publicos.length)
                                                         : qsTr("La página todavía no se puede abrir desde afuera. Prendelo en «Probar», en «Pueden entrar desde su casa».")
                boton: qsTr("Copiar el enlace de la clase"); puede: raiz.ventana.enlaceCurso !== ""
                onTocado: raiz.ventana.copiarEnlaceCurso()
            }
            Tarea {
                visible: raiz.temas !== ""
                titulo: qsTr("El video, por temas")
                detalle: raiz.temas.trim()
                boton: raiz.vivo !== "" ? qsTr("Copiar los minutos y el enlace del vivo") : qsTr("Copiar los minutos de cada tema")
                onTocado: { Studio.copiar(raiz.temas + (raiz.vivo !== "" ? "\n" + raiz.vivo : "")); Studio.notify(qsTr("Minutos copiados: pegalos en la descripción del video"), "ok") }
            }
            Tarea {
                visible: !!raiz.cortador && raiz.cortes.length > 0
                titulo: qsTr("Un video por tema")
                detalle: raiz.aire.recording ? qsTr("Dejá de grabar para poder separarlos.")
                       : raiz.cortador && raiz.cortador.ocupado ? qsTr("Separando: %1 de %2").arg(raiz.listos.length).arg(raiz.cortes.length)
                       : raiz.fallo !== "" ? raiz.fallo
                       : (raiz.pendientes.length === 0 ? qsTr("Listos los %n, en una carpeta al lado de la grabación. Mandale al que faltó solo el que se perdió.", "", raiz.listos.length)
                       : qsTr("Separa la grabación en un archivo por tema, para mandarle al que faltó solo el que se perdió. La grabación entera queda como está."))
                         + (raiz.conCaras.length > 0 && raiz.conCaras.length < raiz.cortes.length
                            ? " " + qsTr("Con caras a la vista: %1. Esos son para la escuela, no para subirlos.").arg(raiz.conCaras.map(c => c.titulo).join(", ")) : "")
                boton: raiz.pendientes.length > 0 ? qsTr("Separar los videos") : qsTr("Abrir la carpeta")
                puede: !raiz.aire.recording && !raiz.cortador.ocupado
                onTocado: raiz.pendientes.length > 0 ? raiz.separar() : raiz.verCarpeta(raiz.estado(raiz.listos[0]).ruta)
            }
            Tarea {
                visible: raiz.video !== "" || raiz.vivo !== ""
                titulo: qsTr("Si subís el video a YouTube")
                detalle: raiz.vivo !== "" ? qsTr("La clase ya salió por YouTube, como la vieron afuera: pasá ese enlace en lugar de subir la grabación.")
                       : raiz.grabaTapado ? qsTr("Subilo como «No listado»: lo ve solo quien tenga el enlace. Fijate antes que no se nombre a nadie sin permiso.")
                                          : qsTr("Esta grabación tiene las caras a la vista. Para poder subir la próxima, prendé «Taparlas también en la grabación» en «Si transmitís».")
                boton: raiz.vivo !== "" ? qsTr("Copiar el enlace del vivo") : raiz.grabaTapado ? qsTr("Abrir YouTube") : ""
                onTocado: if (raiz.vivo !== "") { Studio.copiar(raiz.vivo); Studio.notify(qsTr("Enlace del vivo copiado"), "ok") } else Qt.openUrlExternally("https://www.youtube.com/upload")
            }
        }
    }
}

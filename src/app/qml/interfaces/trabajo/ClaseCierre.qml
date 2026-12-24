// Terminó la clase: la grabación guardada, con sus temas, y lo que hay que mandar. Cada renglón es una
// cosa para una persona: el que faltó, preceptoría, la familia.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var aire: Studio.aire
    readonly property var direccion: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento : ({})
    readonly property string pagina: direccion.remoto || ""
    readonly property var publicos: Array.from(Studio.documentos.lista).filter(d => d.publico !== false)

    /// «0:00 Repaso», un tema por renglón: YouTube arma los capítulos con eso.
    readonly property string temas: ((Window.window && Window.window.clase || {}).privado || {}).temas || ""

    // Un archivo por tema: el que faltó recibe solo el que se perdió.
    readonly property var cortador: Studio.cortador || null
    readonly property var cortes: ((Window.window && Window.window.clase || {}).privado || {}).cortes || []
    function estado(c) { return cortador && cortador.trabajos[c.id] || ({ estado: "", ruta: "", error: "" }) }
    readonly property var listos: cortes.filter(c => estado(c).estado === "listo")
    readonly property var pendientes: cortes.filter(c => !["listo", "espera", "cortando"].includes(estado(c).estado))
    readonly property string fallo: cortes.map(c => estado(c).error || "").find(e => e !== "") || ""
    function separar() {
        for (const c of pendientes) {
            const e = cortador.cortar(c.id, c.archivo, c.desdeSeg, c.hastaSeg, c.titulo)
            if (e) { Studio.notify(e, "error"); return }
        }
    }
    function verCarpeta() {
        const r = estado(listos[0]).ruta.replace(/\\/g, "/")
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
                readonly property bool graba: raiz.aire.recording
                titulo: graba ? qsTr("Todavía se está grabando: %1").arg(Theme.cronometro(raiz.aire.grabaDesdeMs, Reloj.ahora)) : qsTr("La grabación")
                detalle: graba ? qsTr("Cuando termines de hablar, dejá de grabar. El video queda en esta computadora.")
                               : qsTr("No se está grabando. Los videos de esta clase quedan en su carpeta, en esta computadora.")
                boton: graba ? qsTr("Dejar de grabar") : ""
                principal: true
                onTocado: ApplicationWindow.window.pedirGrabar()
            }
            Tarea {
                titulo: qsTr("Para el que faltó")
                detalle: raiz.pagina !== "" ? qsTr("La página tiene los temas y %n material. Funciona mientras esta computadora esté prendida y conectada.", "", raiz.publicos.length)
                                            : raiz.direccion.motivo_remoto || qsTr("La página todavía no se puede abrir desde afuera. Conectala en «Probar», en «Alumnos a distancia».")
                boton: qsTr("Copiar el enlace de la clase"); puede: raiz.pagina !== ""
                onTocado: { Studio.copiar(raiz.pagina); Studio.notify(qsTr("Enlace copiado: pegalo en el grupo del curso"), "ok") }
            }
            Tarea {
                visible: raiz.temas !== ""
                titulo: qsTr("El video, por temas")
                detalle: raiz.temas.trim()
                boton: qsTr("Copiar los minutos de cada tema")
                onTocado: { Studio.copiar(raiz.temas); Studio.notify(qsTr("Minutos copiados: pegalos en la descripción del video"), "ok") }
            }
            Tarea {
                visible: !!raiz.cortador && raiz.cortes.length > 0
                titulo: qsTr("Un video por tema")
                detalle: raiz.aire.recording ? qsTr("Dejá de grabar para poder separarlos.")
                       : raiz.cortador && raiz.cortador.ocupado ? qsTr("Separando: %1 de %2").arg(raiz.listos.length).arg(raiz.cortes.length)
                       : raiz.fallo !== "" ? raiz.fallo
                       : raiz.pendientes.length === 0 ? qsTr("Listos los %n, en una carpeta al lado de la grabación. Mandale al que faltó solo el que se perdió.", "", raiz.listos.length)
                       : qsTr("Separa la grabación en un archivo por tema, para mandarle al que faltó solo el que se perdió. La grabación entera queda como está.")
                boton: raiz.pendientes.length > 0 ? qsTr("Separar los videos") : qsTr("Abrir la carpeta")
                puede: !raiz.aire.recording && !raiz.cortador.ocupado
                onTocado: raiz.pendientes.length > 0 ? raiz.separar() : raiz.verCarpeta()
            }
            Tarea {
                titulo: qsTr("Si subís el video a YouTube")
                detalle: qsTr("Subilo como «No listado»: lo ve solo quien tenga el enlace. Fijate antes que no se vean ni se nombren alumnos sin permiso de la familia.")
                boton: qsTr("Abrir YouTube")
                onTocado: Qt.openUrlExternally("https://www.youtube.com/upload")
            }
        }
    }
}

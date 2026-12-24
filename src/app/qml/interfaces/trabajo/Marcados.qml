// Los momentos marcados mientras se transmite y, cuando se deja de grabar, los recortes verticales.
// Cada uno se puede nombrar en el momento o después; lo que se corta lo hace el plugin «recortes».
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var momentos: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos : []
    readonly property string capitulos: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.capitulos : ""
    // En el paso «Terminar» hay lugar para acomodar cada recorte; al costado de la imagen, no.
    readonly property bool ancha: width > 460
    readonly property var cortador: Studio.cortador
    function trabajo(id) { return cortador && cortador.trabajos[id] || ({ estado: "", ruta: "", error: "" }) }
    dato: momentos.length > 0 ? String(momentos.length) : ""

    Vacio {
        visible: raiz.momentos.length === 0
        texto: qsTr("Marcá lo que valga la pena y al terminar tenés un recorte vertical de cada uno.")
        accion: qsTr("Marcar momento")
        onPedido: raiz.ventana.marcar("")
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.momentos.length === 0 && raiz.ventana.teclaMarcar !== ""
        wrapMode: Text.WordWrap
        text: qsTr("Con el juego adelante: %1").arg(raiz.ventana.teclaMarcar)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { visible: raiz.momentos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: raiz.momentos.length > 0
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        // La cantidad, no la lista: al cambiar un nombre no se pierde el cursor.
        model: raiz.momentos.length
        onCountChanged: positionViewAtEnd()
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        delegate: RowLayout {
            id: fila
            required property int index
            readonly property var m: raiz.momentos[index] || ({})
            width: ListView.view.width
            spacing: 8
            Text {
                Layout.preferredWidth: 52
                horizontalAlignment: Text.AlignRight
                text: fila.m.desdeSeg >= 0 ? Theme.mmss(fila.m.desdeSeg) : qsTr("sin grabar")
                color: Theme.textDim; font { family: Theme.font; pixelSize: fila.m.desdeSeg >= 0 ? 13 : 11 }
            }
            TextField {
                Layout.fillWidth: true
                implicitHeight: 38
                leftPadding: 10
                text: fila.m.titulo || ""
                placeholderText: qsTr("Qué pasó")
                background: Rectangle { radius: Theme.redondeo(10); color: Theme.panel; border.color: parent.activeFocus ? Theme.text : Theme.glassBorder }
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 14 }
                Accessible.name: qsTr("Nombre del momento")
                Component.onCompleted: cursorPosition = 0 // el principio a la vista, no el final
                onEditingFinished: if (text.trim() !== "" && text !== fila.m.titulo) raiz.ventana.anotar("momento", { id: fila.m.id, titulo: text })
            }
            Text {
                visible: raiz.ancha && fila.m.desdeSeg >= 0
                text: qsTr("%1 s").arg(fila.m.dura || 0)
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
            }
            GlassButton {
                visible: raiz.ancha && fila.m.desdeSeg >= 10
                compact: true; text: "◂ 10 s"; Accessible.name: qsTr("Empezar 10 segundos antes")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                onClicked: raiz.ventana.anotar("momento", { id: fila.m.id, desdeSeg: fila.m.desdeSeg - 10, dura: fila.m.dura + 10 })
            }
            GlassButton {
                visible: raiz.ancha && fila.m.desdeSeg >= 0
                compact: true; text: "10 s ▸"; Accessible.name: qsTr("Terminar 10 segundos después")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                onClicked: raiz.ventana.anotar("momento", { id: fila.m.id, dura: fila.m.dura + 10 })
            }
            // La mención entera y apaisada, tal como salió: es lo que pide la marca.
            GlassButton {
                id: apaisado
                readonly property var va: raiz.trabajo("mencion-" + fila.m.id)
                visible: raiz.ancha && fila.m.mencion === true && fila.m.desdeSeg >= 0 && !!raiz.cortador && !Studio.aire.recording
                         && !Studio.aire.transmitiendo && (fila.m.cuidado !== true || fila.m.revisado === true)
                compact: true
                enabled: !raiz.cortador || !raiz.cortador.ocupado
                text: va.ruta ? qsTr("Abrir el de la marca") : qsTr("Para la marca")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: qsTr("La mención entera, apaisada, tal como salió")
                onClicked: {
                    if (va.ruta) { // en Windows la ruta no empieza con barra
                        const r = String(va.ruta).split("\\").join("/")
                        Qt.openUrlExternally((r[0] === "/" ? "file://" : "file:///") + r)
                        return
                    }
                    const e = raiz.cortador.cortar("mencion-" + fila.m.id, fila.m.archivo, fila.m.desdeSeg, fila.m.desdeSeg + fila.m.dura, fila.m.titulo, qsTr("Menciones"))
                    if (e) raiz.ventana.toast(e, "error")
                }
            }
            // Ahí se tapó algo: la grabación lo tiene, y el recorte también lo tendría.
            GlassButton {
                visible: fila.m.cuidado === true && fila.m.revisado !== true
                compact: true; active: true; activeColor: Theme.warn; text: qsTr("Revisar")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: qsTr("Ahí tapaste algo, y la grabación lo tiene")
                onClicked: raiz.ventana.confirm({
                    title: qsTr("¿Se puede publicar este momento?"),
                    text: qsTr("Cerca del %1 de la grabación tapaste la pantalla. Lo que se vio justo antes está en este pedazo. Miralo antes de decir que sí.").arg(Theme.mmss(fila.m.desdeSeg)),
                    accept: qsTr("Lo miré, se puede"), reject: qsTr("Todavía no"),
                    action: function() { raiz.ventana.anotar("momento", { id: fila.m.id, revisado: true }) } })
            }
            GlassButton {
                compact: true; text: "◉"; active: fila.m.publico === true
                Accessible.name: fila.m.publico ? qsTr("Sacarlo de la página web") : qsTr("Mostrarlo en la página web")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                onClicked: raiz.ventana.anotar("momento", { id: fila.m.id, publico: !fila.m.publico })
            }
            GlassButton {
                compact: true; text: "✕"; Accessible.name: qsTr("Quitar el momento")
                onClicked: if (raiz.ventana.anotar("quitar", { id: fila.m.id })) seQuito.restart()
            }
        }
    }
    Timer { id: seQuito; interval: 12000 }
    GlassButton { Layout.fillWidth: true; visible: seQuito.running; active: true; text: qsTr("Deshacer: volver a ponerlo"); onClicked: { raiz.ventana.deshacer(); seQuito.stop() } }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: raiz.ventana.recorteTexto !== "" ? raiz.ventana.recorteTexto
            : raiz.momentos.length > 0 && !raiz.ventana.hayRecortes ? qsTr("Falta el complemento «Recortes verticales»: prendelo en Avanzado, Complementos.")
            : raiz.ventana.sinRevisar > 0 && !Studio.aire.transmitiendo ? qsTr("Los marcados con «Revisar» no se cortan hasta que los mires.") : ""
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.hayRecortes && !raiz.ventana.alDia && !Studio.aire.recording && !Studio.aire.transmitiendo && raiz.momentos.some(m => m.desdeSeg >= 0)
        active: !raiz.ventana.recortando && raiz.ventana.carpetaRecortes === ""
        enabled: !raiz.ventana.recortando
        text: raiz.ventana.recortando ? qsTr("Cortando…") : qsTr("Hacer los recortes verticales")
        onClicked: raiz.ventana.recortar()
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.carpetaRecortes !== "" && !raiz.ventana.recortando
        active: raiz.ventana.alDia
        text: qsTr("Abrir la carpeta de recortes")
        onClicked: Qt.openUrlExternally(raiz.ventana.carpetaRecortes)
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.capitulos !== "" && !Studio.aire.transmitiendo
        text: qsTr("Copiar los capítulos")
        onClicked: { Studio.copiar(raiz.capitulos); raiz.ventana.toast(qsTr("Pegalos en la descripción del video."), "ok") }
    }
}

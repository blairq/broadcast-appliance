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
                text: fila.m.desdeSeg >= 0 ? Theme.mmss(fila.m.desdeSeg) : "–"
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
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
            GlassButton {
                compact: true; text: "◉"; active: fila.m.publico === true
                Accessible.name: fila.m.publico ? qsTr("Sacarlo de la página web") : qsTr("Mostrarlo en la página web")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                onClicked: raiz.ventana.anotar("momento", { id: fila.m.id, publico: !fila.m.publico })
            }
            GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Quitar el momento"); onClicked: raiz.ventana.anotar("quitar", { id: fila.m.id }) }
        }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: raiz.ventana.recorteTexto
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.hayRecortes && !raiz.ventana.alDia && !Studio.aire.recording && raiz.momentos.some(m => m.desdeSeg >= 0)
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

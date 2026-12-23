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
    readonly property var charlas: ((Studio.oficio.vista.privado || {}).charlas || []).filter(c => c.estado === "hecho" && c.tipo !== "pausa")
    readonly property var separables: charlas.filter(c => c.grabaArchivo !== "")
    readonly property var pendientes: separables.filter(c => !["listo", "espera", "cortando"].includes(trabajo(c.id).estado))
    function trabajo(id) { return cortador.trabajos[id] || ({ estado: "", ruta: "", error: "" }) }
    function separar(c) {
        const e = cortador.cortar(c.id, c.grabaArchivo, c.grabaDesdeSeg, c.grabaHastaSeg, c.quien ? c.titulo + " - " + c.quien : c.titulo)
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
        visible: raiz.charlas.length > 0
        spacing: 8
        GlassButton { text: qsTr("Separar todas"); active: enabled; enabled: !Studio.aire.recording && raiz.pendientes.length > 0
                      onClicked: { for (const c of raiz.pendientes) if (!raiz.separar(c)) break } }
        GlassButton { visible: raiz.cortador.ocupado; text: qsTr("Cancelar"); onClicked: raiz.cortador.cancelar() }
    }
    Repeater {
        model: raiz.charlas
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property var t: raiz.trabajo(modelData.id)
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24
            radius: 14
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
                TextField {
                    id: enlace
                    Layout.fillWidth: true
                    text: una.modelData.video
                    placeholderText: qsTr("Pegá acá el enlace cuando lo subas: sale en la página")
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 13 }
                    background: Rectangle { implicitHeight: 34; radius: 10; color: Theme.field; border.color: enlace.activeFocus ? Theme.text : Theme.glassBorder }
                    Accessible.name: qsTr("Enlace al video de %1").arg(una.modelData.titulo)
                    onEditingFinished: if (text.trim() !== una.modelData.video) { const e = Studio.oficio.hacer("cambiar", { id: una.modelData.id, video: text.trim() }); if (e) Studio.notify(e, "error") }
                }
            }
        }
    }
}

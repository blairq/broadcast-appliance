// El video de un momento, para la familia: se separa de la grabación donde quedó anotado que empezó
// (oficio/Cancionero, `cortes`; corta Studio.cortador, sin tocar la grabación). El minuto es el del toque
// de quien pasa las letras, que puede llegar tarde: por eso se corre antes de separar.
import QtQuick
import QtQuick.Layouts
import BA

ColumnLayout {
    id: vm
    readonly property var cortador: Studio.cortador
    readonly property var cortes: Array.from(Studio.oficio && Studio.oficio.vista && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.cortes || [] : [])
    property string error: ""
    /// {id: {antes, despues}}: cuántos segundos se corrió cada punta.
    property var corridos: ({})
    function corrido(id) { return corridos[id] || ({ antes: 0, despues: 0 }) }
    function correr(c, antes, despues) {
        const e = corrido(c.id)
        const n = { antes: Math.min(c.desde, e.antes + antes), despues: e.despues + despues }
        // Que quede algo para ver.
        if (c.hasta > 0 && c.hasta + n.despues - (c.desde - n.antes) < 10) return
        corridos = Object.assign({}, corridos, { [c.id]: n })
    }
    function separar(c) {
        const e = corrido(c.id)
        error = cortador.cortar(c.id, c.archivo, c.desde - e.antes, c.hasta > 0 ? c.hasta + e.despues : 0, c.titulo || qsTr("Momento"), qsTr("Para la familia"))
    }
    spacing: 8

    /// Una punta del video, que se corre de a quince segundos.
    component Corredor: Row {
        id: co
        property string texto
        property bool antes: true
        signal corrido(int seg)
        spacing: 6
        Text { anchors.verticalCenter: parent.verticalCenter; text: co.texto; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        GlassButton { compact: true; text: qsTr("15 s antes"); enabled: co.antes; Accessible.name: co.texto + ": " + text; onClicked: co.corrido(-15) }
        GlassButton { compact: true; text: qsTr("15 s después"); Accessible.name: co.texto + ": " + text; onClicked: co.corrido(15) }
    }

    Text {
        visible: vm.error !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: vm.error; color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
    }
    Repeater {
        model: vm.cortes
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property var t: vm.cortador.trabajos[modelData.id] || ({ estado: "", ruta: "", error: "" })
            readonly property var e: vm.corrido(modelData.id)
            readonly property bool andando: t.estado === "espera" || t.estado === "cortando"
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24; radius: Theme.redondeo(12)
            color: Theme.velo(0.05)
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true; spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                            text: una.t.estado === "error" ? una.t.error
                                  : una.t.estado === "listo" ? qsTr("Listo. Está en la carpeta «Para la familia», al lado de la grabación.")
                                  : una.andando ? qsTr("Separando…")
                                  : una.modelData.hasta > 0 ? qsTr("De %1 a %2").arg(Theme.mmss(una.modelData.desde - una.e.antes)).arg(Theme.mmss(una.modelData.hasta + una.e.despues))
                                  : qsTr("De %1 hasta el final").arg(Theme.mmss(una.modelData.desde - una.e.antes))
                            color: una.t.estado === "error" ? Theme.warn : una.t.estado === "listo" ? Theme.legible(Theme.ok) : Theme.textDim
                            font { family: Theme.font; pixelSize: 14 }
                        }
                    }
                    GlassButton { text: una.t.estado === "listo" ? qsTr("Separar de nuevo") : qsTr("Separar"); enabled: !una.andando; onClicked: vm.separar(una.modelData) }
                }
                Flow {
                    visible: !una.andando
                    Layout.fillWidth: true; spacing: 16
                    Corredor { texto: qsTr("Empieza"); antes: una.modelData.desde - una.e.antes > 0; onCorrido: (seg) => vm.correr(una.modelData, -seg, 0) }
                    Corredor { visible: una.modelData.hasta > 0; texto: qsTr("Termina"); onCorrido: (seg) => vm.correr(una.modelData, 0, seg) }
                }
            }
        }
    }
}

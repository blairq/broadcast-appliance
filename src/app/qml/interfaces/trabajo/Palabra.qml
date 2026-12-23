// La palabra: quién habla, con su reloj, y quién la pidió. Los de las bancas (si la versión las trae)
// y los que están conectados.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var conf: Studio.conference
    readonly property var bancas: Studio.modulos.prendidos.asamblea ? Studio.bancas : null
    readonly property var b: bancas ? bancas.estado : ({})
    readonly property var cola: b.cola || []

    component Renglon: RowLayout {
        property string quien: ""
        property string detalle: ""
        property color tono: Theme.text
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: quien; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        Text { text: detalle; visible: text !== ""; color: tono; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
    }

    Renglon {
        visible: !!raiz.b.al_aire
        readonly property var r: visible ? raiz.bancas.reloj : ({})
        quien: raiz.b.al_aire ? raiz.b.al_aire.nombre : ""
        detalle: r.texto || ""; tono: Theme.colorDeEstado(r.estado, Theme.text)
        GlassButton { compact: true; text: qsTr("Terminar"); onClicked: raiz.bancas.terminar() }
    }
    Repeater {
        model: raiz.conf.onAir
        delegate: Renglon {
            required property var modelData
            quien: modelData.name; detalle: modelData.textoTiempo; tono: Theme.colorDeEstado(modelData.estadoTiempo, Theme.text)
            GlassButton { compact: true; text: qsTr("Terminar"); onClicked: raiz.conf.speakerOnAir(modelData.uid, false) }
        }
    }
    Repeater {
        model: raiz.cola
        delegate: Renglon {
            required property var modelData
            quien: modelData.nombre; detalle: qsTr("Banca %1").arg(modelData.banca); tono: Theme.textDim
        }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.cola.length > 0
        text: qsTr("Darle la palabra a %1").arg(raiz.cola.length > 0 ? raiz.cola[0].nombre : "")
        onClicked: raiz.bancas.siguiente("armar")
    }
    ListView {
        id: conectados
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.conf.speakers
        delegate: Item {
            required property string uid
            required property string name
            required property string speaker
            width: ListView.view.width
            height: visible ? 40 : 0
            visible: speaker === "queued"
            Renglon {
                anchors.fill: parent
                quien: parent.name
                GlassButton { compact: true; text: qsTr("Darle la palabra"); onClicked: raiz.conf.speakerOnAir(uid, true) }
            }
        }
        Text {
            width: parent.width
            visible: !raiz.b.al_aire && raiz.cola.length === 0 && raiz.conf.onAir.length === 0 && !raiz.conf.speakerMode
            text: qsTr("Nadie pidió la palabra.")
            wrapMode: Text.WordWrap
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
    }
}

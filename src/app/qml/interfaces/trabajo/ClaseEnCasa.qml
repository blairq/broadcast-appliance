// Los que siguen la clase desde su casa. Arriba, lo que pide algo del docente: quién espera, quién
// levantó la mano, a quién se le cortó. Abajo, sus caras.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var conf: Studio.conference
    readonly property int adentro: conf.inside.count
    dato: adentro > 0 ? String(adentro) : ""
    EnlaceDeInvitacion { id: invitacion }

    component Aviso: Rectangle {
        id: aviso
        property string texto: ""
        property string boton: ""
        property color tono: Theme.accent
        signal tocado()
        Layout.fillWidth: true
        implicitHeight: 44
        radius: Theme.redondeo(12)
        color: Qt.alpha(tono, 0.16)
        RowLayout {
            anchors { fill: parent; leftMargin: 12; rightMargin: 7 }
            spacing: 6
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: aviso.texto; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            GlassButton { compact: true; letra: 13; visible: aviso.boton !== ""; active: true; text: aviso.boton; onClicked: aviso.tocado() }
        }
    }

    Repeater {
        model: raiz.conf.waiting
        delegate: Aviso {
            required property string uid
            required property string name
            texto: qsTr("%1 espera").arg(name); boton: qsTr("Dejar pasar")
            onTocado: raiz.conf.admit(uid)
        }
    }
    GlassButton { visible: raiz.conf.waiting.count > 1; Layout.fillWidth: true; text: qsTr("Dejar pasar a los %1").arg(raiz.conf.waiting.count); onClicked: raiz.conf.admitAll() }
    Repeater {
        model: raiz.conf.inside
        delegate: Aviso {
            required property string uid
            required property string name
            required property bool hand
            required property bool connected
            required property var speaker
            readonly property bool habla: speaker === "onair"
            visible: hand || habla || !connected
            tono: !connected ? Theme.amber : habla ? Theme.ok : Theme.accent
            texto: !connected ? qsTr("A %1 se le cortó").arg(name) : habla ? qsTr("Habla %1").arg(name) : qsTr("✋ %1").arg(name)
            boton: !connected ? "" : habla ? qsTr("Terminó") : qsTr("Dar la palabra")
            onTocado: {
                raiz.conf.speakerOnAir(uid, !habla)
                if (hand) raiz.conf.request(uid, "lower-hand")
            }
        }
    }
    Vacio {
        visible: raiz.adentro === 0
        texto: qsTr("Todavía no entró nadie. Pasales el enlace: entran desde el navegador, sin instalar nada.")
        accion: invitacion.enlace !== "" ? qsTr("Copiar el enlace") : ""
        onPedido: invitacion.copiar(qsTr("Enlace copiado: pegalo en el grupo del curso"))
    }
    Item { visible: raiz.adentro === 0; Layout.fillHeight: true }
    Flickable {
        visible: raiz.adentro > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        contentHeight: caras.height
        boundsBehavior: Flickable.StopAtBounds
        Flow {
            id: caras
            width: parent.width
            spacing: 8
            Repeater {
                model: raiz.conf.lugares
                delegate: Rectangle {
                    id: lugar
                    required property int index
                    required property string nombre
                    required property string pid
                    visible: pid !== ""
                    width: Math.floor((caras.width - 8) / 2)
                    height: Math.round(width * 0.62)
                    radius: Theme.redondeo(12)
                    color: Theme.cajaDeVideo
                    border.color: Theme.glassBorder
                    VideoItem { anchors { fill: parent; margins: 1 } source: "guest:" + (lugar.index + 1); fillMode: VideoItem.Cover; enVista: lugar.visible && raiz.visible }
                    Rectangle {
                        anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                        width: Math.min(quien.implicitWidth + 14, parent.width - 12); height: 22; radius: Theme.redondeo(8)
                        color: Theme.sobreVideo(0.7)
                        Text { id: quien; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12); elide: Text.ElideRight; textFormat: Text.PlainText
                               text: lugar.nombre; color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold } }
                    }
                }
            }
        }
    }
}

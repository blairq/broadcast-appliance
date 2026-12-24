// Quién está del otro lado: los que esperan (con «Admitir») y los que ya entraron, con su cámara.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property int columnas: 2
    /// La lista de los que esperan, si la ventana no la muestra en otro lado (`trabajo.esperanEnLaMesa`:
    /// MesaSesion junta integrantes e invitados).
    readonly property bool conEspera: !(ApplicationWindow.window.trabajo || {}).esperanEnLaMesa
    readonly property var conf: Studio.conference
    readonly property int adentro: Math.max(0, conf.maxGuests - conf.slotsFree)
    dato: adentro > 0 ? String(adentro) : ""

    Repeater {
        model: raiz.conEspera ? raiz.conf.waiting : null
        delegate: RowLayout {
            required property string uid
            required property string name
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("%1 espera").arg(name); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { compact: true; active: true; text: qsTr("Admitir"); onClicked: raiz.conf.admit(uid) }
        }
    }
    Vacio {
        visible: raiz.adentro === 0
        texto: qsTr("Todavía no entró nadie. Pasales el enlace: entran desde el navegador, sin instalar nada.")
        accion: raiz.conf.guestUrl !== "" ? qsTr("Copiar el enlace") : ""
        onPedido: { Studio.copiar(raiz.conf.guestUrl); Studio.notify(qsTr("Enlace copiado"), "ok") }
    }
    Flickable {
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
                    width: Math.floor((caras.width - 8 * (raiz.columnas - 1)) / raiz.columnas)
                    height: Math.round(width * 0.62)
                    radius: Theme.redondeo(12)
                    color: Theme.cajaDeVideo
                    border.color: Theme.glassBorder
                    VideoItem { anchors { fill: parent; margins: 1 } source: "guest:" + (lugar.index + 1); fillMode: VideoItem.Cover; enVista: lugar.visible && raiz.visible }
                    Rectangle {
                        anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                        width: Math.min(quien.implicitWidth + 14, parent.width - 12); height: 22; radius: Theme.redondeo(8)
                        color: Theme.sobreVideo(0.7)
                        Text { id: quien; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12); elide: Text.ElideRight
                               text: lugar.nombre; color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold } }
                    }
                }
            }
        }
    }
}

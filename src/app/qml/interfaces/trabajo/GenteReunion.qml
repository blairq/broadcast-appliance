// Los que están a distancia: quién espera, quién pidió hablar y las caras. Con `detalle` (en «Reunión»), uno
// por renglón, para silenciar al que hace eco o despedir al invitado antes de hablar algo reservado. A nadie
// se le abre el micrófono desde acá: eso lo decide cada uno.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool detalle: false
    readonly property var conf: Studio.conference
    dato: caras.dato

    // El que pidió hablar, arriba de todo: es el que no puede interrumpir.
    Repeater {
        model: raiz.conf.inside
        delegate: Rectangle {
            id: mano
            required property string uid
            required property string name
            required property bool hand
            visible: hand
            Layout.fillWidth: true
            implicitHeight: manoFila.implicitHeight + 14
            radius: Theme.redondeo(12)
            color: Theme.destacado
            RowLayout {
                id: manoFila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                spacing: 8
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: qsTr("%1 pide la palabra").arg(mano.name)
                       color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                BotonSobre { texto: qsTr("Ya habló"); tinta: Theme.sobre(Theme.destacado); onTocado: raiz.conf.request(mano.uid, "lower-hand") }
            }
        }
    }
    Remotos { id: caras; visible: !raiz.detalle; titulo: ""; Layout.fillHeight: true }
    Repeater {
        model: raiz.detalle ? raiz.conf.waiting : null
        delegate: RowLayout {
            id: llega
            required property string uid
            required property string name
            Layout.fillWidth: true
            spacing: 8
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("%1 espera").arg(llega.name); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
            GlassButton { compact: true; active: true; text: qsTr("Admitir"); onClicked: raiz.conf.admit(llega.uid) }
            GlassButton { compact: true; text: qsTr("Rechazar"); Accessible.name: qsTr("Rechazar a %1").arg(llega.name); onClicked: raiz.conf.reject(llega.uid) }
        }
    }
    Vacio { visible: raiz.detalle && gente.count === 0; texto: qsTr("Todavía no entró nadie con el enlace.") }
    Repeater {
        id: gente
        model: raiz.detalle ? raiz.conf.inside : null
        delegate: Rectangle {
            id: persona
            required property string uid
            required property string name
            required property bool mic
            required property bool connected
            Layout.fillWidth: true
            implicitHeight: Math.max(48, personaFila.implicitHeight + 14)
            radius: Theme.redondeo(12)
            color: Theme.panel; border { width: 1; color: Theme.glassBorder }
            RowLayout {
                id: personaFila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: persona.name; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: !persona.connected ? qsTr("Se cortó, está volviendo") : persona.mic ? qsTr("Con el micrófono abierto") : qsTr("Con el micrófono cerrado")
                           color: persona.connected ? Theme.textDim : Theme.warn; font { family: Theme.font; pixelSize: 13 } }
                }
                GlassButton { compact: true; visible: persona.mic && persona.connected; text: qsTr("Silenciar"); Accessible.name: qsTr("Silenciar a %1").arg(persona.name)
                              onClicked: raiz.conf.request(persona.uid, "mute-mic") }
                GlassButton { compact: true; text: qsTr("Despedir"); Accessible.name: qsTr("Despedir a %1").arg(persona.name)
                              onClicked: ApplicationWindow.window.confirm({
                                  title: qsTr("¿Despedir a %1?").arg(persona.name), text: qsTr("Sale de la reunión. Si vuelve a tocar el enlace, espera hasta que lo admitas."),
                                  accept: qsTr("Despedir"), reject: qsTr("Cancelar"), action: function() { raiz.conf.kick(persona.uid) } }) }
            }
        }
    }
    Item { visible: raiz.detalle; Layout.fillHeight: true }
}

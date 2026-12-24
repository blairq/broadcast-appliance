// Quién habla desde otro lado: si está conectado, quién espera para entrar y el aviso cuando se corta.
// Aparece solo si la charla es a distancia o si alguien está esperando.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: raiz
    /// La que está en curso o la que sigue.
    property var charla: null
    readonly property var conf: Studio.conference
    readonly property int adentro: Math.max(0, conf.maxGuests - conf.slotsFree)
    readonly property bool remota: !!charla && charla.distancia === true
    readonly property bool hablando: remota && charla.estado === "actual"
    /// Si hay algo para mostrar.
    readonly property bool hace: remota || esperan.count > 0
    onAdentroChanged: {
        if (hablando && adentro < antes) Studio.notify(qsTr("Se cortó alguien a distancia. Cuando vuelva a entrar, admitilo desde la agenda."), "error")
        antes = adentro
    }
    property int antes: 0
    Component.onCompleted: antes = adentro

    Layout.fillWidth: true
    implicitHeight: cuerpo.implicitHeight + 20
    radius: Theme.redondeo(12)
    color: Theme.panel
    border { width: 1; color: hablando && adentro === 0 ? Theme.live : Theme.glassBorder }
    ColumnLayout {
        id: cuerpo
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
        spacing: 6
        Text {
            visible: raiz.remota
            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
            text: raiz.adentro === 0 ? qsTr("%1 habla a distancia y no hay nadie conectado.").arg(raiz.charla ? raiz.charla.quien : "") : qsTr("A distancia: %n conectado(s).", "", raiz.adentro)
            color: raiz.adentro === 0 ? Theme.warn : Theme.text; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
        }
        Repeater {
            id: esperan
            model: raiz.conf.waiting
            delegate: RowLayout {
                id: uno
                required property string uid
                required property string name
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("%1 espera").arg(uno.name); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                GlassButton { compact: true; active: true; text: qsTr("Admitir"); Accessible.name: qsTr("Admitir a %1").arg(uno.name); onClicked: raiz.conf.admit(uno.uid) }
            }
        }
    }
}

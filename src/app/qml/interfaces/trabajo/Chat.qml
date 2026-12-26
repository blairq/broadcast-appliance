// El chat del vivo: el de YouTube si se está leyendo, si no el de Twitch. La estrella lo destaca en
// pantalla.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var yt: Studio.modulos.prendidos.youtube ? Studio.youtube : null
    readonly property var tw: Studio.modulos.prendidos.twitch ? Studio.twitch : null
    readonly property bool deYoutube: !!yt && yt.chatBroadcastId !== ""
    readonly property bool deTwitch: !deYoutube && !!tw && tw.chatOn
    dato: deYoutube ? "YouTube" : deTwitch ? "Twitch" : ""

    Vacio {
        visible: !raiz.deYoutube && !raiz.deTwitch
        texto: qsTr("El chat aparece acá cuando conectás tu canal.")
        accion: qsTr("Conectar el canal")
        onPedido: ApplicationWindow.window.sacar("pagina:" + (raiz.yt ? "youtube" : "twitch"))
    }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.deYoutube ? raiz.yt.chat : raiz.deTwitch ? raiz.tw.chat : null
        onCountChanged: positionViewAtEnd()
        delegate: Item {
            id: msj
            required property string author
            required property string text
            required property var model
            property bool destacado: false
            readonly property string clave: (raiz.deYoutube ? "yt:" : "tw:") + model.id
            width: ListView.view.width
            height: Math.max(26, renglon.implicitHeight)
            Text {
                id: renglon
                width: parent.width - 34
                wrapMode: Text.Wrap
                textFormat: Text.PlainText // lo escribe cualquiera
                text: msj.author + ": " + msj.text
                color: Theme.text; font { family: Theme.font; pixelSize: 14 }
            }
            GlassButton {
                anchors { right: parent.right; top: parent.top }
                compact: true; active: msj.destacado
                text: msj.destacado ? "★" : "☆"
                Accessible.name: qsTr("Destacar en pantalla")
                onClicked: {
                    if (msj.destacado) { Studio.sala.quitarDestacadoChatUi(msj.clave); msj.destacado = false }
                    else msj.destacado = Studio.sala.destacarChatUi(msj.clave)
                }
            }
        }
    }
}

// El himno y la música del acto, desde la pantalla de trabajo: se pone y se para sin cambiar lo que se ve.
// Suena por la lista de música de siempre (Studio.playlist). Esa lista tiene su propia escena; para que se oiga
// con la cámara al aire, la primera vez que se pone un tema se suma su sonido a la escena que se está viendo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var pl: Studio.playlist
    readonly property var est: pl ? pl.estado : ({})
    readonly property var temas: pl ? Array.from(pl.items) : []
    readonly property string fuente: "Playlist (medio)" // medios/Playlist.hpp, kFuente
    property int poniendo: -1
    peso: 0.6
    dato: est.reproduciendo ? "−" + Theme.mmss(est.restante_s) : ""

    function poner(i) {
        // El himno no lleva pegada la música que sigue en la lista.
        if (est.auto_next) pl.autoNextUi(false)
        Studio.sources.scene = Studio.currentScene
        pl.controlUi("play", i)
        poniendo = i
        sumar.restart()
    }
    function estaEnLaEscena() {
        for (let i = 0; i < fuentes.count; ++i) if (fuentes.objectAt(i) && fuentes.objectAt(i).name === fuente) return true
        return false
    }
    Instantiator {
        id: fuentes
        model: Studio.sources
        delegate: QtObject { required property string name }
    }
    Timer {
        id: sumar
        interval: 150
        onTriggered: {
            if (raiz.poniendo < 0) return
            if (!raiz.estaEnLaEscena()) {
                Studio.sources.addExisting(raiz.fuente)
                raiz.pl.controlUi("play", raiz.poniendo) // desde el principio, ya con el sonido en la escena
            }
            raiz.poniendo = -1
        }
    }

    Text {
        visible: raiz.temas.length === 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Todavía no hay música. Cargá el Himno acá.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    ListView {
        id: lista
        visible: count > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true; spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: lista.contentHeight > lista.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        model: raiz.temas
        delegate: Rectangle {
            id: tema
            required property var modelData
            required property int index
            readonly property bool suena: !!raiz.est.reproduciendo && raiz.est.indice === index
            width: ListView.view.width
            height: 46; radius: Theme.redondeo(12)
            color: suena ? Theme.destacado : Theme.panel
            Text {
                anchors { left: parent.left; leftMargin: 12; right: boton.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                elide: Text.ElideRight; textFormat: Text.PlainText; text: tema.modelData.nombre
                color: tema.suena ? Theme.sobre(Theme.destacado) : Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            }
            Rectangle {
                id: boton
                anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                width: palabra.implicitWidth + 24; height: 34; radius: Theme.redondeo(17)
                color: tema.suena ? Theme.sobre(Theme.destacado) : Theme.velo(raton.containsMouse ? 0.16 : 0.09)
                border { width: activeFocus ? 2 : 0; color: Theme.text }
                activeFocusOnTab: true
                function tocar() { if (tema.suena) raiz.pl.controlUi("stop"); else raiz.poner(tema.index) }
                Accessible.role: Accessible.Button
                Accessible.name: palabra.text + " " + tema.modelData.nombre
                Accessible.onPressAction: tocar()
                Keys.onReturnPressed: tocar()
                Keys.onSpacePressed: tocar()
                Text { id: palabra; anchors.centerIn: parent; text: tema.suena ? qsTr("Parar") : qsTr("Poner")
                       color: tema.suena ? Theme.destacado : Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: boton.tocar() }
            }
        }
    }
    CargarMusica { visible: raiz.temas.length === 0 }
    Item { visible: raiz.temas.length === 0; Layout.fillHeight: true }
}

// El sonido, dicho como lo dice la gente: la sala y cada uno de los que están lejos, con su nivel moviéndose y
// un botón para callarlo. Para ver de un vistazo quién no se escucha.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var mixer: Studio.mixer
    readonly property var lugares: Array.from(Studio.conference.slotNames || [])
    Suscripcion { objetivo: Studio.niveles; activa: raiz.visible }

    /// Cómo se llama en la reunión: «Invitado 3 (audio)» es quien esté en ese lugar. "" si no hay nadie.
    function deQuien(nombre) {
        const m = /^(?:Invitado|Guest) (\d+)\b/.exec(nombre)
        return m ? String(lugares[+m[1] - 1] || "") : nombre.replace(/ \((audio)\)$/, "")
    }

    Vacio { visible: filas.count === 0; texto: qsTr("Todavía no hay nada con sonido. Sumá el micrófono de la mesa en «Cámaras y fuentes».") }
    Repeater {
        id: filas
        model: raiz.mixer
        delegate: RowLayout {
            id: fila
            required property string name
            required property real peakDb
            required property bool muted
            readonly property string quien: raiz.deQuien(name)
            visible: quien !== ""
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.quien; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                LevelMeter { Layout.fillWidth: true; Layout.preferredHeight: 8; db: fila.muted ? -100 : fila.peakDb; opacity: fila.muted ? 0.35 : 1 }
            }
            GlassButton { compact: true; active: fila.muted; activeColor: Theme.amber; text: fila.muted ? qsTr("Callado") : qsTr("Callar")
                          Accessible.name: fila.muted ? qsTr("Volver a escuchar a %1").arg(fila.quien) : qsTr("Callar a %1").arg(fila.quien)
                          onClicked: raiz.mixer.setMuted(fila.name, !fila.muted) }
        }
    }
    Text {
        visible: filas.count > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("La barra se mueve cuando se escucha. Si alguien habla y está quieta, su micrófono está cerrado o es otro.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { Layout.fillHeight: true }
}

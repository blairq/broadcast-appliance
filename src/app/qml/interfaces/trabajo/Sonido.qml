// El sonido, para quien no es sonidista: cada micrófono con su barra, su volumen y un botón para
// silenciarlo. La usan todas las versiones; lo demás (grupos, sonoridad, escucha previa) está en el mezclador.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    Suscripcion { objetivo: Studio.niveles; activa: raiz.visible }

    Vacio { visible: lista.count === 0; texto: qsTr("No hay ningún micrófono. Enchufá uno y sumalo en «Avanzado…», «Entradas de audio».") }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        model: Studio.mixer
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            id: canal
            required property string name
            required property bool muted
            required property real peakDb
            required property real volumeDb
            width: lista.width
            height: cuerpo.implicitHeight + 18
            radius: Theme.redondeo(12)
            color: Theme.velo(0.05)
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 10 }
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: (Studio.conference.nombresVistos[canal.name] || canal.name); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    GlassButton { compact: true; letra: 13; active: canal.muted; activeColor: Theme.live; text: canal.muted ? qsTr("Silenciado: abrir") : qsTr("Silenciar")
                                  onClicked: Studio.mixer.setMuted(canal.name, !canal.muted) }
                }
                LevelMeter { Layout.fillWidth: true; vertical: false; db: canal.muted ? -100 : canal.peakDb }
                Slider {
                    id: volumen
                    Layout.fillWidth: true
                    // La parte llena, en el color del tema: la de fábrica casi no se ve en los oscuros.
                    background: Rectangle {
                        x: volumen.leftPadding; y: volumen.topPadding + (volumen.availableHeight - height) / 2
                        implicitWidth: 120; implicitHeight: 6; width: volumen.availableWidth; height: 6
                        radius: Theme.redondeo(3); color: Theme.velo(0.16)
                        Rectangle { width: volumen.visualPosition * parent.width; height: 6; radius: parent.radius; color: Theme.accent; opacity: volumen.enabled ? 1 : 0.4 }
                    }
                    handle: Rectangle {
                        x: volumen.leftPadding + volumen.visualPosition * (volumen.availableWidth - width)
                        y: volumen.topPadding + (volumen.availableHeight - height) / 2
                        implicitWidth: 22; implicitHeight: 22; radius: 11
                        color: Theme.text; border { width: volumen.visualFocus ? 3 : 1; color: volumen.visualFocus ? Theme.accent : Theme.glassBorder }
                    }
                    from: -40; to: 12
                    value: canal.volumeDb
                    enabled: !canal.muted
                    onMoved: Studio.mixer.setVolumeDb(canal.name, value)
                    Accessible.name: qsTr("Volumen de %1").arg((Studio.conference.nombresVistos[canal.name] || canal.name))
                }
            }
        }
    }
    GlassButton { compact: true; letra: 13; text: qsTr("Mezclador completo"); onClicked: ApplicationWindow.window.sacar("mezclador") }
}

// La ventana de esta versión. Se apoya en Marco (el cierre, los avisos, la alarma, los
// monitores…) y todo lo que muestra o hace sale de Studio, igual que en la versión completa.
// Qué hay para usar: https://github.com/broadcast-appliance/broadcast-appliance/blob/master/docs/desarrollo/VERSIONES.md
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import ".."
import "../controls"

Marco {
    id: win
    minimumWidth: 640
    minimumHeight: 480
    width: 1100
    height: 760

    readonly property var escenas: Studio.escenas.nombres
    function siguiente() {
        if (escenas.length === 0) return
        const i = escenas.indexOf(Studio.currentScene)
        Studio.escenas.takeScene(escenas[(i + 1) % escenas.length])
    }

    ColumnLayout {
        anchors {
            fill: parent; margins: 20
            topMargin: 20 + win.libreAlarma
        }
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: Qt.application.name
                color: Theme.text; font { pixelSize: 20; weight: Font.DemiBold }
            }
            Item { Layout.fillWidth: true }
            StatusPill {
                text: Studio.aire.transmitiendo ? qsTr("AL AIRE") : qsTr("FUERA DEL AIRE")
                dot: Theme.live; on: Studio.aire.transmitiendo; pulse: true
            }
            StatusPill {
                visible: Studio.aire.recording
                text: qsTr("GRABANDO"); dot: Theme.accent; pulse: true
            }
        }

        VideoItem {
            Layout.fillWidth: true
            Layout.fillHeight: true
            source: Studio.salidas.claveProgramaActiva || "program"
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight
                text: qsTr("Escena: %1").arg(Studio.currentScene)
                color: Theme.textDim; font.pixelSize: 15
            }
            GlassButton {
                text: Studio.aire.recording ? qsTr("Dejar de grabar") : qsTr("Grabar")
                onClicked: Studio.emision.toggleRecording()
            }
            GlassButton {
                text: Studio.aire.transmitiendo ? qsTr("Cortar") : qsTr("Transmitir")
                onClicked: Studio.aire.transmitiendo ? win.confirmStopStream() : win.openStreamDialog()
            }
            GlassButton {
                text: qsTr("Siguiente"); active: true
                enabled: win.escenas.length > 1
                onClicked: win.siguiente()
            }
        }
    }
}

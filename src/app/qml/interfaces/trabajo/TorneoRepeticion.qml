// La repetición, con un toque: sale la última jugada y, al terminar, vuelve sola al partido (o antes, con el
// mismo botón). La base la guarda y la pone al aire (EscenasViewModel::repetirAlAireUi). Con el torneo cargado
// se prende sola: Deportes.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

GlassButton {
    id: raiz
    TorneoDatos { id: d }
    readonly property string escena: Studio.escenas.escenaRepeticion
    readonly property var replay: Studio.emision.grabacion && Studio.emision.grabacion.replay ? Studio.emision.grabacion.replay : ({ activa: false })
    readonly property int segundos: Number(replay.segundos) || 15
    readonly property bool alAire: Studio.currentScene === escena
    property bool preparando: false
    /// A dónde se vuelve.
    property string anterior: ""

    onAlAireChanged: preparando = false
    // Si no llegó, la base ya avisó: el botón no queda trabado.
    Timer { running: raiz.preparando; interval: 9000; onTriggered: raiz.preparando = false }
    // Que el juego no se reanude con la jugada anterior al aire.
    Timer { running: raiz.alAire; interval: (raiz.segundos + 1) * 1000; onTriggered: raiz.volver() }

    function volver() { Studio.escenas.takeScene(d.escenas.includes(anterior) ? anterior : d.escena("cancha") || d.escenas[0]) }
    function tocar() {
        if (alAire) return volver()
        if (!replay.activa) {
            Studio.settings.setValue("record.replay", segundos)
            Studio.settings.apply()
            return
        }
        anterior = Studio.currentScene
        preparando = true
        Studio.escenas.repetirAlAireUi()
    }
    Layout.fillWidth: true
    implicitHeight: 46; radius: Theme.redondeo(14); letra: 15
    enabled: !preparando
    active: alAire
    activeColor: Theme.live
    icon: "↺"
    text: alAire ? qsTr("Volver al partido") : preparando ? qsTr("Preparando…") : replay.activa ? qsTr("Repetir la última jugada") : qsTr("Prender la repetición")
    Accessible.description: qsTr("Muestra los últimos %1 segundos y vuelve solo al partido.").arg(segundos)
    ToolTip.visible: hovered && replay.activa && !alAire; ToolTip.text: Accessible.description
    onClicked: tocar()
}

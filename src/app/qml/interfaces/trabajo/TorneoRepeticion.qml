// La repetición, en dos toques: uno la prepara y el otro la muestra; después, el mismo botón vuelve al
// partido. La base la guarda y la deja lista en la escena «Repetición» (EscenasViewModel::repetirUi).
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

GlassButton {
    id: raiz
    /// El nombre con el que la base crea la escena: no se traduce.
    readonly property string escena: "Repetición"
    readonly property int segundos: 15
    readonly property var replay: Studio.emision.grabacion && Studio.emision.grabacion.replay ? Studio.emision.grabacion.replay : ({ activa: false })
    readonly property bool alAire: Studio.currentScene === escena
    readonly property bool lista: !alAire && preparada && Studio.escenaArmada === escena
    /// La pidió esta persona ahora: una escena armada de antes no se ofrece como si fuera la jugada de recién.
    property bool preparada: false
    property bool preparando: false
    /// A dónde se vuelve.
    property string anterior: ""

    Connections {
        target: Studio
        function onSceneChanged() {
            if (Studio.escenaArmada === raiz.escena && raiz.preparando) { raiz.preparando = false; raiz.preparada = true }
            if (!raiz.alAire && Studio.escenaArmada !== raiz.escena) raiz.preparada = false
        }
    }
    // Si no llegó (falló o la escena ya estaba armada de antes), el botón no queda trabado.
    Timer { running: raiz.preparando; interval: 9000; onTriggered: { raiz.preparando = false; raiz.preparada = Studio.escenaArmada === raiz.escena } }

    function tocar() {
        if (alAire) {
            const vuelve = anterior || qsTr("Cancha", "escena")
            Studio.escenas.takeScene(Array.from(Studio.escenas.nombres).includes(vuelve) ? vuelve : Studio.escenas.nombres[0])
            preparada = false
        } else if (!replay.activa) {
            Studio.settings.setValue("record.replay", segundos)
            Studio.settings.apply()
        } else if (lista) {
            anterior = Studio.currentScene
            Studio.escenas.takeScene(escena)
        } else if (!preparando) {
            preparada = false; preparando = true
            Studio.escenas.repetirUi()
        }
    }
    Layout.fillWidth: true
    implicitHeight: 46; radius: 14; letra: 15
    enabled: !preparando
    active: alAire || lista
    activeColor: alAire ? Theme.live : Theme.c ? Theme.c.acento : Theme.accent
    icon: "↺"
    text: alAire ? qsTr("Volver al partido") : preparando ? qsTr("Preparando…") : !replay.activa ? qsTr("Prender la repetición")
          : lista ? qsTr("Mostrar la repetición") : qsTr("Repetición")
    onClicked: tocar()
}

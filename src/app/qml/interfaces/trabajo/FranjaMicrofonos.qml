// Arriba de lo que se ve, en «Trabajo»: quién abrió su micrófono de la mesa y darle la palabra a mano. Solo
// está cuando hay un equipo conectado (Trabajo.qml). No toma el teclado: es del pasador de láminas y del
// botón grande. Studio.microfonos.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: raiz
    readonly property var m: Studio.microfonos
    readonly property var e: m.estado
    readonly property var equipo: e.equipo || ({})
    readonly property var habla: Array.from(e.asientos || []).find(a => a.alAire) || null
    readonly property var otros: Array.from(e.abiertos || []).filter(a => !a.alAire && a.nombre)
    readonly property var propuesta: e.propuesta || null
    readonly property bool frenado: (e.freno || "") !== ""
    readonly property bool cortado: equipo.estado === "sin_conexion"

    implicitHeight: 48
    radius: Theme.redondeo(14)
    color: propuesta ? Theme.tenida(Theme.destacado, 0.2) : Theme.panel
    border { width: propuesta ? 2 : 1; color: propuesta ? Theme.destacado : cortado ? Theme.warn : Theme.glassBorder }
    RowLayout {
        anchors { fill: parent; leftMargin: 14; rightMargin: 8 }
        spacing: 8
        Rectangle { width: 10; height: 10; radius: 5; color: raiz.cortado ? Theme.warn : raiz.habla || raiz.otros.length > 0 ? Theme.ok : Theme.textFaint }
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
            text: raiz.cortado ? qsTr("Se cortó la conexión con los micrófonos: manejalo a mano.")
                : raiz.equipo.estado !== "conectado" ? qsTr("Conectando los micrófonos…")
                : raiz.frenado ? raiz.e.freno
                : raiz.propuesta ? qsTr("%1 abrió su micrófono").arg(raiz.propuesta.nombre)
                : raiz.habla ? qsTr("Habla %1").arg(raiz.habla.nombre)
                : raiz.otros.length > 0 ? qsTr("Con el micrófono abierto:") : qsTr("Nadie abrió su micrófono.")
            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            ToolTip.visible: zona.containsMouse && truncated; ToolTip.delay: 400; ToolTip.text: text
            MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
        }
        GlassButton { objectName: "microfonos:dar"; compact: true; letra: 13; visible: !!raiz.propuesta && !raiz.frenado; active: true; activeColor: Theme.destacado
                      text: qsTr("Darle la palabra"); onClicked: raiz.m.darPalabraUi(raiz.propuesta.banca) }
        GlassButton { compact: true; letra: 13; visible: !!raiz.propuesta && !raiz.frenado; text: qsTr("Ahora no"); onClicked: raiz.m.descartarUi() }
        Repeater { // los demás abiertos: a mano, sin importar el modo
            model: raiz.propuesta || raiz.frenado || raiz.cortado ? [] : raiz.otros.slice(0, raiz.width < 560 ? 1 : 2)
            GlassButton { required property var modelData; compact: true; letra: 13; text: modelData.nombre; Accessible.name: qsTr("Darle la palabra a %1").arg(modelData.nombre)
                          ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: Accessible.name; onClicked: raiz.m.darPalabraUi(modelData.banca) }
        }
        GlassButton { compact: true; letra: 13; visible: !!raiz.habla && !raiz.propuesta; text: qsTr("Terminar"); Accessible.name: raiz.habla ? qsTr("%1 termina de hablar").arg(raiz.habla.nombre) : text; onClicked: raiz.m.terminarUi() }
        GlassButton {
            readonly property bool solo: (raiz.e.hace || {}).modo === "solo"
            compact: true; letra: 13; visible: raiz.width >= 480 && solo && !raiz.propuesta
            text: qsTr("Pasar a mano"); ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Que los micrófonos dejen de cambiar solos lo que se ve.")
            onClicked: raiz.m.configurarUi({ modo: "mano" })
        }
    }
}

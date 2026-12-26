// El marcador: los goles de cada equipo con un toque y en qué tiempo va. Maneja el gráfico
// «Marcador» de la escena (Studio.rotulador), que es lo que ve el público.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var r: Studio.rotulador
    readonly property var f: Array.from(r.fuentes).find(x => x.campos.some(c => c.clave === "golesLocal")) || null
    readonly property var v: f ? f.valores : ({})
    function poner(clave, valor) { r.setValor(f.id, clave, String(valor)); r.disparar(f.id, false) }

    Vacio { visible: !raiz.f; texto: qsTr("Este proyecto no tiene un marcador en sus escenas. Creá uno desde la plantilla «Partido» o pedíselo al asistente.") }

    component Equipo: Rectangle {
        id: equipo
        property string clave: ""
        property string goles: ""
        property color fondo: Theme.destacado
        readonly property color letra: Theme.sobre(fondo)
        readonly property int cuantos: parseInt(raiz.v[goles]) || 0
        Layout.fillWidth: true
        implicitHeight: 208
        radius: Theme.redondeo(18)
        color: fondo
        ColumnLayout {
            anchors { fill: parent; margins: 12 }
            spacing: 4
            TextInput {
                Layout.fillWidth: true
                horizontalAlignment: TextInput.AlignHCenter
                text: String(raiz.v[equipo.clave] || "").replace(/[‹›]/g, "")
                clip: true; selectByMouse: true
                Accessible.name: qsTr("Nombre del equipo")
                color: equipo.letra; font { family: Theme.font; pixelSize: 17; weight: Font.Bold }
                onEditingFinished: if (raiz.f && text !== String(raiz.v[equipo.clave] || "")) raiz.poner(equipo.clave, text)
            }
            Text { Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter
                   text: equipo.cuantos; color: equipo.letra; font { family: Theme.letraTitulo; pixelSize: 72; weight: Font.Bold } }
            GlassButton { Layout.fillWidth: true; implicitHeight: 44; active: true; letra: 16; activeColor: Theme.c ? Theme.c.acento : Theme.accent; text: qsTr("Gol"); onClicked: raiz.poner(equipo.goles, equipo.cuantos + 1) }
            Text {
                Layout.alignment: Qt.AlignHCenter
                opacity: equipo.cuantos > 0 ? 0.85 : 0
                text: qsTr("Quitar uno"); color: equipo.letra; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                MouseArea { anchors { fill: parent; margins: -8 } enabled: equipo.cuantos > 0; cursorShape: Qt.PointingHandCursor; onClicked: raiz.poner(equipo.goles, equipo.cuantos - 1) }
            }
        }
    }
    RowLayout {
        visible: !!raiz.f
        Layout.fillWidth: true
        spacing: 10
        Equipo { clave: "local"; goles: "golesLocal" }
        Equipo { clave: "visitante"; goles: "golesVisitante"; fondo: Theme.oscuro ? Theme.velo(0.14) : Theme.text }
    }
    RowLayout {
        visible: !!raiz.f
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: [qsTr("1T"), qsTr("ET"), qsTr("2T"), qsTr("Final")]
            delegate: GlassButton {
                required property string modelData
                Layout.fillWidth: true
                compact: true
                text: modelData
                active: raiz.v.tiempo === modelData
                onClicked: raiz.poner("tiempo", modelData)
            }
        }
    }
    Item { Layout.fillHeight: true }
}

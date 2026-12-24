// Los momentos del guion: qué ya pasó, qué está pasando y qué sigue. De costado (`tira`) o en lista.
// Tocar uno, con el guion corriendo, va ahí. Todo sale de Studio.linea.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool tira: false
    readonly property var linea: Studio.linea
    readonly property int actual: {
        for (let i = 0; i < linea.escaleta.length; ++i)
            if (linea.escaleta[i].pasos.some(p => p.estado === "alAire")) return i
        return -1
    }
    onActualChanged: seguir()
    function seguir() { if (actual >= 0) lista.positionViewAtIndex(actual, ListView.Contain) }
    Suscripcion { objetivo: raiz.linea; activa: raiz.visible }

    Vacio {
        visible: raiz.linea.escaleta.length === 0
        readonly property var trabajo: ApplicationWindow.window && ApplicationWindow.window.trabajo || ({})
        texto: trabajo.sinMomentos || (Studio.modulos.prendidos.asistente ? qsTr("Todavía no hay momentos. Cargalos en «Preparar» o pedíselos al asistente.")
                                                                          : qsTr("Todavía no hay momentos. Cargalos en «Preparar»."))
    }
    Item { visible: !raiz.tira && lista.count === 0; Layout.fillHeight: true } // el aviso, arriba
    ListView {
        id: lista
        onHeightChanged: raiz.seguir() // la columna se achicó: el de ahora sigue a la vista
        visible: count > 0
        Layout.fillWidth: true
        Layout.fillHeight: !raiz.tira
        Layout.preferredHeight: raiz.tira ? 62 : -1
        orientation: raiz.tira ? ListView.Horizontal : ListView.Vertical
        spacing: raiz.tira ? 8 : 4
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // La cantidad y no la lista: en vivo cambia cada segundo y rearmaría todas las filas.
        model: raiz.linea.escaleta.length
        delegate: Rectangle {
            id: momento
            required property int index
            readonly property var b: raiz.linea.escaleta[index] || ({ pasos: [] })
            readonly property bool ahora: index === raiz.actual
            readonly property bool hecho: b.pasos.length > 0 && b.pasos.every(p => p.estado === "pasado" || p.estado === "salteado")
            readonly property var alAire: b.pasos.find(p => p.estado === "alAire")
            readonly property var primero: b.pasos.find(p => p.estado !== "pasado" && p.estado !== "salteado")
            readonly property color letra: ahora ? Theme.sobre(Theme.destacado) : Theme.text
            function ir() { if (primero && !ahora && raiz.linea.corriendo) raiz.linea.irA(primero.id) }
            width: raiz.tira ? Math.max(150, (lista.width - 8 * (lista.count - 1)) / Math.max(1, lista.count)) : lista.width
            height: raiz.tira ? lista.height : 58
            radius: Theme.redondeo(14)
            color: ahora ? Theme.destacado : raton.containsMouse ? Theme.velo(0.08) : raiz.tira ? Theme.panel : "transparent"
            opacity: hecho ? 0.7 : 1
            activeFocusOnTab: true
            border { width: activeFocus ? 2 : 0; color: Theme.text }
            Accessible.role: Accessible.Button
            Accessible.name: b.nombre || ""
            Accessible.onPressAction: ir()
            Keys.onReturnPressed: ir()
            ColumnLayout {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 14 }
                spacing: 1
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: momento.b.nombre || ""
                    color: momento.letra
                    font { family: raiz.tira ? Theme.font : Theme.letraTitulo; pixelSize: raiz.tira ? 14 : 17; weight: Font.DemiBold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: momento.alAire ? momento.alAire.nombre : momento.hecho ? qsTr("Hecho")
                          : momento.b.presupuestoSeg > 0 ? qsTr("%n min", "", Math.max(1, Math.round(momento.b.presupuestoSeg / 60))) : ""
                    color: momento.letra; opacity: 0.8
                    font { family: Theme.font; pixelSize: 13 }
                }
            }
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true
                        cursorShape: raiz.linea.corriendo ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: momento.ir() }
        }
    }
}

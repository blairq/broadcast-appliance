// Las escenas, con su imagen: se toca una y sale. Primero las que usa el guion, en su orden; después
// las demás. El oficio elige cuáles van y en qué orden (`trabajo.escenas`, ver Trabajo.qml).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool tira: false
    readonly property var nombres: {
        const v = ApplicationWindow.window, r = v && v.trabajo && v.trabajo.escenas ? v.trabajo.escenas : ({})
        const todas = Array.from(v && v.escenas ? v.escenas : Studio.escenas.nombres), antes = []
        if (r.solo || r.orden) return todas // ya vienen en su orden
        for (const b of Studio.linea.escaleta)
            for (const p of b.pasos) {
                const e = p.mini ? p.mini.escena : ""
                if (e && todas.includes(e) && !antes.includes(e)) antes.push(e)
            }
        return antes.concat(todas.filter(e => !antes.includes(e)))
    }
    // El mismo orden no es una lista nueva: si no, cada segundo se rearmarían las miniaturas.
    property var orden: []
    onNombresChanged: if (JSON.stringify(nombres) !== JSON.stringify(orden)) orden = nombres
    Suscripcion { objetivo: Studio.linea; activa: raiz.visible }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: !raiz.tira
        Layout.preferredHeight: raiz.tira ? 104 : -1
        GridView {
            id: grilla
            anchors.fill: parent
            readonly property int columnas: raiz.tira ? 1 : Math.max(1, Math.floor(width / 130))
            flow: raiz.tira ? GridView.FlowTopToBottom : GridView.FlowLeftToRight
            // En tira se reparten el ancho; si no entran todas, la última queda a medias: se ve que hay más.
            readonly property real justas: width / Math.max(1, count)
            cellWidth: raiz.tira ? (justas >= 112 ? Math.min(190, justas) : width / (Math.floor(width / 122) + 0.5)) : Math.floor(width / columnas)
            cellHeight: raiz.tira ? 104 : Math.round(cellWidth * 0.56) + 26
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: raiz.orden
            delegate: Item {
                id: escena
                required property string modelData
                readonly property bool alAire: modelData === Studio.currentScene
                width: GridView.view.cellWidth; height: GridView.view.cellHeight
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: modelData
                Accessible.onPressAction: Studio.escenas.takeScene(modelData)
                Keys.onReturnPressed: Studio.escenas.takeScene(modelData)
                Rectangle {
                    anchors { fill: parent; rightMargin: 10; bottomMargin: raiz.tira ? 0 : 8 }
                    radius: Theme.redondeo(14)
                    color: escena.alAire ? Theme.destacado : Theme.panel
                    border { width: escena.alAire ? 3 : escena.activeFocus || raton.containsMouse ? 2 : 1
                             color: escena.alAire ? Theme.destacado : escena.activeFocus || raton.containsMouse ? Theme.text : Theme.glassBorder }
                    MiniaturaPaso {
                        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: nombre.top; margins: 4 }
                        radius: Theme.redondeo(10)
                        conEdad: false
                        mini: ({ fuente: "foto", clave: "", escena: escena.modelData })
                    }
                    Rectangle {
                        visible: escena.alAire
                        anchors { left: parent.left; top: parent.top; margins: 8 }
                        width: seVe.implicitWidth + 14; height: 20; radius: Theme.redondeo(10)
                        color: Studio.aire.transmitiendo ? Theme.live : Theme.destacado
                        Text { id: seVe; anchors.centerIn: parent; text: qsTr("Se ve"); color: Theme.sobre(parent.color)
                               font { family: Theme.font; pixelSize: 12; weight: Font.Bold } }
                    }
                    Text {
                        id: nombre
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 10; rightMargin: 10; bottomMargin: 4 }
                        height: 20
                        verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                        text: escena.modelData
                        color: escena.alAire ? Theme.sobre(Theme.destacado) : Theme.text
                        font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                    }
                }
                MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: Studio.escenas.takeScene(escena.modelData) }
            }
        }
        // Hay más para un costado: se toca y corre.
        component Mas: Rectangle {
            id: mas
            property int lado: 1
            width: 34; height: 34; radius: 17
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.text
            Text { anchors.centerIn: parent; text: mas.lado > 0 ? "›" : "‹"; color: Theme.bg; font { family: Theme.font; pixelSize: 22; weight: Font.Bold } }
            Accessible.role: Accessible.Button
            Accessible.name: lado > 0 ? qsTr("Más escenas") : qsTr("Escenas anteriores")
            Accessible.onPressAction: correr()
            function correr() { grilla.contentX = Math.max(0, Math.min(grilla.contentWidth - grilla.width, grilla.contentX + lado * grilla.width * 0.7)) }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mas.correr() }
        }
        Mas { objectName: "escenas:mas"; visible: raiz.tira && grilla.contentX + grilla.width < grilla.contentWidth - 12; anchors { right: parent.right; rightMargin: 6 } }
        Mas { lado: -1; visible: raiz.tira && grilla.contentX > 12; anchors { left: parent.left; leftMargin: 6 } }
    }
}

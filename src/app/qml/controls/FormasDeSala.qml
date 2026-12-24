// Cómo es la sala: las formas estándar, cada una con su dibujo. Elegir una acomoda a todos
// (asamblea/Cuerpo::setRecinto con `forma`); después se retoca arrastrando las bancas. Vale para la
// ventana, el tablero de la votación y la página, y queda para las sesiones que siguen.
import QtQuick
import QtQuick.Controls
import BA

Flow {
    id: raiz
    spacing: 8
    readonly property string forma: Studio.cuerpo.recinto.forma || ""
    signal fallo(string error)
    /// Cada dibujo: dónde van los puntos, de 0 a 1.
    readonly property var formas: [
        { v: "hemiciclo", t: qsTr("Hemiciclo"), p: [[.08, .8], [.14, .5], [.3, .26], [.5, .18], [.7, .26], [.86, .5], [.92, .8], [.33, .8], [.38, .58], [.5, .5], [.62, .58], [.67, .8]] },
        { v: "herradura", t: qsTr("Herradura"), p: [[.2, .85], [.2, .62], [.22, .38], [.36, .18], [.5, .12], [.64, .18], [.78, .38], [.8, .62], [.8, .85]] },
        { v: "enfrentadas", t: qsTr("Enfrentadas"), p: [[.1, .15], [.1, .4], [.1, .65], [.28, .15], [.28, .4], [.28, .65], [.72, .15], [.72, .4], [.72, .65], [.9, .15], [.9, .4], [.9, .65]] },
        { v: "filas", t: qsTr("Filas"), p: [[.14, .15], [.38, .15], [.62, .15], [.86, .15], [.14, .4], [.38, .4], [.62, .4], [.86, .4], [.14, .65], [.38, .65], [.62, .65], [.86, .65]] },
        { v: "mesa", t: qsTr("Mesa"), p: [[.34, .78], [.34, .55], [.34, .32], [.5, .12], [.66, .32], [.66, .55], [.66, .78]] } ]
    Repeater {
        model: raiz.formas
        delegate: Rectangle {
            id: boton
            required property var modelData
            readonly property bool puesta: raiz.forma === modelData.v
            readonly property color tinta: puesta ? Theme.sobre(Theme.destacado) : Theme.text
            width: Math.max(86, nombre.implicitWidth + 20); height: 74
            radius: Theme.redondeo(10)
            color: puesta ? Theme.destacado : zona.containsMouse ? Theme.velo(0.12) : Theme.velo(0.06)
            border { width: activeFocus ? 2 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: modelData.t
            Accessible.onPressAction: elegir()
            Keys.onReturnPressed: elegir()
            Keys.onSpacePressed: elegir()
            function elegir() {
                const poner = () => raiz.fallo(Studio.cuerpo.editarRecinto({ forma: modelData.v }))
                if (raiz.forma !== "a_mano") { poner(); return }
                ApplicationWindow.window.confirm({ title: qsTr("¿Acomodar todas de nuevo?"), text: qsTr("Las bancas que moviste a mano pierden su lugar."),
                                                   accept: qsTr("Acomodar"), reject: qsTr("Cancelar"), action: poner })
            }
            Item {
                id: dibujo
                anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 7 }
                width: 56; height: 40
                Repeater {
                    model: boton.modelData.p
                    delegate: Rectangle { required property var modelData; width: 6; height: 6; radius: 2; color: boton.tinta
                                          x: modelData[0] * dibujo.width - 3; y: modelData[1] * dibujo.height - 3 }
                }
                // La mesa de la presidencia, abajo y al centro.
                Rectangle { width: 14; height: 4; radius: 2; color: boton.tinta; opacity: 0.6; x: dibujo.width / 2 - 7; y: dibujo.height - 4 }
            }
            Text { id: nombre; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 }
                   text: boton.modelData.t; color: boton.tinta; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
            MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: boton.elegir() }
        }
    }
}

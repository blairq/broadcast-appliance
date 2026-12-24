// Las preguntas que escriben los alumnos, la más votada primero. Mostrar una la pone en la pantalla del aula sin el
// nombre de quien la hizo: acá sí se ve, para saber a quién se le contesta. De fábrica, el curso ve cada una recién
// cuando el docente la deja.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var pub: Studio.publico
    readonly property var ventana: Window.window
    readonly property var orden: ({ al_aire: 0, elegida: 1, nueva: 2 })
    readonly property var abiertas: Array.from(pub.preguntas).filter(p => p.estado in orden)
        .sort((a, b) => orden[a.estado] - orden[b.estado] || (b.votos || 0) - (a.votos || 0))
    dato: abiertas.length > 0 ? String(abiertas.length) : ""
    Suscripcion { objetivo: raiz.pub; activa: raiz.visible }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            checked: raiz.ventana ? raiz.ventana.moderarPreguntas : true
            onToggled: (si) => raiz.ventana.elegirModerar(si)
            Accessible.role: Accessible.CheckBox
            Accessible.name: qsTr("Las reviso antes de que las vea el curso")
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Las reviso antes de que las vea el curso")
               color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
    }
    Vacio { visible: raiz.abiertas.length === 0; texto: qsTr("Cuando alguien escriba una pregunta en la página de la clase, aparece acá.") }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.abiertas
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property bool puesta: modelData.estado === "al_aire"
            /// Todavía la ve solo quien la escribió.
            readonly property bool espera: !!raiz.ventana && raiz.ventana.moderarPreguntas && modelData.estado === "nueva"
            readonly property color letra: puesta ? Theme.sobre(Theme.destacado) : Theme.text
            width: ListView.view.width
            height: cuerpo.implicitHeight + 22
            radius: Theme.redondeo(14)
            color: puesta ? Theme.destacado : Theme.panel
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 11 }
                spacing: 6
                Text {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText // la escribe cualquiera
                    wrapMode: Text.Wrap; maximumLineCount: 4; elide: Text.ElideRight
                    text: fila.modelData.texto
                    color: fila.letra; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: (fila.modelData.nombre || qsTr("Sin nombre")) + (fila.modelData.votos > 0 ? " · " + qsTr("%n voto", "", fila.modelData.votos) : "")
                          + (fila.espera ? " · " + qsTr("el curso no la ve") : "")
                    color: fila.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 13 }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { compact: true; visible: !fila.puesta; text: qsTr("Mostrarla")
                                  onClicked: { raiz.pub.moderar("al_aire", fila.modelData.id); if (!raiz.ventana.seVeEnElAula) raiz.ventana.verEnElAula() } }
                    GlassButton { compact: true; visible: fila.espera; text: qsTr("Que la vean"); onClicked: raiz.pub.moderar("elegir", fila.modelData.id) }
                    GlassButton { compact: true; visible: !fila.puesta; text: qsTr("Descartar"); onClicked: raiz.pub.moderar("descartar", fila.modelData.id) }
                    GlassButton { compact: true; visible: fila.puesta; active: true; activeColor: Theme.panel; text: qsTr("Respondida")
                                  onClicked: { raiz.pub.moderar("responder", fila.modelData.id); if (raiz.ventana.seVeEnElAula) raiz.ventana.verEnElAula() } }
                }
            }
        }
    }
}

// Las preguntas del público, la más votada primero: se muestra una y, contestada, se marca.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var pub: Studio.publico
    readonly property var orden: ({ al_aire: 0, elegida: 1, nueva: 2 })
    readonly property var abiertas: Array.from(pub.preguntas).filter(p => p.estado in orden)
        .sort((a, b) => orden[a.estado] - orden[b.estado] || (b.votos || 0) - (a.votos || 0))
    dato: abiertas.length > 0 ? String(abiertas.length) : ""
    // «Mostrarla» la pone en la imagen con el gráfico de la pregunta: el de la escena que se ve o, si no
    // está ahí, el de otra. Sin ninguno queda marcada (y se ve en la página del evento).
    readonly property var grafico: {
        const l = Array.from(Studio.rotulador.fuentes).filter(f => f.campos.some(c => c.clave === "pregunta"))
        return l.find(f => f.escenaAlAire) || l[0] || null
    }
    function mostrar(p) {
        pub.moderar("al_aire", p.id)
        if (!grafico) return
        Studio.rotulador.setValor(grafico.id, "pregunta", p.texto)
        Studio.rotulador.setValor(grafico.id, "quien", pub.nombresALaVista === false ? "" : p.nombre || qsTr("Anónimo"))
        Studio.rotulador.disparar(grafico.id, false)
    }
    function respondida(p) {
        pub.moderar("responder", p.id)
        if (grafico) Studio.rotulador.ocultar(grafico.id)
    }
    Suscripcion { objetivo: raiz.pub; activa: raiz.visible }

    Vacio { visible: raiz.abiertas.some(p => p.estado === "al_aire") && (!raiz.grafico || !raiz.grafico.escenaAlAire)
            texto: raiz.grafico ? qsTr("La pregunta se ve en la escena «%1».").arg(raiz.grafico.escena)
                                : qsTr("Para que se vea en la imagen, sumá el gráfico «Pregunta» a una escena.") }
    Vacio { visible: raiz.abiertas.length === 0; texto: qsTr("Cuando alguien pregunte, aparece acá.") }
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
                    wrapMode: Text.WordWrap; maximumLineCount: 4; elide: Text.ElideRight
                    text: fila.modelData.texto
                    color: fila.letra; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: (fila.modelData.nombre || qsTr("Anónimo")) + (fila.modelData.votos > 0 ? " · " + qsTr("%n voto", "", fila.modelData.votos) : "")
                    color: fila.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 13 }
                }
                RowLayout {
                    spacing: 6
                    GlassButton { compact: true; visible: !fila.puesta; text: qsTr("Mostrarla"); onClicked: raiz.mostrar(fila.modelData) }
                    GlassButton { compact: true; visible: !fila.puesta; text: qsTr("Descartar"); onClicked: raiz.pub.moderar("descartar", fila.modelData.id) }
                    GlassButton { compact: true; visible: fila.puesta; active: true; activeColor: Theme.panel; text: qsTr("Respondida"); onClicked: raiz.respondida(fila.modelData) }
                }
            }
        }
    }
}

// El reloj del orador: una página que se abre en una tableta o un televisor frente al escenario, o en
// la computadora de quien habla a distancia. Cambia sola con la agenda.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var dir: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento : ({})
    readonly property var salas: [...new Set(((Studio.oficio.vista.privado || {}).charlas || []).map(c => c.sala))]
    function url(base, sala) { return base.replace(/\/(evento\/?)?$/, "") + "/evento/_/propio/reloj.html" + (sala ? "?sala=" + encodeURIComponent(sala) : "") }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Ponelo frente al escenario, en una tableta o un televisor, y pasáselo a quien habla a distancia. Avisa a los 5 minutos y cuando empiezan las preguntas.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Text {
        visible: !raiz.dir.local && !raiz.dir.remoto
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Todavía no hay dirección: generá la página del evento.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
    }
    Repeater {
        model: raiz.salas.length > 0 ? raiz.salas : [""]
        delegate: ColumnLayout {
            id: sala
            required property string modelData
            visible: !!raiz.dir.local || !!raiz.dir.remoto
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 6
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: sala.modelData || qsTr("Reloj"); textFormat: Text.PlainText
                   color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                GlassButton { visible: !!raiz.dir.local; compact: true; text: qsTr("QR para la sala")
                              onClicked: Studio.mostrarQr(raiz.url(raiz.dir.local, sala.modelData), qsTr("Reloj del orador"), "", "verde") }
                GlassButton { visible: !!raiz.dir.remoto; compact: true; text: qsTr("Copiar para quien está lejos")
                              onClicked: { Studio.copiar(raiz.url(raiz.dir.remoto, sala.modelData)); Studio.notify(qsTr("Enlace copiado"), "ok") } }
            }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

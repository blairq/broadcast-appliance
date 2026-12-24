// Una encuesta rápida para el público: la pregunta y las opciones, y se contesta desde la página del
// evento. El resultado se ve en «Trabajo», en «Encuesta» (Votacion.qml), y ahí mismo se cierra.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.publico.votacion || ({})
    readonly property var opciones: opcionesTexto.text.split("\n").map(x => x.trim()).filter(x => x !== "")
    dato: v.abierta ? qsTr("abierta") : ""
    Suscripcion { objetivo: Studio.publico; activa: raiz.visible }

    TextField {
        id: pregunta
        visible: !raiz.v.abierta
        Layout.fillWidth: true
        maximumLength: 200
        placeholderText: qsTr("¿Qué querés preguntar?")
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 14 }
        Accessible.name: placeholderText
    }
    ScrollView {
        visible: !raiz.v.abierta
        Layout.fillWidth: true
        Layout.preferredHeight: 84
        TextArea {
            id: opcionesTexto
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 14 }
            placeholderText: qsTr("Una opción por línea")
            background: Rectangle { radius: Theme.redondeo(10); color: Theme.field; border.color: opcionesTexto.activeFocus ? Theme.text : Theme.glassBorder }
            Accessible.name: qsTr("Las opciones, una por línea")
        }
    }
    GlassButton {
        visible: !raiz.v.abierta
        text: qsTr("Abrir la encuesta"); active: enabled
        enabled: pregunta.text.trim() !== "" && raiz.opciones.length >= 2
        onClicked: { Studio.publico.abrirVotacion(pregunta.text.trim(), raiz.opciones, "encuesta", false, true); pregunta.clear(); opcionesTexto.clear() }
    }
    Text {
        visible: raiz.v.abierta === true
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: raiz.v.pregunta || ""
        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
    }
    GlassButton { visible: raiz.v.abierta === true; text: qsTr("Cerrar la encuesta"); onClicked: Studio.publico.cerrarVotacion() }
    Item { Layout.fillHeight: true }
}

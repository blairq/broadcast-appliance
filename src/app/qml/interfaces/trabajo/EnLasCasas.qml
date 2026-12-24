// Lo que reciben quienes la siguen desde lejos: taparlo un rato si la familia pidió que una parte no salga,
// y marcar un momento para darle después su video. Tapa CelebracionEnCurso, que mira `tapado`.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    peso: implicitHeight / 100 // lo que ocupa: abajo, el sonido se queda con lo que sobra
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property bool tapado: vista.tapado === true
    readonly property string marcando: vista.marcando || ""
    /// Hay una placa al aire que no puso este oficio: la de espera «Ya empezamos», antes de empezar.
    readonly property bool enEspera: !tapado && !!Studio.salidas && !!Studio.salidas.placa && Studio.salidas.placa.placa === true
    property string error: ""
    function hacer(accion, datos) { if (oficio) error = String(oficio.hacer(accion, Object.assign({ sinDeshacer: true }, datos)) || "") }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.tapado ? qsTr("No se ve ni se oye. Tampoco queda en la grabación.")
              : raiz.enEspera ? qsTr("Ven la placa de espera. Lo de la sala no sale hasta «Empezar de verdad».")
              : qsTr("Se ve y se oye. Si una parte no se transmite, tapala.")
        color: raiz.tapado || raiz.enEspera ? Theme.amber : Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: raiz.tapado ? Font.DemiBold : Font.Normal }
    }
    GlassButton {
        objectName: "trabajo:tapar"
        Layout.fillWidth: true; implicitHeight: 44; letra: 14
        active: raiz.tapado; activeColor: Theme.amber
        text: raiz.tapado ? qsTr("Volver a mostrar") : qsTr("Tapar un rato")
        onClicked: raiz.hacer("tapar", { si: !raiz.tapado })
    }
    GlassButton {
        objectName: "trabajo:marcar"
        Layout.fillWidth: true; implicitHeight: 44; letra: 14
        enabled: Studio.aire.recording
        active: raiz.marcando !== ""
        text: raiz.marcando !== "" ? qsTr("Terminó este momento") : qsTr("Marcar este momento")
        onClicked: raiz.hacer("marcar", {})
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.error !== "" ? raiz.error
              : raiz.marcando !== "" ? qsTr("Se está marcando: %1").arg(raiz.marcando)
              : Studio.aire.recording ? qsTr("Para darle después su video a la familia.") : qsTr("Los momentos se marcan mientras se graba.")
        color: raiz.error !== "" ? Theme.warn : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
}

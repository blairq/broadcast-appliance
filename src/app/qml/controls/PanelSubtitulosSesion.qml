// Los subtítulos de una sesión, con un solo interruptor: transcribe el sonido elegido y lo manda
// como subtítulo del vivo, que quien mira prende en su reproductor. Los nombres de los integrantes
// se escriben como en su lista. Lo mismo queda en un archivo para quien toma nota.
//
// Con la sesión reservada no se transcribe nada (AsambleaViewModel::reservarSesion).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    spacing: 14
    readonly property var voz: Studio.voz
    readonly property var cc: Studio.cc ? Studio.cc.estadoCc : ({})
    readonly property var fuentes: (Studio.audio ? Studio.audio.sources : []).map(x => x.nombre)
    readonly property var escucha: (voz ? voz.fuentesTexto : []).find(x => x.modo === "continuo")
    readonly property bool prendido: !!escucha && !!cc.activo
    readonly property var flujo: (Studio.flujos ? Studio.flujos.flujos : []).find(f => !!escucha && f.nombre === cc.flujo)
    /// Los modelos que escuchan, si todavía no se bajaron (se usan sin internet).
    readonly property var faltan: (Studio.modelos ? Studio.modelos.catalogo : []).filter(m => /parakeet|silero/i.test(m.repo) && !m.instalado)
    property string error: ""

    function prender() {
        const fuente = fuentes[cual.currentIndex] || ""
        error = voz.setTexto(fuente, "continuo")
        if (error !== "") return
        const nuevo = voz.fuentesTexto.find(x => x.fuente === fuente && x.modo === "continuo")
        Studio.asistente.vocabularioDelCuerpoUi()
        Studio.cc.activar({ flujo: (nuevo && nuevo.flujo) || fuente, metodo: "608" })
    }
    function apagar() {
        Studio.cc.desactivar()
        if (escucha) voz.setTexto(escucha.fuente, "")
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Lo que se dice sale escrito en el vivo. Quien mira los prende con el botón CC de su reproductor.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Text { visible: raiz.faltan.length === 0; text: qsTr("Qué sonido se escucha"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    ComboBox {
        id: cual
        Layout.fillWidth: true
        visible: raiz.faltan.length === 0
        enabled: !raiz.prendido
        model: raiz.fuentes
        currentIndex: Math.max(0, raiz.fuentes.indexOf(raiz.escucha ? raiz.escucha.fuente : ""))
        Accessible.name: qsTr("Qué sonido se escucha")
    }
    GlassButton {
        visible: raiz.faltan.length === 0
        enabled: raiz.prendido || raiz.fuentes.length > 0
        active: !raiz.prendido
        text: raiz.prendido ? qsTr("Apagar los subtítulos") : qsTr("Prender los subtítulos")
        onClicked: raiz.prendido ? raiz.apagar() : raiz.prender()
    }
    GlassButton {
        visible: raiz.faltan.length > 0 && !Studio.modelos.descargando
        active: true
        text: qsTr("Bajar lo que hace falta")
        onClicked: raiz.faltan.forEach(m => Studio.modelos.descargar(m.repo))
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: text !== ""
        text: raiz.error !== "" ? raiz.error
              : raiz.faltan.length > 0 ? (Studio.modelos.descargando ? Studio.modelos.textoDescarga : qsTr("Se baja una sola vez y después anda sin internet. Hacelo con tiempo."))
              : raiz.fuentes.length === 0 ? qsTr("Todavía no hay ningún micrófono en las escenas.")
              : raiz.prendido && raiz.flujo && raiz.flujo.ultima ? qsTr("Lo último: «%1»").arg(raiz.flujo.ultima)
              : raiz.prendido ? qsTr("Escuchando. Decí algo para probar.") : ""
        color: raiz.error !== "" ? Theme.live : Theme.text; font { family: Theme.font; pixelSize: 14 }
    }
    Item { Layout.fillHeight: true }
}

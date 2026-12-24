// Los subtítulos de una sesión, con un solo interruptor: transcribe el sonido elegido y lo deja escrito
// en un archivo, para quien toma nota. Con la dirección de subtítulos de YouTube, además salen en el
// vivo. Los nombres de los integrantes se escriben como en su lista.
//
// En sesión reservada y en cuarto intermedio no se transcribe nada (AsambleaViewModel::frenarGuardado).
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
    readonly property bool prendido: !!escucha
    /// ¿Quien mira el vivo los puede ver?
    readonly property bool llega: !!cc.activo && !!cc.llega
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
        const pegada = direccion.text.trim()
        if (pegada === "" && !cc.url_youtube) return
        const c = { flujo: (nuevo && nuevo.flujo) || fuente, metodo: "youtube_http" }
        if (pegada !== "") c.url = pegada
        Studio.cc.activar(c)
        direccion.clear()
    }
    function apagar() {
        if (cc.activo) Studio.cc.desactivar()
        if (escucha) voz.setTexto(escucha.fuente, "")
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Lo que se dice queda escrito en un archivo, para el acta. Para que además salga en el vivo de YouTube, pegá la dirección de subtítulos.")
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
    Text { visible: raiz.faltan.length === 0 && !raiz.prendido; text: qsTr("Dirección de subtítulos de YouTube (si querés que salgan)"); Layout.fillWidth: true; wrapMode: Text.WordWrap
           color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    TextField {
        id: direccion
        Layout.fillWidth: true
        visible: raiz.faltan.length === 0 && !raiz.prendido
        placeholderText: raiz.cc.url_youtube ? qsTr("Ya está guardada") : "http://upload.youtube.com/closedcaption?…"
        placeholderTextColor: Theme.textDim; color: Theme.text; font { family: Theme.font; pixelSize: 14 }
        Accessible.name: qsTr("Dirección de subtítulos de YouTube")
    }
    Text { visible: direccion.visible && !raiz.cc.url_youtube; Layout.fillWidth: true; wrapMode: Text.WordWrap
           text: qsTr("Está en YouTube Studio, en la transmisión: Subtítulos, «Publicar subtítulos en la URL».")
           color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    GlassButton {
        visible: raiz.faltan.length === 0
        enabled: raiz.prendido || raiz.fuentes.length > 0
        active: enabled && !raiz.prendido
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
    Text { visible: raiz.prendido && raiz.error === ""; Layout.fillWidth: true; wrapMode: Text.WordWrap
           text: raiz.llega ? qsTr("Salen en el vivo de YouTube: quien mira los prende con el botón CC.") : qsTr("Quedan en un archivo. En el vivo no salen.")
           color: raiz.llega ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    Item { Layout.fillHeight: true }
}

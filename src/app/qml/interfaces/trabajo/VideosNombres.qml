// El video de cada egresado, para su familia: se separa de la grabación donde quedó anotado su nombre
// (Studio.oficio, `cortes`; corta Studio.cortador). A quien no tiene permiso de imagen no se lo separa.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cortador: Studio.cortador
    readonly property var cortes: Array.from((Studio.oficio.vista.privado || {}).cortes || [])
    readonly property var separables: cortes.filter(c => c.imagen !== "no")
    readonly property var pendientes: separables.filter(c => !["listo", "espera", "cortando"].includes(trabajo(c.id).estado))
    readonly property int listos: separables.filter(c => trabajo(c.id).estado === "listo").length
    property string error: ""
    readonly property Complemento fotos: Complemento { plugin: "fotos-egresados"; onAndandoChanged: if (andando && raiz.pedidas) raiz.sacar() }
    property bool pedidas: false
    function porQue(f) {
        return f.problema === "rapido" ? qsTr("%1 pasó muy rápido para sacarle una foto sin mostrar a otra persona.").arg(f.quien)
             : f.problema === "oscuro" ? qsTr("El momento de %1 está oscuro.").arg(f.quien)
             : f.problema === "grabando" ? qsTr("Dejá de grabar para sacar las fotos.")
             : qsTr("No se pudo con %1: %2").arg(f.quien || "").arg(f.problema)
    }
    readonly property bool sacando: fotos.dice.fase === "sacando"
    /// El plugin se prende recién acá, la primera vez que se piden.
    function sacar() {
        pedidas = !fotos.andando
        if (pedidas) fotos.prender(true)
        else fotos.pedir("sacar", { carpeta: qsTr("Fotos de egresados") })
    }
    function trabajo(id) { return cortador.trabajos[id] || ({ estado: "", ruta: "", error: "" }) }
    function separar(c) {
        error = cortador.cortar(c.id, c.archivo, c.desde, c.hasta, c.grupo ? c.grupo + " - " + c.nombre : c.nombre, qsTr("Egresados"))
        return error === ""
    }
    dato: cortes.length > 0 ? qsTr("%1 de %2").arg(listos).arg(separables.length) : ""

    Vacio {
        visible: raiz.cortes.length === 0
        texto: qsTr("Grabá el acto y nombrá a cada uno con el botón grande: acá vas a poder separar el video de cada familia.")
    }
    Text {
        visible: Studio.aire.recording && raiz.cortes.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Dejá de grabar para separar los videos.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    RowLayout {
        visible: raiz.cortes.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Separar un video por egresado"); active: enabled; enabled: !Studio.aire.recording && raiz.pendientes.length > 0
                      onClicked: { for (const c of raiz.pendientes) if (!raiz.separar(c)) break } }
        GlassButton { visible: raiz.cortador.ocupado; text: qsTr("Cancelar"); onClicked: raiz.cortador.cancelar() }
    }
    RowLayout {
        visible: raiz.cortes.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Sacar las mejores fotos"); enabled: !Studio.aire.recording && !raiz.sacando && (!raiz.pedidas || raiz.fotos.error !== "") && raiz.separables.length > 0
                      onClicked: raiz.sacar() }
        GlassButton { visible: raiz.sacando; text: qsTr("Cancelar"); onClicked: raiz.fotos.pedir("cancelar") }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
            readonly property var f: raiz.fotos.dice
            text: raiz.fotos.error !== "" ? raiz.fotos.error
                  : raiz.pedidas ? qsTr("Preparando…")
                  : raiz.sacando ? qsTr("Fotos de %1 de %2").arg(f.hechas || 0).arg(f.total || 0)
                  : f.problema ? qsTr("Fotos de %1 de %2").arg(f.hechas || 0).arg(f.total || 0) + ". " + raiz.porQue(f)
                  : f.fase === "listo" ? qsTr("Fotos de %1 de %2").arg(f.hechas || 0).arg(f.total || 0) + ". " + qsTr("Están en %1").arg(f.carpeta || "")
                  : qsTr("Hasta tres por persona, las más nítidas de su momento. Elegí vos: no mira si alguien cerró los ojos.")
            color: raiz.fotos.error !== "" || (!raiz.sacando && f.problema) ? Theme.live : Theme.textDim
            font { family: Theme.font; pixelSize: 14 }
        }
    }
    Text {
        visible: raiz.error !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.error
        color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    ListView {
        visible: count > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: 200
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        model: raiz.cortes
        delegate: RowLayout {
            id: una
            required property var modelData
            readonly property var t: raiz.trabajo(modelData.id)
            width: ListView.view.width - 12
            height: 44
            spacing: 10
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.modelData.nombre
                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text {
                Layout.maximumWidth: parent.width * 0.5; elide: Text.ElideRight; textFormat: Text.PlainText
                text: una.modelData.imagen === "no" ? qsTr("Sin permiso de imagen: no se separa")
                      : una.t.estado === "error" ? una.t.error
                      : una.t.estado === "espera" ? qsTr("En la fila")
                      : una.t.estado === "cortando" ? qsTr("Separando…")
                      : una.t.estado === "listo" ? qsTr("Listo")
                      : qsTr("De %1 a %2").arg(Theme.mmss(una.modelData.desde)).arg(Theme.mmss(una.modelData.hasta))
                color: una.t.estado === "error" ? Theme.live : una.t.estado === "listo" ? Theme.ok : Theme.textDim
                font { family: Theme.font; pixelSize: 14 }
            }
        }
    }
    Item { visible: raiz.cortes.length === 0; Layout.fillHeight: true }
}

// Poner algo a votación: qué, cómo se vota y qué mayoría hace falta. Se abre cuando lo ordena la
// presidencia. Studio.asamblea.sesion.votacionAbrirUi.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Popup {
    id: pop
    readonly property var sesion: Studio.asamblea.sesion
    readonly property var q: Studio.quorum.estado
    property int punto: 0
    /// El punto con el que se abrió: a él, o a ninguno, se le asigna el resultado.
    property var actual: null
    property string metodo: "nominal"
    readonly property var mayorias: [
        { v: "simple", t: qsTr("Simple: más votos a favor que en contra") }, { v: "absoluta", t: qsTr("Absoluta: más de la mitad de los presentes") },
        { v: "absoluta_miembros", t: qsTr("Absoluta del cuerpo: más de la mitad de los miembros") }, { v: "dos_tercios_presentes", t: qsTr("Dos tercios de los presentes") },
        { v: "dos_tercios_miembros", t: qsTr("Dos tercios de los miembros") }, { v: "tres_cuartos_presentes", t: qsTr("Tres cuartos de los presentes") },
        { v: "tres_cuartos_miembros", t: qsTr("Tres cuartos de los miembros") } ]
    function abrirCon(p) {
        punto = p ? p.n : 0
        actual = p
        metodo = "nominal"
        asunto.text = p ? (p.expediente ? qsTr("Expte. %1: %2").arg(p.expediente).arg(p.titulo) : p.titulo) : ""
        const m = p && p.mayoria ? p.mayoria : q.mayoria
        mayoria.currentIndex = Math.max(0, mayorias.findIndex(x => x.v === m))
        open()
        if (!p) asunto.forceActiveFocus()
    }
    function empezar() {
        if (sesion.votacionAbrirUi({ asunto: asunto.text.trim(), punto: punto, metodo: metodo, mayoria: mayorias[mayoria.currentIndex].v, sin_quorum: q.hay_quorum ? "" : minoria.text.trim() })) close()
    }
    modal: true
    padding: 22
    width: 540
    anchors.centerIn: Overlay.overlay
    background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
    component Rotulo: Text { color: Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    contentItem: ColumnLayout {
        spacing: 10
        Text { text: pop.punto > 0 ? qsTr("Poner a votación el punto %1").arg(pop.punto) : qsTr("Votar una moción")
               color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
        RowLayout {
            visible: !!pop.actual
            spacing: 8
            Rotulo { text: qsTr("El resultado es") }
            GlassButton { compact: true; text: pop.actual ? qsTr("del punto %1").arg(pop.actual.n) : ""; active: pop.punto > 0; activeColor: Theme.destacado; onClicked: pop.punto = pop.actual.n }
            GlassButton { compact: true; text: qsTr("de una moción, sin punto"); active: pop.punto === 0; activeColor: Theme.destacado
                          onClicked: { pop.punto = 0; asunto.clear(); asunto.forceActiveFocus() } }
        }
        Rotulo { text: qsTr("Qué se vota (así va al acta)") }
        TextField { id: asunto; Layout.fillWidth: true; color: Theme.text; placeholderText: qsTr("Moción de apartarse del reglamento"); placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 16 } Accessible.name: qsTr("Qué se vota") }
        Rotulo { Layout.topMargin: 6; text: qsTr("Cómo se vota") }
        RowLayout {
            spacing: 8
            Repeater {
                model: [ { v: "nominal", t: qsTr("Nominal") }, { v: "mano", t: qsTr("A mano alzada") }, { v: "secreta", t: qsTr("Secreta") } ]
                delegate: GlassButton { required property var modelData; implicitHeight: 44; text: modelData.t; active: pop.metodo === modelData.v; activeColor: Theme.destacado; onClicked: pop.metodo = modelData.v }
            }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
               // Con la central conectada, o en reserva, la votación no va a los celulares.
               text: pop.metodo === "nominal" ? (pop.sesion.estado.estado === "reservada"
                         ? qsTr("Cargás el voto de cada banca. En reserva la votación no va a los celulares: a los que están a distancia tomales el voto de viva voz y cargalo vos.")
                         : Studio.dcn && Studio.dcn.conectada
                         ? qsTr("Cargás el voto de cada banca. Con la central conectada, la votación no va a los celulares: a los que están a distancia tomales el voto de viva voz y cargalo vos. Se publica cómo votó cada uno.")
                         : qsTr("Cargás el voto de cada banca. Los que están a distancia votan desde su celular. Se publica cómo votó cada uno."))
                     : pop.metodo === "mano" ? qsTr("Contás las manos y cargás los totales.") : qsTr("Cargás los totales de la urna. No queda registro de quién votó qué. Los que están a distancia no pueden votar en secreto.")
               color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Rotulo { Layout.topMargin: 6; text: qsTr("Mayoría que hace falta") }
        ComboBox { id: mayoria; Layout.fillWidth: true; textRole: "t"; model: pop.mayorias; font { family: Theme.font; pixelSize: 15 } }
        Rotulo { Layout.topMargin: 6; visible: !pop.q.hay_quorum; color: Theme.live; text: qsTr("No hay quórum. Para votar igual, escribí el motivo:") }
        TextField { id: minoria; visible: !pop.q.hay_quorum; Layout.fillWidth: true; color: Theme.text; font { family: Theme.font; pixelSize: 16 } Accessible.name: qsTr("Motivo") }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: 10
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Abrila cuando la presidencia lo ordene."); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { implicitHeight: 44; text: qsTr("Cancelar"); onClicked: pop.close() }
            GlassButton { implicitHeight: 44; text: qsTr("Abrir la votación"); active: true; activeColor: Theme.destacado
                          enabled: asunto.text.trim() !== "" && (pop.q.hay_quorum || minoria.text.trim() !== ""); onClicked: pop.empezar() }
        }
    }
}

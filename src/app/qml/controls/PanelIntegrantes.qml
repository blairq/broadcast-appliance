// Quién integra el cuerpo, en qué banca se sienta y con qué reglas se sesiona: lo que se carga una
// vez y sirve para todas las sesiones. La lista entera se edita en PanelCuerpo; las bancas, en
// RecintoGrilla; el quórum y la mayoría de siempre, en Studio.quorum.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    spacing: 12
    readonly property var cu: Studio.cuerpo
    readonly property var q: Studio.quorum.estado
    readonly property int conBanca: cu.integrantes.filter(i => (i.banca || "") !== "").length
    readonly property var mayorias: [
        { v: "simple", t: qsTr("Mayoría simple") }, { v: "absoluta", t: qsTr("Mayoría absoluta de los presentes") },
        { v: "absoluta_miembros", t: qsTr("Mayoría absoluta de los miembros") }, { v: "dos_tercios_presentes", t: qsTr("Dos tercios de los presentes") },
        { v: "dos_tercios_miembros", t: qsTr("Dos tercios de los miembros") }, { v: "tres_cuartos_presentes", t: qsTr("Tres cuartos de los presentes") },
        { v: "tres_cuartos_miembros", t: qsTr("Tres cuartos de los miembros") } ]

    Flow {
        Layout.fillWidth: true
        spacing: 12
        GlassButton { implicitHeight: 44; active: raiz.cu.integrantes.length === 0; text: raiz.cu.integrantes.length === 0 ? qsTr("Cargar integrantes…") : qsTr("Integrantes (%1)…").arg(raiz.cu.integrantes.length)
                      onClicked: cuerpo.open() }
        GlassButton { implicitHeight: 44; visible: raiz.cu.integrantes.length > 0; text: qsTr("Entrar a distancia…"); onClicked: remotas.open() }
        Column {
            Text { text: qsTr("Mayoría de siempre"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            ComboBox {
                width: 290; textRole: "t"; model: raiz.mayorias
                currentIndex: Math.max(0, raiz.mayorias.findIndex(m => m.v === raiz.q.mayoria))
                Accessible.name: qsTr("Mayoría de siempre")
                onActivated: i => Studio.quorum.setReglaUi({ mayoria: raiz.mayorias[i].v })
            }
        }
        Column {
            Text { text: qsTr("Quórum"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            Row {
                spacing: 8
                ComboBox {
                    id: tipo
                    width: 210; model: [qsTr("Más de la mitad"), qsTr("Una cantidad fija")]
                    currentIndex: typeof raiz.q.minimo === "number" ? 1 : 0
                    Accessible.name: qsTr("Quórum")
                    onActivated: i => Studio.quorum.setReglaUi({ minimo: i === 0 ? "mitad_mas_uno" : Math.max(1, raiz.q.necesarios) })
                }
                SpinBox { visible: tipo.currentIndex === 1; from: 1; to: 1000; editable: true; value: raiz.q.necesarios || 1; Accessible.name: qsTr("Cuántos hacen falta")
                          onValueModified: Studio.quorum.setReglaUi({ minimo: value }) }
            }
        }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.cu.integrantes.length === 0 ? qsTr("Pegá una planilla con nombre, bloque y banca.")
              : raiz.conBanca < raiz.cu.integrantes.length
                ? qsTr("Son %1 miembros y hacen falta %2 para sesionar. %3 no tienen banca: no cuentan para el quórum ni votan.").arg(raiz.q.miembros).arg(raiz.q.necesarios).arg(raiz.cu.integrantes.length - raiz.conBanca)
                : qsTr("Son %1 miembros y hacen falta %2 para sesionar.").arg(raiz.q.miembros).arg(raiz.q.necesarios)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    ScrollView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        contentWidth: availableWidth
        RecintoGrilla { width: parent.width; onPedirCuerpo: cuerpo.open() }
    }
    PanelCuerpo { id: cuerpo }
    // El enlace y el PIN de quien participa a distancia, y la pantalla de la presidencia.
    Popup {
        id: remotas
        modal: true
        padding: 20
        width: Math.min(1000, Overlay.overlay ? Overlay.overlay.width - 60 : 1000)
        height: Math.min(760, Overlay.overlay ? Overlay.overlay.height - 60 : 760)
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        contentItem: ColumnLayout {
            spacing: 14
            RowLayout {
                Text { Layout.fillWidth: true; text: qsTr("Entrar a distancia"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
                GlassButton { text: qsTr("Cerrar"); onClicked: remotas.close() }
            }
            ScrollView {
                id: vista
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                Loader { width: vista.availableWidth - 16; active: remotas.opened
                         sourceComponent: PanelConexionesRemotas { altoVista: vista.height; onIrAlRecinto: remotas.close() } }
            }
        }
    }
}

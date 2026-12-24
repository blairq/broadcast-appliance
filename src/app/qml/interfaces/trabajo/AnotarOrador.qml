// Sumar a alguien a la lista de oradores: quien está en su banca, quien se inscribió para hablar en una
// audiencia pública o cualquiera, con su nombre. También, cuánto dura cada turno. Studio.bancas.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Popup {
    id: pop
    readonly property var bancas: Studio.bancas
    readonly property var b: bancas.estado
    readonly property var enLista: (b.cola || []).concat(b.al_aire ? [b.al_aire] : []).map(x => x.nombre)
    readonly property var sentados: Studio.asamblea.sesion.estado.integrantes || []
    readonly property var padron: Studio.evento.padronVm.padron || []
    function llano(t) { return String(t || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    /// Las bancas presentes y los inscriptos que coinciden con lo escrito y no están ya en la lista.
    readonly property var opciones: {
        const q = llano(nombre.text.trim())
        const bs = Array.from(sentados).filter(x => x.presente).map(x => ({ clave: x.id, nombre: x.nombre, detalle: x.banca ? qsTr("Banca %1").arg(x.banca) : x.cargo || "" }))
        const ps = Array.from(padron).map(x => ({ clave: "", nombre: x.nombre, cargo: (x.datos || {}).organizacion || "", detalle: (x.datos || {}).organizacion || qsTr("Se inscribió") }))
                        .filter(x => !bs.some(y => llano(y.nombre) === llano(x.nombre)))
        return bs.concat(ps).filter(x => !pop.enLista.includes(x.nombre) && (q === "" || llano(x.nombre + " " + x.detalle).includes(q)))
    }
    function abrir() { nombre.clear(); cargo.clear(); open(); nombre.forceActiveFocus() }
    /// Queda abierto: en una audiencia se anotan varios seguidos.
    function sumar(o) {
        if (o.clave !== "") bancas.agregar(o.clave)
        else if (!bancas.agregarPersona(o.nombre, o.cargo)) return
        nombre.clear(); cargo.clear(); nombre.forceActiveFocus()
    }
    function sumarEscrito() { if (nombre.text.trim() !== "") sumar({ clave: "", nombre: nombre.text.trim(), cargo: cargo.text.trim() }) }

    modal: true
    padding: 20
    width: 480
    height: Math.min(620, Overlay.overlay ? Overlay.overlay.height - 40 : 620)
    anchors.centerIn: Overlay.overlay
    background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
    contentItem: ColumnLayout {
        spacing: 12
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Anotar para hablar"); color: Theme.text
               font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
        TextField {
            id: nombre
            Layout.fillWidth: true
            placeholderText: qsTr("Buscá a alguien o escribí su nombre"); placeholderTextColor: Theme.textDim
            color: Theme.text; font { family: Theme.font; pixelSize: 16 }
            Accessible.name: placeholderText
            onAccepted: if (pop.opciones.length === 1) pop.sumar(pop.opciones[0]); else pop.sumarEscrito()
        }
        ListView {
            id: lista
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            model: pop.opciones
            delegate: ItemDelegate {
                id: opcion
                required property var modelData
                width: ListView.view.width
                height: 48
                Accessible.name: qsTr("Anotar a %1").arg(modelData.nombre)
                onClicked: pop.sumar(modelData)
                background: Rectangle { radius: Theme.redondeo(10); color: opcion.hovered || opcion.activeFocus ? Theme.velo(0.12) : Theme.velo(0.04)
                                        border { width: opcion.activeFocus ? 2 : 1; color: opcion.activeFocus ? Theme.text : Theme.glassBorder } }
                contentItem: RowLayout {
                    spacing: 10
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: opcion.modelData.nombre; textFormat: Text.PlainText
                           color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.maximumWidth: 180; elide: Text.ElideRight; text: opcion.modelData.detalle; textFormat: Text.PlainText
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                }
            }
            Text {
                width: parent.width
                visible: lista.count === 0
                wrapMode: Text.WordWrap
                text: nombre.text.trim() === "" ? qsTr("No queda nadie por anotar. Escribí un nombre para sumar a otra persona.")
                                                : qsTr("No está entre las bancas ni entre los inscriptos. Anotalo igual: sale en el rótulo con su nombre.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: nombre.text.trim() !== "" && lista.count === 0
            spacing: 8
            TextField {
                id: cargo
                Layout.fillWidth: true
                placeholderText: qsTr("A quién representa (si querés)"); placeholderTextColor: Theme.textDim
                color: Theme.text; font { family: Theme.font; pixelSize: 16 }
                Accessible.name: placeholderText
                onAccepted: pop.sumarEscrito()
            }
            GlassButton { text: qsTr("Anotar"); active: true; activeColor: Theme.destacado; onClicked: pop.sumarEscrito() }
        }
        Text { text: qsTr("Cada turno dura"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [2, 3, 5, 10, 15]
                delegate: GlassButton {
                    required property int modelData
                    compact: true
                    text: qsTr("%1 min").arg(modelData)
                    Accessible.name: qsTr("Cada turno dura %1 minutos").arg(modelData)
                    active: pop.b.asignado_fabrica_s === modelData * 60; activeColor: Theme.destacado
                    onClicked: pop.bancas.setAsignado(modelData * 60)
                }
            }
        }
        GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Listo"); onClicked: pop.close() }
    }
}

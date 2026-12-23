// Los turnos: quién va ahora, llamar al siguiente (suena en las teles de espera) y volver uno atrás.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var turno: v ? v.turno : null
    readonly property var puestos: v ? Array.from(v.puestos) : []
    /// Desde dónde se llama: lo recuerda la ventana, que es de donde lo toma el botón de abajo.
    readonly property string puesto: puestos.length === 1 ? puestos[0].id : ventana && ventana.puesto !== undefined ? ventana.puesto : ""

    Vacio {
        visible: raiz.puestos.length === 0
        texto: qsTr("Si atendés por número, agregá desde dónde se llama: la caja, un consultorio. Si no, dejalo así.")
        accion: qsTr("Agregar un lugar")
        onPedido: hoja.abrir(null)
    }
    Flow {
        visible: raiz.puestos.length > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.puestos
            delegate: GlassButton {
                id: p
                required property var modelData
                height: 40; letra: 14
                text: modelData.nombre + (modelData.serie ? " · " + modelData.serie : "")
                active: modelData.id === raiz.puesto
                onClicked: raiz.ventana.puesto = modelData.id
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: hoja.abrir(p.modelData) }
            }
        }
        GlassButton { height: 40; letra: 14; text: "+"; Accessible.name: qsTr("Agregar un lugar"); onClicked: hoja.abrir(null) }
    }
    Rectangle {
        visible: raiz.puestos.length > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 120; Layout.maximumHeight: 220
        radius: 16
        color: raiz.turno ? Theme.destacado : Theme.panel
        ColumnLayout {
            anchors { fill: parent; margins: 12 }
            spacing: 0
            Text {
                Layout.fillWidth: true; Layout.fillHeight: true
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                fontSizeMode: Text.Fit; minimumPixelSize: 24
                text: raiz.turno ? raiz.turno.numero : "–"
                color: raiz.turno ? Theme.sobre(Theme.destacado) : Theme.textDim
                font { family: Theme.letraTitulo; pixelSize: 84; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                text: raiz.turno ? raiz.turno.puesto : qsTr("Todavía nadie")
                color: raiz.turno ? Theme.sobre(Theme.destacado) : Theme.textDim
                font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
        }
    }
    RowLayout {
        visible: raiz.puestos.length > 0
        spacing: 6
        GlassButton { Layout.fillWidth: true; text: qsTr("Otra vez"); enabled: !!raiz.turno; onClicked: raiz.hacer("turno_repetir") }
        GlassButton { Layout.fillWidth: true; text: qsTr("Uno atrás"); enabled: !!raiz.turno; onClicked: raiz.hacer("turno_anterior") }
        GlassButton { text: "⋯"; Accessible.name: qsTr("Más de los turnos"); onClicked: mas.popup() }
        Menu {
            id: mas
            MenuItem { text: qsTr("Llamar un número…"); onTriggered: numero.open() }
            MenuItem { text: qsTr("Empezar de nuevo desde 1"); onTriggered: raiz.hacer("turnos_reiniciar") }
            MenuItem { text: qsTr("Cambiar este lugar…"); enabled: raiz.puesto !== ""; onTriggered: hoja.abrir(raiz.puestos.find(p => p.id === raiz.puesto) || null) }
        }
    }
    Item { Layout.fillHeight: true; visible: raiz.puestos.length === 0 }

    HojaCartelera {
        id: numero
        titulo: qsTr("Llamar un número")
        aceptar: qsTr("Llamar")
        onOpened: cual.enfocar()
        hace: () => raiz.hacer("turno_poner", Object.assign({ numero: cual.text }, raiz.puesto !== "" ? { puesto: raiz.puesto } : {}))
        CampoCartelera { id: cual; nombre: qsTr("Número"); placeholderText: "A 45"; ayuda: qsTr("Número o letra y número. En una pantalla que ve todo el mundo no van nombres."); onAceptado: numero.probar() }
    }
    HojaCartelera {
        id: hoja
        property var p: null
        function abrir(x) { p = x; nombre.text = x ? x.nombre : ""; serie.text = x ? x.serie : ""; open(); nombre.enfocar() }
        titulo: p ? p.nombre : qsTr("¿Desde dónde se llama?")
        hace: () => raiz.hacer("puesto", Object.assign(p ? { id: p.id } : {}, { nombre: nombre.text, serie: serie.text.toUpperCase() }))
        CampoCartelera { id: nombre; nombre: qsTr("Nombre"); placeholderText: qsTr("Consultorio 2"); onAceptado: hoja.probar() }
        CampoCartelera { id: serie; nombre: qsTr("Letra de sus turnos"); placeholderText: "A"; ayuda: qsTr("Los lugares con la misma letra comparten la cola. Vacía, todos comparten una sola.") }
        GlassButton { visible: hoja.p !== null; text: qsTr("Quitar este lugar"); onClicked: { raiz.hacer("quitar", { id: hoja.p.id }); hoja.close() } }
    }
}

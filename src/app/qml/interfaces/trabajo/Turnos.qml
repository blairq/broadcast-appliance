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
    /// Con varios lugares, el último de este: es el que repite y deshace (el otro consultorio no se toca).
    readonly property var elegido: puestos.find(p => p.id === puesto) || null
    readonly property var suyo: !turno || puestos.length <= 1 ? turno
        : elegido && turno.porPuesto && turno.porPuesto[elegido.nombre] ? { numero: turno.porPuesto[elegido.nombre], puesto: elegido.nombre } : null
    /// Con varios puestos y ninguno elegido, lo que se está atendiendo en cada uno («Caja: B 1»), para no decir que no hay nadie.
    readonly property string enCadaUno: !turno || !turno.porPuesto || elegido ? ""
        : Object.keys(turno.porPuesto).map(p => p + ": " + turno.porPuesto[p]).join("   ")
    function desde() { return puesto !== "" ? { puesto: puesto } : {} }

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
                text: modelData.serie ? qsTr("%1 (%2)").arg(modelData.nombre).arg(modelData.serie) : modelData.nombre
                active: modelData.id === raiz.puesto
                onClicked: raiz.ventana.puesto = modelData.id
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: hoja.abrir(p.modelData) }
            }
        }
        GlassButton { height: 40; letra: 14; text: "+"; Accessible.name: qsTr("Agregar un lugar"); onClicked: hoja.abrir(null) }
        GlassButton { height: 40; letra: 14; text: "⋯"; Accessible.name: qsTr("Más de los turnos"); onClicked: mas.popup() }
        Menu {
            id: mas
            MenuItem { text: qsTr("Llamar un número…"); onTriggered: numero.open() }
            MenuItem { text: qsTr("Empezar de nuevo desde 1"); onTriggered: reiniciar.open() }
            MenuItem { text: qsTr("Los números del rollo…"); onTriggered: rollo.abrir() }
            MenuItem { text: qsTr("Cambiar este lugar…"); enabled: raiz.puesto !== ""; onTriggered: hoja.abrir(raiz.puestos.find(p => p.id === raiz.puesto) || null) }
        }
    }
    Rectangle {
        visible: raiz.puestos.length > 0
        Layout.fillWidth: true
        implicitHeight: 200
        radius: Theme.redondeo(16)
        color: raiz.suyo ? Theme.destacado : Theme.panel
        ColumnLayout {
            anchors { fill: parent; margins: 12 }
            spacing: 0
            Text {
                Layout.fillWidth: true; Layout.fillHeight: true
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                fontSizeMode: Text.Fit; minimumPixelSize: 24
                text: raiz.suyo ? raiz.suyo.numero : raiz.enCadaUno || "–"
                color: raiz.suyo ? Theme.sobre(Theme.destacado) : Theme.textDim
                font { family: Theme.letraTitulo; pixelSize: 84; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                text: raiz.suyo ? raiz.suyo.puesto : raiz.enCadaUno ? qsTr("Elegí desde dónde llamás")
                    : raiz.elegido && raiz.turno ? qsTr("Todavía nadie en %1").arg(raiz.elegido.nombre) : qsTr("Todavía nadie")
                color: raiz.suyo ? Theme.sobre(Theme.destacado) : Theme.textDim
                font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
        }
    }
    Flow {
        visible: raiz.puestos.length > 0
        Layout.fillWidth: true
        spacing: 6
        GlassButton { text: qsTr("Llamar otra vez"); enabled: !!raiz.suyo; onClicked: raiz.hacer("turno_repetir", raiz.desde()) }
        GlassButton { text: qsTr("Volver uno atrás"); enabled: !!raiz.suyo; onClicked: raiz.hacer("turno_anterior", raiz.desde()) }
    }
    Item { Layout.fillHeight: true }

    HojaCartelera {
        id: numero
        titulo: qsTr("Llamar un número")
        aceptar: qsTr("Llamar")
        onOpened: { seguir.checked = false; cual.enfocar() }
        hace: () => raiz.hacer("turno_poner", Object.assign({ numero: cual.text, seguir: seguir.checked }, raiz.desde()))
        CampoCartelera { id: cual; nombre: qsTr("Número"); placeholderText: "A 45"; ayuda: qsTr("Número o letra y número. En una pantalla que ve todo el mundo no van nombres. Llamar un número suelto no mueve la cola: después sigue el que iba."); onAceptado: numero.probar() }
        CheckBox { id: seguir; text: qsTr("Seguir la cola desde este número"); font { family: Theme.font; pixelSize: 15 } }
    }
    HojaCartelera {
        id: reiniciar
        titulo: qsTr("¿Empezar de nuevo desde 1?")
        aceptar: qsTr("Empezar de nuevo")
        hace: () => raiz.hacer("turnos_reiniciar")
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
               text: qsTr("El próximo que llames va a ser el primero, en todos los lugares. Los que tienen un número y esperan pierden su turno. No se puede deshacer.") }
    }
    HojaCartelera {
        id: rollo
        function abrir() { hastaNoventa.checked = raiz.v.privado.ajustes.turnosHasta === 99; open() }
        titulo: qsTr("Los números del rollo")
        hace: () => raiz.hacer("ajustes", { turnosHasta: hastaNoventa.checked ? 99 : 999 })
        CheckBox { id: hastaNoventa; text: qsTr("Es de dos cifras: después del 99 viene el 00"); font { family: Theme.font; pixelSize: 15 } }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Sin marcar, cuenta hasta 999. Cada día empieza de nuevo solo, a la hora en que empieza el día del local.") }
    }
    HojaCartelera {
        id: hoja
        property var p: null
        function abrir(x) { p = x; nombre.text = x ? x.nombre : ""; serie.text = x ? x.serie || "" : ""; open(); nombre.enfocar() }
        titulo: p ? p.nombre : qsTr("¿Desde dónde se llama?")
        hace: () => raiz.hacer("puesto", Object.assign(p ? { id: p.id } : {}, { nombre: nombre.text, serie: serie.text.toUpperCase() }))
        CampoCartelera { id: nombre; nombre: qsTr("Nombre"); placeholderText: qsTr("Consultorio 2"); onAceptado: hoja.probar() }
        CampoCartelera { id: serie; nombre: qsTr("Letra de sus turnos"); placeholderText: "A"; ayuda: qsTr("Los lugares con la misma letra comparten la cola. Vacía, todos comparten una sola.") }
        GlassButton { visible: hoja.p !== null; text: qsTr("Quitar este lugar"); onClicked: { raiz.hacer("quitar", { id: hoja.p.id }); hoja.close() } }
    }
}

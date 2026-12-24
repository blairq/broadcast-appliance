// Los avisos: se escribe, se dice hasta cuándo, y aparece en todas las teles y en la carta.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var avisos: v ? Array.from(v.privado.avisos) : []
    readonly property int viendose: avisos.filter(a => a.estado === "ahora").length
    dato: viendose > 0 ? qsTr("A la vista: %1").arg(viendose) : ""

    Connections { target: raiz.ventana; ignoreUnknownSignals: true; function onEscribirAviso() { if (raiz.visible) hoja.abrir(null) } }
    GlassButton { Layout.fillWidth: true; implicitHeight: 44; letra: 15; text: qsTr("Escribir un aviso"); icon: "+"; enabled: raiz.v !== null; onClicked: hoja.abrir(null) }
    Vacio { visible: raiz.avisos.length === 0; texto: qsTr("Por ejemplo: «Hoy cerramos a las 14». Se saca solo cuando vos digas.") }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.avisos
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property bool ahora: modelData.estado === "ahora"
            readonly property bool urge: ahora && modelData.urgente
            readonly property color letra: urge ? Theme.sobre(Theme.destacado) : Theme.text
            width: ListView.view.width
            height: cuerpo.implicitHeight + 22
            radius: Theme.redondeo(14)
            color: urge ? Theme.destacado : Theme.panel
            opacity: modelData.estado === "vencido" ? 0.65 : 1
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 11 }
                spacing: 6
                Text { Layout.fillWidth: true; textFormat: Text.PlainText; wrapMode: Text.WordWrap; text: fila.modelData.texto; color: fila.letra; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: fila.modelData.estado === "vencido" ? qsTr("Ya terminó")
                        : !fila.ahora ? qsTr("Empieza: %1").arg(raiz.cuando(fila.modelData.desdeMs))
                        : fila.modelData.hastaMs > 0 ? qsTr("Se saca solo: %1").arg(raiz.hasta(fila.modelData.hastaMs)) : qsTr("Hasta que lo saques")
                    color: fila.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 13 }
                }
                RowLayout {
                    spacing: 6
                    GlassButton { compact: true; active: fila.urge; activeColor: Theme.bg; text: qsTr("Cambiar"); onClicked: hoja.abrir(fila.modelData) }
                    GlassButton { compact: true; active: fila.urge; activeColor: Theme.bg; text: qsTr("Sacar"); onClicked: raiz.hacer("quitar", { id: fila.modelData.id }) }
                }
            }
        }
    }
    HojaCartelera {
        id: hoja
        property var a: null
        function abrir(x) {
            a = x
            texto.text = x ? x.texto : ""; urgente.checked = !!x && x.urgente
            desdeDia.text = desdeHora.text = hastaDia.text = hastaHora.text = ""
            hasta.currentIndex = x ? 0 : 1
            open(); texto.enfocar()
        }
        // Los días se pueden escribir como se dicen («24/12», «mañana»): los entiende la cartelera, y dice cuál está mal.
        titulo: a ? qsTr("Cambiar el aviso") : qsTr("Escribir un aviso")
        aceptar: qsTr("Mostrarlo")
        hace: () => {
            const d = Object.assign(a ? { id: a.id } : {}, { texto: texto.text.trim(), urgente: urgente.checked }), ya = new Date()
            if (desdeDia.text || desdeHora.text) { d.desdeDia = desdeDia.text.trim() || raiz.dia(ya); d.desdeHora = desdeHora.text.trim() }
            switch (hasta.currentValue) {
            case "igual": break
            // El día del local (ajustes: cuándo empieza): un bar abierto hasta las 3 no lo corta a medianoche.
            case "dia": if (d.desdeDia) { d.hastaDia = d.desdeDia; d.hastaHora = "" } else d.finDelDia = true; break
            case "hora": ya.setHours(ya.getHours() + 1); d.hastaDia = raiz.dia(ya); d.hastaHora = Qt.formatTime(ya, "HH:mm"); break
            case "otra": d.hastaDia = hastaDia.text.trim() || d.desdeDia || raiz.dia(ya); d.hastaHora = hastaHora.text.trim(); break
            default: d.hastaDia = d.hastaHora = ""
            }
            return raiz.hacer("aviso", d)
        }
        CampoCartelera { id: texto; nombre: qsTr("¿Qué querés avisar?"); placeholderText: qsTr("Hoy cerramos a las 14"); ayuda: texto.text.length > 105 ? qsTr("Es largo: abajo de los precios no entra, así que va a tener su propia hoja.") : texto.text.length > 60 ? qsTr("Es largo para leerlo de lejos. Si podés, hacelo más corto.") : ""; onAceptado: hoja.probar() }
        Text { text: qsTr("Se saca solo"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        ComboBox { id: hasta; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 15; textRole: "t"; valueRole: "v"
                   model: [{ t: hoja.a ? qsTr("Como estaba") : qsTr("Nunca, lo saco yo"), v: hoja.a ? "igual" : "nunca" }, { t: qsTr("Al terminar el día"), v: "dia" }, { t: qsTr("En una hora"), v: "hora" }, { t: qsTr("Otro día u hora"), v: "otra" }] }
        RowLayout {
            visible: hasta.currentValue === "otra"
            spacing: 12
            CampoCartelera { id: hastaDia; nombre: qsTr("Hasta el día"); placeholderText: qsTr("24/12") }
            CampoCartelera { id: hastaHora; nombre: qsTr("A las"); placeholderText: "18:00" }
        }
        CheckBox { id: urgente; text: qsTr("Urgente: ocupa toda la pantalla"); font { family: Theme.font; pixelSize: 15 } }
        RowLayout {
            spacing: 12
            CampoCartelera { id: desdeDia; nombre: qsTr("Desde el día"); placeholderText: qsTr("Ahora") }
            CampoCartelera { id: desdeHora; nombre: qsTr("A las"); placeholderText: "08:00" }
        }
    }
}

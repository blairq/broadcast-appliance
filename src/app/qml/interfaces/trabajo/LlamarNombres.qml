// La entrega: a quién se nombra ahora, quién sigue y cómo se dice. Lo que se toca acá cambia a la vez el
// nombre en pantalla, lo que lee el locutor y la página de las familias (Studio.oficio, tipo «nombres»).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property var actual: v.actual || null
    readonly property var sigue: v.siguiente || null
    readonly property var ausentes: {
        const l = []
        for (const g of v.grupos || []) for (const p of g.personas) if (p.estado === "ausente" && p.seLlama) l.push(p)
        return l
    }
    property string error: ""
    function hacer(accion, datos) { error = Studio.oficio.hacer(accion, datos || {}) }
    dato: v.total > 0 ? qsTr("%1 de %2").arg(v.van || 0).arg(v.total) : ""

    Vacio {
        visible: !(raiz.v.total > 0)
        texto: qsTr("Todavía no hay nombres. Pegá la lista en «Preparar», paso «Nombres».")
    }
    Item { visible: !hoja.visible; Layout.fillHeight: true }

    // Alguien, con su nombre, cómo se dice y lo que hay que saber antes de que suba.
    component Alguien: Rectangle {
        id: alguien
        property var p: null
        property string arriba: ""
        property bool grande: false
        readonly property color letra: grande ? Theme.sobre(color) : Theme.text
        Layout.fillWidth: true
        implicitHeight: dentro.implicitHeight + 28
        radius: 18
        color: grande ? Theme.destacado : Theme.panel
        ColumnLayout {
            id: dentro
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            spacing: 3
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: alguien.arriba
                   color: alguien.letra; opacity: 0.85; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: alguien.p ? alguien.p.nombre : ""
                color: alguien.letra; font { family: Theme.letraTitulo; pixelSize: alguien.grande ? 27 : 21; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                visible: text !== ""
                text: alguien.p && alguien.p.pronunciacion ? qsTr("Se dice «%1»").arg(alguien.p.pronunciacion) : ""
                color: alguien.letra; font { family: Theme.font; pixelSize: 17; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                visible: text !== ""
                text: alguien.p ? [alguien.p.grupo, alguien.p.mencion, alguien.p.nota].filter(x => x).join(" · ") : ""
                color: alguien.letra; opacity: 0.85; font { family: Theme.font; pixelSize: 14 }
            }
            Rectangle {
                visible: !!alguien.p && alguien.p.imagen === "no"
                Layout.fillWidth: true; Layout.topMargin: 5
                implicitHeight: permiso.implicitHeight + 14; radius: 10
                color: alguien.letra // al revés de su tarjeta: se ve en todos los temas
                Text {
                    id: permiso
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                    wrapMode: Text.WordWrap
                    text: raiz.v.opciones && raiz.v.opciones.escenaSinImagen
                          ? qsTr("Sin permiso de imagen: sale el plano general") : qsTr("Sin permiso de imagen: no lo muestres de cerca")
                    color: alguien.color; font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
                }
            }
        }
    }

    Flickable {
        id: hoja
        visible: raiz.v.total > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: 200
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: todo.implicitHeight
        ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: todo
            width: hoja.width
            spacing: 10
            Alguien { visible: !!raiz.actual; p: raiz.actual; arriba: qsTr("En pantalla"); grande: true }
            Alguien { visible: !!raiz.sigue; p: raiz.sigue; arriba: raiz.v.van > 0 || raiz.actual ? qsTr("Sigue") : qsTr("Empieza por") }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: !raiz.sigue
                text: qsTr("No queda nadie por nombrar.")
                color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 52; letra: 16
                visible: !!raiz.sigue && !(raiz.v.van > 0) && !raiz.actual
                active: true
                text: qsTr("Empezar la entrega")
                onClicked: raiz.hacer("siguiente")
            }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 46; letra: 15
                visible: !!raiz.sigue && !(raiz.v.van > 0) && !raiz.actual && raiz.v.atril !== true && !!raiz.v.opciones && raiz.v.opciones.locutor !== false
                text: qsTr("Pasarle los nombres al locutor")
                onClicked: raiz.hacer("atril")
            }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 46; letra: 15
                visible: !!raiz.sigue
                text: qsTr("No vino: saltear a quien sigue")
                onClicked: raiz.hacer("ausente", { id: raiz.sigue.id })
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { Layout.fillWidth: true; implicitHeight: 46; letra: 15; text: qsTr("Anterior"); enabled: raiz.v.van > 0; onClicked: raiz.hacer("anterior") }
                GlassButton { Layout.fillWidth: true; implicitHeight: 46; letra: 15; text: qsTr("Sacar el nombre"); enabled: !!raiz.actual; onClicked: raiz.hacer("ocultar") }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: raiz.error !== ""
                text: raiz.error
                color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
            }

            Text { visible: despues.count > 0; Layout.topMargin: 6; text: qsTr("Después")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
            Repeater {
                id: despues
                model: raiz.v.despues || []
                delegate: Text {
                    required property var modelData
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: modelData.nombre
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
                }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: raiz.v.faltanSeg > 0
                text: qsTr("Faltan unos %n minutos de entrega.", "", Math.max(1, Math.round((raiz.v.faltanSeg || 0) / 60)))
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }

            Text { visible: raiz.ausentes.length > 0; Layout.topMargin: 6; text: qsTr("No estaban")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
            Repeater {
                model: raiz.ausentes
                delegate: ColumnLayout {
                    id: tarde
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 5
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: tarde.modelData.nombre
                           color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { Layout.fillWidth: true; text: qsTr("Llegó: es quien sigue"); onClicked: raiz.hacer("llego", { id: tarde.modelData.id, cuando: "ahora" }) }
                        GlassButton { text: qsTr("Al final"); onClicked: raiz.hacer("llego", { id: tarde.modelData.id, cuando: "final" }) }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.topMargin: 8
                spacing: 10
                Toggle {
                    id: ensayo
                    checked: raiz.v.ensayo === true
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("Ensayo")
                    Accessible.checked: checked
                    Keys.onSpacePressed: toggled(!checked)
                    onToggled: (si) => raiz.hacer("ensayo", { si: si })
                }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: raiz.v.ensayo ? qsTr("Ensayando. Al apagarlo, la lista vuelve a como estaba.") : qsTr("Ensayo: probar sin que quede anotado")
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            }
        }
    }
}

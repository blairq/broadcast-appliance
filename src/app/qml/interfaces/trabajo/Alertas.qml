// Las suscripciones, los regalos, los raids y los Super Chat: si se ven en la escena, si suman a la
// meta, una de prueba y la lista de esta noche, para agradecer por el nombre. Salen de a una, en fila.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var priv: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado : ({})
    readonly property var ajustes: priv.alertas || ({})
    /// La última arriba: es a quien hay que agradecerle ahora.
    readonly property var avisos: Array.from(priv.avisos || []).filter(a => !a.prueba).reverse()
    readonly property var plataformas: ({ youtube: "YouTube", twitch: "Twitch", facebook: "Facebook" })
    dato: avisos.length > 0 ? String(avisos.length) : ""

    component Tilde: CheckBox {
        id: tilde
        required property string clave
        width: Math.min(implicitWidth, raiz.width)
        checked: raiz.ajustes[clave] === true
        font { family: Theme.font; pixelSize: 14 }
        indicator: Rectangle {
            y: (parent.height - height) / 2; implicitWidth: 20; implicitHeight: 20
            radius: Theme.redondeo(5); color: tilde.checked ? Theme.accent : Theme.panel
            border { width: tilde.activeFocus ? 2 : 1; color: tilde.activeFocus ? Theme.text : Theme.textDim }
            Text { anchors.centerIn: parent; visible: tilde.checked; text: "✓"; color: Theme.sobre(Theme.accent); font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
        }
        contentItem: Text { leftPadding: tilde.indicator.width + 8; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; text: tilde.text; font: tilde.font; color: Theme.text }
        onToggled: {
            const d = { sinDeshacer: true }
            d[clave] = checked
            raiz.ventana.anotar("alertas", d)
            checked = Qt.binding(() => raiz.ajustes[clave] === true)
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: 10
        Tilde { clave: "pantalla"; text: qsTr("Mostrarlas en la escena") }
        Tilde { clave: "meta"; text: qsTr("Que cada suscriptor sume a la meta") }
        Tilde { clave: "web"; text: qsTr("Agradecer con el nombre en la página web") }
        GlassButton {
            text: qsTr("Probar una alerta")
            onClicked: if (raiz.ventana.anotar("probar_alerta", { tipo: "regalo", cantidad: 3, sinDeshacer: true }))
                raiz.ventana.toast(qsTr("Se ve unos segundos en la escena. La meta vuelve sola a lo que era."), Studio.aire.transmitiendo ? "warn" : "info")
        }
    }
    // El nombre de un raid o de un Super Chat sale al instante: el que tenga una de estas palabras (o un enlace)
    // queda solo en la lista. Borrar o silenciar a alguien en el chat también saca sus alertas.
    TextField {
        id: palabras
        Layout.fillWidth: true
        implicitHeight: 38; leftPadding: 10
        text: raiz.ajustes.palabras || ""
        placeholderText: qsTr("Palabras que no salen en pantalla, separadas por coma")
        background: Rectangle { radius: Theme.redondeo(10); color: Theme.panel; border.color: parent.activeFocus ? Theme.text : Theme.glassBorder }
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 14 }
        Accessible.name: placeholderText
        onEditingFinished: if (text !== (raiz.ajustes.palabras || "")) raiz.ventana.anotar("alertas", { palabras: text, sinDeshacer: true })
    }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: contentHeight
        visible: count > 0
        clip: true
        spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.avisos
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        delegate: RowLayout {
            id: aviso
            required property var modelData
            width: ListView.view.width - 12
            height: 42
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: aviso.modelData.nombre
                    color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: raiz.ventana.nombreDeAlerta(aviso.modelData) + " · " + (raiz.plataformas[aviso.modelData.fuente] || aviso.modelData.fuente)
                          + (aviso.modelData.filtrado ? " · " + qsTr("no sale en pantalla") : "")
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 12 }
                }
            }
            GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Sacar a %1 de la lista").arg(aviso.modelData.nombre)
                          onClicked: raiz.ventana.anotar("quitar_aviso", { id: aviso.modelData.id }) }
        }
    }
    // La lista guarda las últimas cien: las de antes se cuentan, para no hacer creer que no hubo más.
    Text {
        Layout.fillWidth: true
        visible: (raiz.priv.avisosFuera || 0) > 0
        wrapMode: Text.WordWrap
        text: qsTr("Y %1 más, de antes: la lista guarda las últimas cien.").arg(raiz.priv.avisosFuera || 0)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.avisos.length === 0
        wrapMode: Text.WordWrap
        text: qsTr("Acá quedan los nombres de quienes se suscriben, regalan, llegan con un raid o mandan un Super Chat.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { visible: raiz.avisos.length === 0; Layout.fillHeight: true }
}

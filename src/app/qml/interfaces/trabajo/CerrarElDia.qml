// Antes de irse: los teléfonos que quedaron con permiso. El de la puerta ve la lista de inscriptos y el
// del moderador maneja la agenda, y siguen pudiendo hasta que alguien los quita.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var aparatos: Studio.controlWeb ? Array.from(Studio.controlWeb.aparatos).filter(a => ["padron", "oficio"].includes(a.perfil)) : []
    readonly property var entradas: Array.from(Studio.evento.padronVm.padron).filter(a => a.contacto && !/[‹›]/.test(a.nombre)).length

    Vacio { visible: raiz.aparatos.length === 0; texto: qsTr("No queda ningún teléfono con permiso.") }
    Text {
        visible: raiz.aparatos.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.aparatos.some(a => a.perfil === "padron") && raiz.entradas > 0 ? qsTr("Un teléfono de la puerta todavía puede ver la lista, con %n correo(s) o teléfono(s). Quitalo si ya no se usa.", "", raiz.entradas)
                                                                                  : qsTr("Estos teléfonos todavía pueden entrar. Quitalos si ya no se usan.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    Repeater {
        model: raiz.aparatos
        delegate: RowLayout {
            id: uno
            required property var modelData
            Layout.fillWidth: true
            Layout.fillHeight: false
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: uno.modelData.nombre
                   color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { compact: true; text: qsTr("Quitar"); Accessible.name: qsTr("Quitar %1").arg(uno.modelData.nombre); onClicked: Studio.controlWeb.quitarUi(uno.modelData.id) }
        }
    }
    GlassButton { visible: raiz.aparatos.length > 1; text: qsTr("Quitar todos"); active: true; onClicked: { for (const a of raiz.aparatos.slice()) Studio.controlWeb.quitarUi(a.id) } }
    Item { Layout.fillHeight: true }
}

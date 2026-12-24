// Antes de que la clase salga en vivo: el permiso de las familias y a quién no se muestra. Sin el permiso
// confirmado, «Salir en vivo» no arranca (transmision.falta, en Maestros.qml).
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: Window.window
    readonly property var soloVoz: ventana ? ventana.soloVoz : []

    component Renglon: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            objectName: "clase:permiso"
            checked: !!raiz.ventana && raiz.ventana.conPermiso
            onToggled: (si) => raiz.ventana.enLaClase("permiso", { si: si })
            Accessible.role: Accessible.CheckBox
            Accessible.name: permiso.text
        }
        Renglon { id: permiso; text: qsTr("Las familias autorizaron que esta clase salga en vivo"); font.weight: Font.DemiBold }
    }
    Renglon { color: Theme.textDim; text: qsTr("Es el permiso escrito que guarda la escuela. Mientras esto esté apagado, la clase no sale en vivo: se puede grabar igual y queda en esta computadora.") }
    Renglon { Layout.topMargin: 8; font.weight: Font.DemiBold; text: raiz.soloVoz.length === 0 ? qsTr("¿Alguien no se puede mostrar?") : qsTr("No se muestran: %1").arg(raiz.soloVoz.join(", ")) }
    Renglon { color: Theme.textDim; text: qsTr("Marcalo en «Asistencia», con «No mostrarlo». Si pide la palabra desde su casa, sale solo su voz, también en la grabación.") }
    Renglon { color: Theme.textDim; text: qsTr("Los nombres que se dicen en voz alta y lo que está escrito en el pizarrón no se tapan solos.") }
    Item { Layout.fillHeight: true }
}

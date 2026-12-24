// Antes de grabar o de salir en vivo: el permiso de las familias y a quién no se muestra. Sin confirmarlo no
// arranca ni «Grabar» ni «Salir en vivo» (transmision.faltaGrabar y falta, en Maestros.qml).
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: Window.window
    readonly property var soloVoz: ventana ? ventana.soloVoz : []

    component Renglon: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }

    component Permiso: RowLayout {
        id: permiso
        property string texto: ""
        property string accion: ""
        property bool dado: false
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            objectName: "clase:" + permiso.accion
            enabled: permiso.enabled
            checked: permiso.dado
            onToggled: (si) => raiz.ventana.enLaClase(permiso.accion, { si: si })
            Accessible.role: Accessible.CheckBox
            Accessible.name: permiso.texto
        }
        Renglon { text: permiso.texto; font.weight: Font.DemiBold }
    }

    Permiso { texto: qsTr("Las familias saben que la clase se graba"); accion: "permiso_grabar"; dado: !!raiz.ventana && raiz.ventana.seGraba; enabled: !!raiz.ventana && !raiz.ventana.conPermiso }
    Renglon { color: Theme.textDim; text: qsTr("La grabación queda en esta computadora. Sin esto no se graba.") }
    Permiso { Layout.topMargin: 4; texto: qsTr("Las familias autorizaron que esta clase salga en vivo"); accion: "permiso"; dado: !!raiz.ventana && raiz.ventana.conPermiso }
    Renglon { color: Theme.textDim; text: qsTr("Es el permiso escrito que guarda la escuela. Mientras esto esté apagado, la clase no sale en vivo.") }
    Renglon { Layout.topMargin: 8; font.weight: Font.DemiBold; text: raiz.soloVoz.length === 0 ? qsTr("¿Alguien no se puede mostrar?") : qsTr("No se muestran: %1").arg(raiz.soloVoz.join(", ")) }
    Renglon { color: Theme.textDim; text: qsTr("Marcalo en «Asistencia», con «No mostrarlo». Si pide la palabra desde su casa, sale solo su voz, también en la grabación.") }
    Renglon { color: Theme.textDim; text: qsTr("Los nombres que se dicen en voz alta y lo que está escrito en el pizarrón no se tapan solos.") }
    Item { Layout.fillHeight: true }
}

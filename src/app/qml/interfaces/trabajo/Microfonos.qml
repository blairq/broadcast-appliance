// Los micrófonos de la mesa (equipo Bosch) en un paso de «Preparar»: cómo están, y el botón para
// conectarlos, decir de quién es cada uno y probarlos (MicrofonosPreparar.qml). Studio.microfonos.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var e: Studio.microfonos.estado
    readonly property var equipo: e.equipo || ({ estado: "sin_equipo" })
    readonly property int conMicrofono: (e.asientos || []).filter(a => a.unidad > 0).length

    RowLayout {
        Layout.fillWidth: true
        visible: raiz.equipo.estado !== "sin_equipo"
        spacing: 8
        Rectangle {
            width: 10; height: 10; radius: 5
            color: raiz.equipo.estado === "conectado" ? Theme.ok : Theme.warn
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.equipo.estado === "conectando" ? qsTr("Conectando…")
                : raiz.equipo.estado === "sin_conexion" ? qsTr("Sin conexión. Los nombres y las cámaras se manejan a mano, como siempre.")
                : raiz.equipo.ejemplo ? qsTr("Está puesto el equipo de ejemplo.") : qsTr("Conectados.")
            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
        }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: raiz.equipo.estado === "sin_equipo" ? qsTr("Solo si la sala tiene micrófonos Bosch: al abrirse uno, aparece el nombre y la cámara de quien habla.")
            : raiz.conMicrofono === 0 ? qsTr("Falta decir de quién es cada micrófono.") : qsTr("%n persona con su micrófono.", "", raiz.conMicrofono)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton {
        objectName: "microfonos:abrir"
        text: raiz.equipo.estado === "sin_equipo" ? qsTr("Conectar los micrófonos…") : qsTr("Ver los micrófonos…")
        onClicked: { hoja.active = true; hoja.item.open() }
    }
    Loader { id: hoja; active: false; source: "MicrofonosPreparar.qml" }
}

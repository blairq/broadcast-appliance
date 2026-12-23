// La inscripción desde la página: abrirla, el cupo y cuántos hay. Los nombres quedan en el padrón.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var webVm: Studio.evento.webVm
    readonly property var sitio: (webVm.web || {}).sitio || ({})
    readonly property bool hay: !!(webVm.web || {}).hay
    readonly property int anotados: Studio.evento.padronVm.padron.length
    dato: anotados > 0 ? qsTr("%n en la lista", "", anotados) : ""

    Vacio { visible: !raiz.hay; texto: qsTr("Primero generá la página del evento.") }
    RowLayout {
        Layout.fillHeight: false
        visible: raiz.hay
        Layout.fillWidth: true
        spacing: 10
        Toggle { checked: raiz.sitio.inscripcion === true; Accessible.name: qsTr("Recibir inscripciones en la página")
                 onToggled: (v) => raiz.webVm.setWebSitio({ inscripcion: v }) }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Recibir inscripciones en la página")
               color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
    }
    RowLayout {
        Layout.fillHeight: false
        visible: raiz.hay && raiz.sitio.inscripcion === true
        Layout.fillWidth: true
        spacing: 10
        Text { text: qsTr("Cupo"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
        TextField {
            id: cupo
            font { family: Theme.font; pixelSize: 14 }
            Layout.preferredWidth: 90
            text: raiz.sitio.cupo > 0 ? raiz.sitio.cupo : ""
            placeholderText: qsTr("Sin límite")
            color: Theme.text; placeholderTextColor: Theme.textDim
            validator: IntValidator { bottom: 0; top: 100000 }
            background: Rectangle { implicitHeight: 34; radius: 10; color: Theme.field; border.color: cupo.activeFocus ? Theme.text : Theme.glassBorder }
            Accessible.name: qsTr("Cupo")
            onEditingFinished: raiz.webVm.setWebSitio({ cupo: Number(text) })
        }
    }
    Text {
        visible: raiz.hay
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("La lista la ves solo vos. Las inscripciones entran con el programa abierto.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}

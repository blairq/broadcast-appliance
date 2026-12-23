// Las láminas (letras, lecturas, fotos, diapositivas) o las páginas del PDF: se toca una y es la que
// se ve. «Anterior» y «Siguiente» las recorren.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cc: Studio.modulos.prendidos.carruseles ? Studio.carruseles : null
    readonly property var laminas: cc ? cc.laminas : []
    readonly property var pe: Studio.pdfEscena
    readonly property var pdf: pe && pe.fuentes.length > 0 ? pe.fuentes[0] : null
    readonly property bool hay: laminas.length > 0 || !!pdf
    function pasar(d) {
        if (laminas.length > 0) cc.ir(Math.max(0, Math.min(laminas.length - 1, cc.posicion + d)))
        else if (pdf) pe.paso(pdf.nombre, d)
    }
    function seguirEscena() { if (cc && cc.enEscena !== "") cc.actual = cc.enEscena }
    Component.onCompleted: seguirEscena()
    Connections { target: raiz.cc; function onEnEscenaCambio() { raiz.seguirEscena() } }
    dato: laminas.length > 0 ? qsTr("%1 de %2").arg(cc.posicion + 1).arg(laminas.length)
          : pdf && pdf.paginas ? qsTr("%1 de %2").arg(pdf.pagina).arg(pdf.paginas) : ""

    Vacio {
        visible: raiz.laminas.length === 0
        texto: raiz.pdf ? qsTr("Las páginas del PDF se pasan con los botones.")
                        : qsTr("Todavía no hay láminas. Sumá un PDF o imágenes en «Preparar», o pedíselas al asistente.")
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.laminas
        currentIndex: raiz.cc ? raiz.cc.posicion : -1
        onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: Rectangle {
            id: lamina
            required property var modelData
            readonly property bool puesta: modelData.indice === raiz.cc.posicion
            width: ListView.view.width
            height: 74
            radius: Theme.redondeo(14)
            color: puesta ? Theme.destacado : raton.containsMouse ? Theme.velo(0.08) : Theme.panel
            Accessible.role: Accessible.Button
            Accessible.name: modelData.titulo
            Accessible.onPressAction: raiz.cc.ir(modelData.indice)
            RowLayout {
                anchors { fill: parent; margins: 8 }
                spacing: 10
                Image { Layout.preferredWidth: 102; Layout.fillHeight: true; source: lamina.modelData.url; sourceSize.width: 204; asynchronous: true; fillMode: Image.PreserveAspectCrop }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                       text: lamina.modelData.titulo; textFormat: Text.PlainText
                       color: lamina.puesta ? Theme.sobre(Theme.destacado) : Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            }
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.cc.ir(lamina.modelData.indice) }
        }
    }
    RowLayout {
        visible: raiz.hay
        Layout.fillWidth: true
        GlassButton { Layout.fillWidth: true; text: qsTr("Anterior"); onClicked: raiz.pasar(-1) }
        GlassButton { Layout.fillWidth: true; text: qsTr("Siguiente"); onClicked: raiz.pasar(1) }
    }
}
